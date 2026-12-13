#!/usr/bin/env python3
"""Emperor x86 emulator spike runner.

Reference run (original code loads a SAV, runs N city updates, saves):
the parent idles to the main menu, then a forked child drives the UI.

  exps.json: [{"name":"save","script":"emu_spike/scripts/load_first_save_ack.json","seconds":1800,
               "frames":0,"updates":5,"save":"emu02"}]
  run.py --seconds 1800 --quiet --frames 0 --until-screen 60 --fixed-clock \\
      --fork-experiments exps.json --out .local/<dir>

The SAV lands in <out>/exp_save/fs/save/<player>/.  A single run with
--script/--updates/--save-name does not reach the city (the script's screen
counts assume the fork), and --frames defaults to 12, which stops early.
The acknowledgement script uses the original OK button for an observed
in-game message; use load_first_save.json to leave that message open.
Fork experiments may set diagnostic_capture_at_or_after_ms to wait until
the given absolute guest clock time before dumping frames. Unlike the
mode/settle filter, this also captures a popup whose mode is not yet known.
"""

import argparse
import os
import shutil
import struct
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
import input as scripted_input
import videomode
from api import implemented
from unicorn.x86_const import (
    UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP,
)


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


def chain_checkpoint(m):
    """Fork a serializer when the next checkpoint's update has completed."""
    checkpoints = getattr(m, "chain_checkpoints", None)
    if checkpoints and m.update_count == checkpoints[0]["updates"]:
        exp = checkpoints.pop(0)
        # Fork before executing the next update: only the child stops and
        # serializes, leaving the continuing guest and its clock untouched.
        pid = os.fork()
        if pid == 0:
            m.chain_save = exp
            m.updates_target = exp["updates"]
            m.stop_reason = "reached %d city updates" % m.updates_target
            m.uc.emu_stop()
            return
        _, status = os.waitpid(pid, 0)
        if status:
            m.stop_reason = "checkpoint serializer failed (%d)" % status
            m.uc.emu_stop()
            return
        if not checkpoints:
            m.stop_reason = "chain complete"
            m.uc.emu_stop()
            return


def probe_city_update(m, addr):
    """0x5371a0: the admitted city update called by 0x536b20's frame loop."""
    chain_checkpoint(m)
    reason = getattr(m, "stop_reason", None)
    if getattr(m, "chain_save", None) or reason == "chain complete" or str(reason).startswith("checkpoint serializer failed"):
        return
    target = getattr(m, "updates_target", 0)
    if target and m.update_count >= target:
        m.stop_reason = "reached %d city updates" % target
        m.uc.emu_stop()
        return
    m.update_count += 1
    if m.update_count == 1:
        m.log("MARKET_CLOCK_LOG complete=1")
        m.log("MISSION_CLOCK_LOG complete=1")
    now = time.time()
    m.update_times.append((m.update_count, now, m.now_ms()))
    if m.update_count <= 3 or m.update_count % 10 == 0:
        m.log("UPDATE %d wall=%.3f guest_ms=%d" % (
            m.update_count, now - m.wall_start, m.now_ms()))


def probe_farmer_clock(m, addr):
    """Record the original's time input, not a value inferred from the save."""
    if m.update_count:
        m.log("FARM_CLOCK update=%d address=%x value=%d" % (
            m.update_count, addr, m.get_reg(UC_X86_REG_EAX)))


def probe_market_clock(m, addr):
    """Record the Market's host-clock input for replay."""
    if m.update_count:
        m.log("MARKET_CLOCK update=%d address=%08x value=%d" % (
            m.update_count, addr, m.get_reg(UC_X86_REG_EAX)))


def probe_mission_clock(m, addr):
    """535547 receives GetTickCount before its low nibble advances the city RNG."""
    if m.update_count:
        m.log("MISSION_CLOCK update=%d address=%08x value=%d" % (
            m.update_count, addr, m.get_reg(UC_X86_REG_EAX)))


