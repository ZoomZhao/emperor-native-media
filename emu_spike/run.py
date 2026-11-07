#!/usr/bin/env python3
"""Emperor x86 emulator spike runner."""

import argparse
import os
import sys
import threading
import time
import traceback

import machine
import handlers_kernel32
import handlers_user32
import handlers_gdi32
import handlers_ddraw
import handlers_media
import handlers_misc
from api import implemented
from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_ESP


def _stricmp_lower(c):
    return c + 0x20 if 0x41 <= c <= 0x5A else c


def native_stricmp(m, a):
    """Replacement for the guest stricmp at 0x766520 (pure, no side effects).

    The guest compares arg1 to arg0 (reversed sign) after folding A-Z to
    lower case, and returns -1/0/1.
    """
    p_a0, p_a1 = a
    if not p_a0 or not p_a1:
        return None
    stats = m.stricmp_stats
    stats["calls"] += 1
    if len(stats["pairs"]) < 4000:
        stats["pairs"].add((p_a0, p_a1))
    b0 = m.read(p_a0, 128)
    b1 = m.read(p_a1, 128)
    n0 = b0.find(0)
    n1 = b1.find(0)
    if n0 < 0 or n1 < 0:
        return None  # long string: let guest code handle it
    i = 0
    while True:
        c0 = _stricmp_lower(b0[i]) if i < n0 else 0
        c1 = _stricmp_lower(b1[i]) if i < n1 else 0
        if c1 != c0:
            return -1 if c1 < c0 else 1
        if c0 == 0:
            return 0
        i += 1


def probe_loader(m, addr):
    m._probe_n = getattr(m, "_probe_n", 0) + 1
    n = m._probe_n
    if n > 8 and n % 20000:
        return
    ecx = m.get_reg(UC_X86_REG_ECX)
    esp = m.get_reg(UC_X86_REG_ESP)
    idx = m.read_u32(ecx + 0x20C79C) if ecx else 0
    arr = m.read_u32(esp + 4) if esp else 0
    p0 = m.read_u32(arr + 4 * idx) if arr and idx < 0x100 else 0
    s0 = m.read_cstr(p0) if p0 else ""
    ent = ecx + 52292 * idx + 0x1000
    fields = [m.read_u32(ent + off) for off in (0xCC30, 0xCC34, 0xCC38, 0xCC3C, 0xCC40)]
    m.log("PROBE loader #%d idx=%d arr=0x%x cand=0x%x '%s' fields=%s" % (
        n, idx, arr, p0, s0, " ".join("%x" % f for f in fields)))
    if n == 1:
        for i in range(24):
            p = m.read_u32(arr + 4 * i) if arr else 0
            m.log("   queue[%d] = 0x%08x '%s'" % (
                i, p, m.read_cstr(p) if p else ""))


def probe_pump(m, addr):
    m._pump_n = getattr(m, "_pump_n", 0) + 1
    n = m._pump_n
    if n > 8 and n % 100000:
        return
    ecx = m.get_reg(UC_X86_REG_ECX)
    esp = m.get_reg(UC_X86_REG_ESP)
    arg = m.read_u32(esp + 4) if esp else 0
    idx = m.read_u32(ecx + 0x20C79C) if ecx else 0
    ent = ecx + 52292 * idx + 0x1000
    name = m.read_cstr(ent + 8) if ent else ""
    fields = [m.read_u32(ent + off) for off in (0xCC30, 0xCC34, 0xCC38, 0xCC3C, 0xCC40)]
    m.log("PROBE pump #%d this=0x%x idx=%d arg='%s' entry='%s' f=%s" % (
        n, ecx, idx, m.read_cstr(arg) if arg else "", name,
        " ".join("%x" % f for f in fields)))


def probe_frontend(m, addr):
    m._fe_n = getattr(m, "_fe_n", 0) + 1
    n = m._fe_n
    if n > 10 and n % 2000:
        return
    m.log("PROBE fe #%d state=%02x a458=%d a45c=%d c7205=%02x a418=%d a470=%x" % (
        n, m.read(0x10DE045, 1)[0], m.read_u32(0x10DE458),
        m.read_u32(0x10DE45C), m.read(0x10C7205, 1)[0],
        m.read_u32(0x10DE418), m.read_u32(0x10DE470)))


def probe_screens(m, addr):
    m._scr_n = getattr(m, "_scr_n", 0) + 1
    if m._scr_n > 10 and m._scr_n % 2000:
        return
    from unicorn.x86_const import UC_X86_REG_EAX
    m.log("PROBE screens #%d n=%d" % (m._scr_n, m.get_reg(UC_X86_REG_EAX)))


def _loop_probe(tag):
    def probe(m, addr):
        key = "_lp_" + tag
        n = getattr(m, key, 0) + 1
        setattr(m, key, n)
        if n > 20 and n % 1000:
            return
        from unicorn.x86_const import UC_X86_REG_EBX, UC_X86_REG_ESI
        m.log("PROBE loop %s #%d bl=%d a458=%d a45c=%d c7205=%02x esi=%d" % (
            tag, n, m.get_reg(UC_X86_REG_EBX) & 0xff,
            m.read_u32(0x10DE458), m.read_u32(0x10DE45C),
            m.read(0x10C7205, 1)[0], m.get_reg(UC_X86_REG_ESI)))
    return probe