def trigger_save(m, name, log):
    """Write a SAV by replaying the city save-screen's own write sequence.

    HYPOTHESIS(save-fn-direct): the save screen's write branch at 0x5348e0
    constructs a file object (0x447b70), opens "save\\<player>\\<name>.sav"
    with mode 0x1001 (0x447c90), wraps it in a stream (0x7803c1) and calls the
    original serializer 0x52fda0; the same call sequence is replayed here from
    a host-built stub because the scripted clicks did not reach that branch.
    """
    if not name:
        return None
    import struct as _struct
    # 0x447b70 constructs a large file object (fields up to +0x11a88), so the
    # object needs ~0x12000 bytes of its own.
    page = m.alloc_pages(0x40000)
    E = page + 0x100           # stream object
    A = page + 0x2000          # file object (~0x12000 bytes)
    PATH = page + 0x1E000
    CODE = page + 0x1F000
    trap_stack = page + 0x3FE00
    trap = page + 0x3FF00
    m.write(trap, b"\xc3")
    # The game's own caller builds this with 0x43ab10 (save\<player>) plus
    # "%s\%s.sav"; read the player name the game currently has in 0x10de0e4.
    player = bytes(m.read(0x10DE0E4, 64)).split(b"\x00")[0]
    winpath = b"save\\" + player + b"\\" + name.encode("ascii", "replace") + b".sav"
    m.write(PATH, winpath + b"\x00")
    m.write(0x130F930, name.encode("ascii", "replace") + b"\x00")
    code = bytearray()

    def emit(*bs):
        code.extend(bs)

    def imm32(v):
        emit(*_struct.pack("<I", v & 0xFFFFFFFF))

    def call(target):
        emit(0xE8)
        rel = (target - (CODE + len(code) + 4)) & 0xFFFFFFFF
        imm32(rel)

    def this(addr):
        emit(0xB9)
        imm32(addr)

    emit(0x31, 0xC9)              # xor ecx,ecx
    call(0x52A280)                # prepare the save buffers
    emit(0x6A, 0x00)              # push 0
    this(0xC5DB78)
    call(0x408C60)
    emit(0x8B, 0xC8)              # mov ecx, eax
    call(0x482680)
    this(A)
    call(0x447B70)                # construct file object
    emit(0x6A, 0x00)              # push 0
    emit(0x68); imm32(0x1001)     # push 0x1001 (write+create)
    emit(0x68); imm32(PATH)       # push path
    this(A)
    call(0x447C90)                # open
    emit(0x85, 0xC0)              # test eax,eax
    jz_at = len(code)
    emit(0x74, 0x00)              # jz fail (patched)
    emit(0x6A, 0x00)
    emit(0x68); imm32(0x1000)
    emit(0x6A, 0x00)
    emit(0x68); imm32(A)
    this(E)
    call(0x7803C1)                # stream over file
    this(E)
    emit(0x6A, 0x00)
    emit(0x68); imm32(E)
    call(0x52FDA0)                # original save serializer
    emit(0x83, 0xC4, 0x08)        # add esp, 8
    this(E)
    call(0x780525)                # flush
    this(A)
    call(0x448250)                # close file
    this(E)
    call(0x78049D)                # destroy stream
    this(A)
    call(0x447C10)                # destroy file object
    emit(0xB8); imm32(1)          # mov eax,1
    emit(0xBC); imm32(trap_stack)  # mov esp, trap_stack
    emit(0x68); imm32(trap)        # push trap
    emit(0xC3)                     # ret
    fail = len(code)
    emit(0x31, 0xC0)              # xor eax,eax
    emit(0xBC); imm32(trap_stack)  # mov esp, trap_stack
    emit(0x68); imm32(trap)        # push trap
    emit(0xC3)
    code[jz_at + 1] = (fail - (jz_at + 2)) & 0xFF
    m.write(CODE, bytes(code))
    log("SAVE stub name=%s path=%s code=0x%x len=%d" % (
        name, m.read_cstr(PATH), CODE, len(code)))
    ctx = m.uc.context_save()
    m.set_reg(UC_X86_REG_ESP, trap_stack)
    m.set_reg(UC_X86_REG_EAX, 0)
    err = None
    t0 = time.time()
    try:
        m.uc.emu_start(CODE, trap, count=400000000)
    except Exception as exc:
        err = exc
    ret = m.get_reg(UC_X86_REG_EAX)
    finished = err is None and m.get_reg(UC_X86_REG_EIP) == trap and ret == 1
    m.log("SAVE serializer eax=0x%x eip=0x%x wall=%.2fs%s" % (
        ret, m.get_reg(UC_X86_REG_EIP), time.time() - t0,
        "" if err is None else " err=%r" % (err,)))
    m.uc.context_restore(ctx)
    log("SAVE returned 0x%x" % ret)
    base = os.path.join(m.out_dir, "fs")
    for root, _dirs, files in os.walk(base):
        for fn in files:
            if fn.lower().endswith(".sav"):
                full = os.path.join(root, fn)
                log("SAVE file %s (%d bytes)" % (full, os.path.getsize(full)))
    return finished


def save_after_target(m, name, log):
    """Never present a timeout or partial serializer run as a reference SAV."""
    if m.updates_target and m.stop_reason != "reached %d city updates" % m.updates_target:
        log("SAVE skipped: update target not reached (%s)" % m.stop_reason)
        return False
    return trigger_save(m, name, log)


def probe_wndproc(m, addr):
    from unicorn.x86_const import UC_X86_REG_ESP
    esp = m.get_reg(UC_X86_REG_ESP)
    hwnd, msg, wp, lp = [m.read_u32(esp + 4 + 4 * i) for i in range(4)]
    if 0x200 <= msg <= 0x20F or msg in (0x100, 0x101, 0x102):
        m.log("  WNDPROC hwnd=0x%x msg=0x%x wp=0x%x lp=0x%x obj=0x%x keys=%02x" % (
            hwnd, msg, wp, lp, m.read_u32(0xC05800), m.read_u8(0x10DE073)))


def probe_mouse_poll(m, addr):
    m._mouse_poll_n = getattr(m, "_mouse_poll_n", 0) + 1
    n = m._mouse_poll_n
    ui = (m.read_i32(0x10DE0A0), m.read_i32(0x10DE09C))
    flags = (m.read_u8(0x10DE06F), m.read_u8(0x10DE070))
    changed = ui != getattr(m, "_last_ui", None) or any(flags)
    if changed:
        m._last_ui = ui
    if not changed and n > 5:
        return
    m.log("  MOUSEPOLL #%d cur=%d,%d mode=%02x queue=%d ui=%d,%d raw=%d,%d "
          "edge=%d btn=%02x click=%d,%d" % (
        n, m.read_i32(0x10DE030), m.read_i32(0x10DE02C),
        m.read_u8(0x10DE045), len(m.msg_queue),
        m.read_i32(0x10DE0A0), m.read_i32(0x10DE09C),
        struct.unpack("<h", m.read(0x10DE074, 2))[0],
        struct.unpack("<h", m.read(0x10DE076, 2))[0],
        m.read_u32(0x10DE038), m.read_u8(0x10DE073),
        m.read_u8(0x10DE06F), m.read_u8(0x10DE070)))


def _named_probe(tag):
    def probe(m, addr):
        m._named = getattr(m, "_named", {})
        n = m._named.get(tag, 0) + 1
        m._named[tag] = n
        if n <= 40:
            from unicorn.x86_const import UC_X86_REG_ECX
            m.log("  %s #%d ecx=0x%x mode=%02x keys=%02x left=%d right=%d" % (
                tag, n, m.get_reg(UC_X86_REG_ECX), m.read_u8(0x10DE045),
                m.read_u8(0x10DE073), m.read_u8(0x10DE06F),
                m.read_u8(0x10DE070)))
    return probe


class Logger:
    def __init__(self, path, append=False):
        self.path = path
        self.lines = []
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.f = open(path, "a" if append else "w", encoding="utf-8")

    def __call__(self, msg):
        if self.f.closed:
            return
        print(msg, flush=True)
        self.lines.append(msg)
        self.f.write(msg + "\n")
        self.f.flush()

    def close(self):
        self.f.close()