class Logger:
    def __init__(self, path):
        self.path = path
        self.lines = []
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.f = open(path, "w", encoding="utf-8")

    def __call__(self, msg):
        if self.f.closed:
            return
        print(msg, flush=True)
        self.lines.append(msg)
        self.f.write(msg + "\n")
        self.f.flush()

    def close(self):
        self.f.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=os.environ.get("EMPEROR_EXE"))
    ap.add_argument("--data-root", default=os.environ.get("EMPEROR_GAMEDATA_ROOT"))
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.dirname(
        os.path.abspath(__file__))), ".local", "emu-spike-out"))
    ap.add_argument("--seconds", type=float, default=90)
    ap.add_argument("--frames", type=int, default=12)
    ap.add_argument("--bench", type=int, default=0,
                    help="run at most N guest instructions and report speed")
    ap.add_argument("--quiet", action="store_true")
    ap.add_argument("--monitor", action="store_true",
                    help="log call count / last API every 10s")
    ap.add_argument("--watch-stack", action="store_true")
    ap.add_argument("--sample", action="store_true",
                    help="log guest eip/registers every 5 s")
    ap.add_argument("--native-stricmp", action="store_true",
                    help="replace guest stricmp (0x766520) with a Python hook")
    ap.add_argument("--probe", action="store_true",
                    help="install diagnostic guest-address probes")
    args = ap.parse_args()
    if not args.exe or not args.data_root:
        ap.error("pass --exe and --data-root (or set EMPEROR_EXE and EMPEROR_GAMEDATA_ROOT)")

    os.makedirs(args.out, exist_ok=True)
    log = Logger(os.path.join(args.out, "run.log"))
    m = None
    try:
        m = machine.Machine(args.exe, args.data_root, args.out,
                            log=log, verbose=not args.quiet)
        handlers_kernel32._init_state(m)
        handlers_user32._init_state(m)
        handlers_gdi32._init_state(m)
        handlers_ddraw._init_state(m)
        handlers_media._init_state(m)
        m.stricmp_stats = {"calls": 0, "pairs": set()}
        if args.native_stricmp:
            m.add_native(0x766520, 2, True, native_stricmp, "stricmp")
        if args.probe:
            m.add_probe(0x5CCE30, probe_loader)
            m.add_probe(0x5CCF70, probe_pump)
            m.add_probe(0x536B20, probe_frontend)
            m.add_probe(0x536BA8, probe_screens)
            m.add_probe(0x475A35, _loop_probe("a35"))
            m.add_probe(0x475A58, _loop_probe("a58"))
            m.add_probe(0x475B00, _loop_probe("b00"))
            m.add_probe(0x475B3D, _loop_probe("b3d"))
        m.max_frames = args.frames
        m.deadline = time.time() + args.seconds
        m.bench_count = args.bench
        m.watch_stack = args.watch_stack
        m.sample = args.sample
        if args.monitor:
            def mon():
                try:
                    while not m.finished:
                        time.sleep(10)
                        last = m.calls[-1][0] if m.calls else "-"
                        log("MON t=%.0fs calls=%d frames=%d last=%s heap=0x%x" % (
                            time.time() - m.wall_start, len(m.calls), m.frame_count,
                            last, m.heap_brk))
                        try:
                            import resource
                            rss = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1e6
                        except Exception:
                            rss = 0
                        log("MON mem maxrss=%.0fMB regions=%d mapped=%.0fMB" % (
                            rss, len(m.mapped),
                            sum(b - a for a, b in m.mapped) / 1048576.0))
                        st = getattr(m, "stricmp_stats", None)
                        if st:
                            log("MON stricmp calls=%d unique<=%d" % (
                                st["calls"], len(st["pairs"])))
                except Exception:
                    pass
            threading.Thread(target=mon, daemon=True).start()
        t0 = time.time()
        m.start()
        wall = time.time() - t0
        log("")
        log("SUMMARY stop=%s wall=%.2fs api=%.2fs calls=%d frames=%d" % (
            m.stop_reason, wall, m.api_time, len(m.calls), m.frame_count))
        guest = max(wall - m.api_time, 1e-6)
        log("CHUNKS %d x <=50000 guest instr, guest wall %.2fs => <=%.0f instr/s" % (
            m.chunks, guest, m.chunks * 50000.0 / guest))
        if args.bench:
            pure = max(wall - m.api_time, 1e-6)
            log("BENCH %d instructions in %.2fs (guest %.2fs) = %.0f instr/s" % (
                args.bench, wall, pure, args.bench / pure))
        log("APIS: " + ", ".join("%s=%d" % (d, len(v))
                                 for d, v in sorted(implemented().items())))
        for k, v in sorted(m.api_times.items(), key=lambda kv: -kv[1])[:12]:
            log("SLOW %-42s %7.2fs %6d calls" % (k, v, m.call_counts.get(k, 0)))
        with open(os.path.join(args.out, "calls.txt"), "w") as f:
            for i, (key, av, ret) in enumerate(m.calls):
                f.write("%5d %-42s %-60s ret=0x%08x\n" % (
                    i, key, " ".join("0x%x" % x for x in av), ret))
        with open(os.path.join(args.out, "summary.txt"), "w") as f:
            f.write("stop: %s\n" % m.stop_reason)
            f.write("calls: %d\nframes: %d\n" % (len(m.calls), m.frame_count))
            f.write("chunks: %d (upper bound %d guest instructions, %.0f instr/s)\n" % (
                m.chunks, m.chunks * 50000, m.chunks * 50000.0 / guest))
            f.write("api counts:\n")
            for k, v in sorted(m.call_counts.items(), key=lambda kv: -kv[1]):
                f.write("  %-44s %d\n" % (k, v))
            f.write("first 40:\n")
            for key, av, ret in m.calls[:40]:
                f.write("  %-40s %s\n" % (key, " ".join("0x%x" % x for x in av)))
            f.write("last 20:\n")
            for key, av, ret in m.calls[-20:]:
                f.write("  %-40s %s\n" % (key, " ".join("0x%x" % x for x in av)))
        if m.stop_reason and "unimplemented" in m.stop_reason:
            return 2
        return 0
    except Exception:
        traceback.print_exc()
        log("EXCEPTION:\n" + traceback.format_exc())
        return 3
    finally:
        log.close()


if __name__ == "__main__":
    sys.exit(main())