def validate_fork_start(presents, required, reason):
    if required and presents < required:
        raise RuntimeError("refusing original experiment fork: reached %d/%d required presents (%s)" %
                           (presents, required, reason or "no stop reason"))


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
    ap.add_argument("--extra-probe", type=lambda value: int(value, 0), default=None,
                    help="install an additional no-op code probe at ADDRESS")
    ap.add_argument("--screen", choices=["native", "config"], default="native",
                    help="native: force the retail 1024x768 display mode")
    ap.add_argument("--script", default=None,
                    help="JSON script of timed mouse/keyboard events")
    ap.add_argument("--fixed-clock", action="store_true",
                    help="derive guest time from instruction count; fixed epoch")
    ap.add_argument("--find-filter", default=None,
                    help="JSON mapping enumerated Windows wildcard paths to "
                         "the allowed entry names")
    ap.add_argument("--strict-find-filter", action="store_true",
                    help="refuse unlisted wildcard enumerations instead of treating them as empty")
    ap.add_argument("--dump-every-ms", type=int, default=0,
                    help="dump at most one primary frame per N guest ms")
    ap.add_argument("--updates", type=int, default=0,
                    help="stop after N original city updates (0x5371a0)")
    ap.add_argument("--save-name", default=None,
                    help="after the run stops, replay the save screen's write "
                         "sequence (serializer 0x52fda0) with this .sav base name")
    ap.add_argument("--chunk", type=int, default=50000,
                    help="guest instructions per cooperative scheduler slice")
    ap.add_argument("--dump-mem", action="append", default=[],
                    metavar="ADDR:SIZE",
                    help="write guest memory range to <out>/mem_ADDR.bin at stop "
                         "(may be repeated); useful for runtime-generated code")
    ap.add_argument("--until-screen", type=int, default=0,
                    help="stop after this many primary-surface presents")
    ap.add_argument("--fork-experiments", default=None,
                    help="JSON list of {name,script,seconds,frames} to run from "
                         "the stopped state, one forked child each")
    args = ap.parse_args()
    if not args.exe or not args.data_root:
        ap.error("pass --exe and --data-root (or set EMPEROR_EXE and EMPEROR_GAMEDATA_ROOT)")
    if args.strict_find_filter and not args.find_filter:
        ap.error("--strict-find-filter requires --find-filter")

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
        m.fixed_clock = args.fixed_clock
        m.strict_find_filter = args.strict_find_filter
        if args.find_filter:
            import json
            with open(args.find_filter, encoding="utf-8") as f:
                filters = json.load(f)
            m.find_filter = {key.replace("\\", "/").casefold():
                             {name.casefold() for name in names}
                             for key, names in filters.items()}
        m.input = scripted_input.InputScript(args.script) if args.script else None
        m.updates_target = args.updates
        m.dump_interval_ms = args.dump_every_ms
        m.stop_after_screen = args.until_screen
        if args.screen == "native":
            videomode.force_native_1024(m)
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
            m.add_probe(0x4766C0, probe_wndproc)
            m.add_probe(0x52B000, probe_mouse_poll)
            m.add_probe(0x477889, _named_probe("LBTNDOWN-switch"))
            m.add_probe(0x420A77, _named_probe("BTNDOWN-modal"))
            m.add_probe(0x41FD60, _named_probe("FD60"))
            m.add_probe(0x52B1C8, _named_probe("LEFT-EDGE"))
            m.add_probe(0x52B1EB, _named_probe("RIGHT-EDGE"))
        if args.extra_probe is not None:
            if args.extra_probe in m.probes or args.extra_probe in (
                    0x5371A0, 0x546A45, 0x535547, 0x4C38C2, 0x4C3B8C):
                ap.error("--extra-probe overlaps an existing probe")
            m.add_probe(args.extra_probe, lambda machine, address: None)
        for addr in (0x4C38C2, 0x4C3B8C):
            m.add_probe(addr, probe_farmer_clock)
        m.add_probe(0x546A45, probe_market_clock)
        m.add_probe(0x535547, probe_mission_clock)
        m.add_probe(0x5371A0, probe_city_update)
        m.max_frames = args.frames
        m.deadline = time.time() + args.seconds
        m.bench_count = args.bench
        m.chunk_size = args.chunk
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
        save_failed = bool(args.save_name and not save_after_target(m, args.save_name, log))
        for spec in args.dump_mem:
            try:
                base_s, size_s = spec.split(":")
                base, size = int(base_s, 0), int(size_s, 0)
                data = bytes(m.read(base, size))
            except Exception as exc:
                log("DUMP-MEM failed for %r: %s" % (spec, exc))
                continue
            path = os.path.join(args.out, "mem_%08x.bin" % base)
            with open(path, "wb") as f:
                f.write(data)
            log("DUMP-MEM 0x%08x..0x%08x -> %s (%d bytes)" % (
                base, base + size, path, len(data)))
        log("")
        log("SUMMARY stop=%s wall=%.2fs api=%.2fs calls=%d frames=%d" % (
            m.stop_reason, wall, m.api_time, len(m.calls), m.frame_count))
        log("UPDATES %d guest_ms=%d" % (m.update_count, m.now_ms()))
        if len(m.update_times) > 1:
            deltas = [(m.update_times[i][1] - m.update_times[i - 1][1],
                       m.update_times[i][2] - m.update_times[i - 1][2])
                      for i in range(1, len(m.update_times))]
            wall_ms = sum(d for d, _ in deltas) / len(deltas)
            guest_ms = sum(g for _, g in deltas) / len(deltas)
            log("UPDATE CADENCE mean wall=%.2fms guest=%.2fms over %d intervals" % (
                wall_ms * 1000.0, guest_ms, len(deltas)))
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
            f.write("updates: %d\n" % m.update_count)
            if len(m.update_times) > 1:
                deltas = [(m.update_times[i][1] - m.update_times[i - 1][1],
                           m.update_times[i][2] - m.update_times[i - 1][2])
                          for i in range(1, len(m.update_times))]
                wall = sorted(d for d, _ in deltas)
                guest = sorted(g for _, g in deltas)
                mid = len(wall) // 2
                f.write("update wall ms: mean %.3f median %.3f max %.3f\n" % (
                    sum(wall) / len(wall), wall[mid], wall[-1]))
                f.write("update guest ms: mean %.3f median %.3f max %.3f\n" % (
                    sum(guest) / len(guest), guest[mid], guest[-1]))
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
        if args.fork_experiments:
            validate_fork_start(m.screen_updates, args.until_screen, m.stop_reason)
            import json
            with open(args.fork_experiments, "r", encoding="utf-8") as f:
                exps = json.load(f)
            for exp in exps:
                name = exp.get("name") or ("exp%d" % len(m.calls))
                pid = os.fork()
                if pid == 0:
                    code = 0
                    try:
                        out = os.path.join(args.out, "exp_" + name)
                        os.makedirs(out, exist_ok=True)
                        m.log = Logger(os.path.join(out, "run.log"))
                        m.out_dir = out
                        m.frames_dir = os.path.join(out, "frames")
                        os.makedirs(m.frames_dir, exist_ok=True)
                        m.input = (scripted_input.InputScript(
                            exp["script"], wait_unknown_dialog=bool(exp.get("wait_unknown_dialog")))
                                   if exp.get("script") else None)
                        m.frame_count = 0
                        m.last_dump_ms = 0
                        m.screen_updates = 0
                        m.update_count = 0
                        m.update_times = []
                        m.max_frames = int(exp.get("frames", 20))
                        m.diagnostic_capture_mode = exp.get("diagnostic_capture_mode")
                        m.diagnostic_capture_after_ms = int(exp.get("diagnostic_capture_after_ms", 0))
                        m.diagnostic_capture_at_or_after_ms = exp.get("diagnostic_capture_at_or_after_ms", 0)
                        if (type(m.diagnostic_capture_at_or_after_ms) is not int or
                                m.diagnostic_capture_at_or_after_ms < 0):
                            raise ValueError("diagnostic_capture_at_or_after_ms must be a nonnegative integer")
                        m._diagnostic_mode_since = None
                        m.stop_after_screen = int(exp.get("until_screen", 0))
                        m.dump_interval_ms = int(exp.get("dump_every_ms", 0))
                        m.chain_checkpoints = exp.get("chain")
                        m.chain_checkpoint = lambda: chain_checkpoint(m)
                        m.updates_target = 0 if m.chain_checkpoints else int(exp.get("updates", 0))
                        if "fixed_clock" in exp:
                            if exp["fixed_clock"] and m._instruction_counter is None:
                                raise ValueError("fixed clock must be enabled before the parent starts")
                            m.fixed_clock = bool(exp["fixed_clock"])
                        if m.fixed_clock:
                            # now_ms() already includes instr/instr_per_ms;
                            # keep only the part not derived from instructions.
                            m.clock_bias_ms = (m.now_ms() -
                                               int(m.instr // m.instr_per_ms))
                        else:
                            m.clock_bias_ms = m.now_ms()
                        m.calls = []
                        m.log("EXP %s start guest_ms=%d eip=0x%x" % (
                            name, m.now_ms(), m.get_reg(UC_X86_REG_ECX) * 0))
                        m.resume(float(exp.get("seconds", 30)))
                        if getattr(m, "chain_save", None):
                            checkpoint = m.chain_save
                            checkpoint_out = os.path.join(args.out, "exp_" + checkpoint["name"])
                            os.makedirs(checkpoint_out, exist_ok=True)
                            m.log.close()
                            shutil.copyfile(m.log.path, os.path.join(checkpoint_out, "run.log"))
                            m.log = Logger(os.path.join(checkpoint_out, "run.log"), append=True)
                            m.out_dir = checkpoint_out
                            ok = save_after_target(m, checkpoint["save"], m.log)
                            m.log("EXP %s stop=%s frames=%d updates=%d guest_ms=%d" % (
                                checkpoint["name"], m.stop_reason, m.frame_count,
                                m.update_count, m.now_ms()))
                            m.log.close()
                            os._exit(0 if ok else 1)
                        if m.chain_checkpoints is not None:
                            if m.stop_reason != "chain complete":
                                raise RuntimeError("chain failed: %s" % m.stop_reason)
                            os._exit(0)
                        if exp.get("open_save_ui"):
                            # 0x5341d0 switches the city UI to its save/load
                            # screen (mode 0x58) and builds the slot list;
                            # HYPOTHESIS(save-ui-open): entering that screen
                            # from the host is equivalent to the menu command
                            # that normally calls it.
                            m.call_guest(0x5341D0, [], tag="open-save-ui")
                            if exp.get("script2"):
                                m.input = scripted_input.InputScript(exp["script2"])
                                m.input.shift(m.screen_updates, m.now_ms())
                            m.max_frames = int(exp.get("frames2", 40))
                            m.dump_interval_ms = 0
                            m.stop_after_screen = 0
                            m.updates_target = int(exp.get("updates2", 0))
                            m.resume(float(exp.get("seconds2", 40)))
                        if exp.get("save") and not save_after_target(m, exp["save"], m.log):
                            code = 1
                        for spec in exp.get("dump_mem", []):
                            base_s, size_s = spec.split(":")
                            base, size = int(base_s, 0), int(size_s, 0)
                            data = bytes(m.read(base, size))
                            path = os.path.join(out, "mem_%08x.bin" % base)
                            with open(path, "wb") as f:
                                f.write(data)
                            m.log("DUMP-MEM 0x%08x..0x%08x -> %s (%d bytes)" % (
                                base, base + size, path, len(data)))
                        if len(m.update_times) > 1:
                            d = [(m.update_times[i][1] - m.update_times[i - 1][1],
                                  m.update_times[i][2] - m.update_times[i - 1][2])
                                 for i in range(1, len(m.update_times))]
                            w = sorted(x for x, _ in d)
                            g = sorted(y for _, y in d)
                            m.log("CADENCE wall mean=%.3fms median=%.3fms max=%.3fms "
                                  "guest mean=%.3fms median=%.3fms over %d" % (
                                      sum(w) / len(w), w[len(w) // 2], w[-1],
                                      sum(g) / len(g), g[len(g) // 2], len(d)))
                        m.log("EXP %s stop=%s frames=%d updates=%d guest_ms=%d" % (
                            name, m.stop_reason, m.frame_count, m.update_count,
                            m.now_ms()))
                    except BaseException:
                        traceback.print_exc()
                        code = 1
                    finally:
                        try:
                            m.log.close()
                        except Exception:
                            pass
                        os._exit(code)
                else:
                    _, status = os.waitpid(pid, 0)
                    log("FORK experiment %s -> status %d (out=%s)" % (
                        name, status, os.path.join(args.out, "exp_" + name)))
                    if status:
                        save_failed = True
        if save_failed or (m.stop_reason and "unimplemented" in m.stop_reason):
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
