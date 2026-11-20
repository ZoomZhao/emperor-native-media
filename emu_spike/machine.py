"""Emulated Win32 machine: memory, stubs, dispatch, guest calls."""

import os
import struct
import threading
import time

from unicorn import (
    Uc, UcError,
    UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED, UC_HOOK_INTR,
    UC_HOOK_MEM_WRITE,
    UC_PROT_ALL,
)
from unicorn.x86_const import (
    UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDX,
    UC_X86_REG_ESI, UC_X86_REG_EDI, UC_X86_REG_EBP, UC_X86_REG_ESP,
    UC_X86_REG_EIP, UC_X86_REG_EFLAGS, UC_X86_REG_CS, UC_X86_REG_DS,
    UC_X86_REG_ES, UC_X86_REG_SS, UC_X86_REG_FS, UC_X86_REG_GS,
    UC_X86_REG_GDTR, UC_X86_REG_FS_BASE,
)

from pe_loader import PEImage

STUB_BASE = 0x70000000
STUB_SIZE = 0x10000
TRAMPOLINE = STUB_BASE + 0xE000
EXIT_TRAP = STUB_BASE + 0xE010
THREAD_TRAP = STUB_BASE + 0xE020

STACK_BASE = 0x00100000
STACK_SIZE = 0x00100000
STACK_TOP = STACK_BASE + STACK_SIZE - 0x100

TEB_ADDR = 0x7FFDD000
PEB_ADDR = 0x7FFDE000
GDT_ADDR = 0x7FFDC000

# One TEB per thread, each with its own GDT descriptor so fs:[...] differs.
TEB_SLOTS = [TEB_ADDR, 0x7FFD9000, 0x7FFD5000, 0x7FFD1000]
FS_SELECTORS = [0x20, 0x28, 0x30, 0x38]
THREAD_STACK_REGION = 0x05000000
THREAD_STACK_SIZE = 0x00100000

HEAP_REGION = 0x20000000
HEAP_REGION_SIZE = 0x20000000  # 512 MB reserved, mapped lazily
VIRT_REGION = 0x40000000
VIRT_REGION_SIZE = 0x20000000


class StopRun(Exception):
    pass


class ProcessExit(Exception):
    def __init__(self, code):
        self.code = code


class ThreadExit(Exception):
    """Guest thread ended (ExitThread)."""


class BlockThread(Exception):
    """Current thread blocks in an API call and must be re-run later."""


class ThreadContext:
    __slots__ = ("tid", "ctx", "deferred", "done", "teb", "fs", "stack_base",
                 "stack_top", "name", "handle", "blocked", "block_deadline",
                 "block_handle", "last_eip")

    def __init__(self, tid, teb, fs, stack_base, stack_top, name):
        self.tid = tid
        self.teb = teb
        self.fs = fs
        self.stack_base = stack_base
        self.stack_top = stack_top
        self.name = name
        self.ctx = None
        self.deferred = []
        self.done = False
        self.handle = 0
        self.blocked = False
        self.block_deadline = None
        self.block_handle = 0
        self.last_eip = 0


class Deferred:
    """Sentinel returned by handlers that redirected EIP to guest code."""


DEFER = Deferred()


class Stub:
    __slots__ = ("addr", "dll", "name", "nargs", "cdecl", "fn", "hits")

    def __init__(self, addr, dll, name, nargs, cdecl, fn):
        self.addr = addr
        self.dll = dll
        self.name = name
        self.nargs = nargs
        self.cdecl = cdecl
        self.fn = fn
        self.hits = 0

    @property
    def key(self):
        return "%s!%s" % (self.dll, self.name)


class Machine:
    def __init__(self, exe_path, data_root, out_dir, log=print, verbose=False):
        self.exe_path = exe_path
        self.data_root = os.path.abspath(data_root)
        self.out_dir = os.path.abspath(out_dir)
        self.log = log
        self.verbose = verbose
        self.image = PEImage(exe_path)
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.mapped = []  # (start, end)
        self.stubs_by_addr = {}
        self.stubs_by_key = {}
        self.natives = {}
        self.probes = {}
        self.stub_count = 0
        self.heap_brk = HEAP_REGION
        self.virt_brk = VIRT_REGION
        self.calls = []
        self.call_counts = {}
        self.stop_reason = None
        self.deferred = []
        self.allocations = {}
        self.next_alloc_id = 1
        self.handles = {}
        self.next_handle = 0x100
        self.last_error = 0
        self.installed = {}
        self.finished = False
        self.threads = []
        self.cur_thread = None
        self.main_thread = None
        self._next_thread_id = 0x1004
        self.wall_start = time.time()
        self.api_time = 0.0
        self.api_times = {}
        self.guest_calls = 0
        self.deadline = None
        self.bench_count = 0
        self.sample = False
        self.sample_period = 5.0
        self.chunks = 0
        self.watch_stack = False
        self.chunk_size = 50000
        self._watchdog_fired = False
        self._emu_stopped = False
        # Deterministic clock: when enabled, all guest time comes from the
        # executed-instruction count plus a bias that is only advanced when
        # every thread is sleeping.  See --fixed-clock in run.py.
        # HYPOTHESIS(fixed-clock-rate): 20,000 instructions per emulated
        # millisecond.  The rate is arbitrary; determinism only needs it to
        # be constant.
        self.fixed_clock = False
        self.instr_per_ms = 20000
        self.instr = 0
        self._instruction_counter = None
        self._rdtsc_addresses = set()
        self.clock_bias_ms = 0
        self.input = None
        self.screen_updates = 0
        self.stop_after_screen = 0
        self.update_count = 0
        self.update_times = []
        self.epoch = 946684800  # 2000-01-01T00:00:00Z, deterministic mode
        self._map_fixed()

    # ---------------------------------------------------------------- memory
    def _map(self, addr, size, prot=UC_PROT_ALL):
        size = (size + 0xFFF) & ~0xFFF
        if size > 0x400000:
            self.log("MAP 0x%08x size=0x%x (%.1f MB)" % (addr, size, size / 1048576.0))
        self.uc.mem_map(addr, size, prot)
        self.mapped.append((addr, addr + size))

    def _is_mapped(self, addr, size=1):
        for a, b in self.mapped:
            if a <= addr and addr + size <= b:
                return True
        return False

    def ensure(self, addr, size):
        """Map pages covering [addr, addr+size), coalescing missing runs."""
        if size > 0x1000000:
            import traceback
            self.log("HUGE ensure addr=0x%08x size=0x%x\n%s" % (
                addr, size, "".join(traceback.format_stack(limit=6))))
        start = addr & ~0xFFF
        end = (addr + size + 0xFFF) & ~0xFFF
        run_start = None
        for a in range(start, end, 0x1000):
            if self._is_mapped(a, 0x1000):
                if run_start is not None:
                    self._map(run_start, a - run_start)
                    run_start = None
            elif run_start is None:
                run_start = a
        if run_start is not None:
            self._map(run_start, end - run_start)

    def _map_fixed(self):
        self.image.load_into(self.uc)
        self.mapped.append((self.image.base,
                            self.image.base + ((self.image.size_of_image + 0xFFF) & ~0xFFF)))
        self._map(STACK_BASE, STACK_SIZE)
        self._map(GDT_ADDR, 0x3000)
        for teb in TEB_SLOTS[1:]:
            self._map(teb, 0x1000)
        self._map(THREAD_STACK_REGION, THREAD_STACK_SIZE * (len(TEB_SLOTS) - 1))
        self._map(STUB_BASE, STUB_SIZE)
        # Fill stubs with int3 so a missed hook is loud, then ret at each.
        self.uc.mem_write(STUB_BASE, b"\xcc" * STUB_SIZE)
        for probe in (TRAMPOLINE, EXIT_TRAP, THREAD_TRAP):
            self.uc.mem_write(probe, b"\xc3")

    def read(self, addr, size):
        if size < 0 or size > 0x4000000:
            self.log("HUGE READ addr=0x%08x size=%s (clamped)" % (addr, size))
            size = 0x4000000 if size > 0 else 0
        try:
            return self.uc.mem_read(addr, size)
        except UcError:
            self.ensure(addr, size)
            try:
                return self.uc.mem_read(addr, size)
            except UcError:
                return b"\x00" * size

    def write(self, addr, data):
        self.ensure(addr, len(data))
        # unicorn's mem_write needs bytes, not the bytearray that mem_read
        # hands back (Blt paths pass a read result straight through).
        self.uc.mem_write(addr, bytes(data))

    def read_u32(self, addr):
        return struct.unpack("<I", self.read(addr, 4))[0]

    def read_u16(self, addr):
        return struct.unpack("<H", self.read(addr, 2))[0]

    def read_u8(self, addr):
        return self.read(addr, 1)[0]

    def read_i32(self, addr):
        return struct.unpack("<i", self.read(addr, 4))[0]

    def write_u32(self, addr, val):
        self.write(addr, struct.pack("<I", val & 0xFFFFFFFF))

    def write_u16(self, addr, val):
        self.write(addr, struct.pack("<H", val & 0xFFFF))

    def write_u8(self, addr, val):
        self.write(addr, struct.pack("<B", val & 0xFF))

    def read_cstr(self, addr, maxlen=4096):
        if not addr:
            return ""
        out = bytearray()
        while len(out) < maxlen:
            chunk = self.read(addr + len(out), min(256, maxlen - len(out)))
            idx = chunk.find(b"\x00")
            if idx >= 0:
                out += chunk[:idx]
                break
            out += chunk
        return out.decode("latin1")

    def read_wstr(self, addr, maxlen=2048):
        if not addr:
            return ""
        raw = bytearray()
        remaining = maxlen * 2
        off = 0
        while remaining > 0:
            n = min(1024, remaining)
            chunk = bytes(self.read(addr + off, n))
            if len(chunk) < 2:
                break
            for i in range(0, len(chunk) - 1, 2):
                if chunk[i] == 0 and chunk[i + 1] == 0:
                    raw += chunk[:i]
                    return raw.decode("utf-16-le", "replace")
            raw += chunk
            off += len(chunk)
            remaining -= len(chunk)
        return raw.decode("utf-16-le", "replace")

    def write_cstr(self, addr, s, maxlen=None):
        if isinstance(s, str):
            data = s.encode("latin1", "replace") + b"\x00"
        else:
            data = s + b"\x00"
        if maxlen is not None:
            data = data[:maxlen]
            if len(data) < maxlen:
                data = data + b"\x00" * (maxlen - len(data))
            else:
                data = data[:-1] + b"\x00"
        self.write(addr, data)
        return len(data)

    def write_wstr(self, addr, s):
        data = (s + "\x00").encode("utf-16-le")
        self.write(addr, data)
        return len(data)

    def alloc(self, size, align=16, zero=True):
        if size > 0x400000:
            self.log("BIG heap alloc size=0x%x (%.1f MB)" % (size, size / 1048576.0))
        addr = (self.heap_brk + align - 1) & ~(align - 1)
        self.heap_brk = addr + size
        self.ensure(addr, size)
        if zero:
            self.write(addr, b"\x00" * size)
        self.allocations["h%d" % addr] = size
        return addr

    def alloc_pages(self, size):
        size = (size + 0xFFF) & ~0xFFF
        if size > 0x400000:
            self.log("BIG page alloc size=0x%x (%.1f MB)" % (size, size / 1048576.0))
        addr = self.virt_brk
        self.virt_brk = addr + size
        self.ensure(addr, size)
        return addr

    # ---------------------------------------------------------------- CPU
    def get_reg(self, r):
        return self.uc.reg_read(r)

    def set_reg(self, r, v):
        self.uc.reg_write(r, v & 0xFFFFFFFF)

    # ---------------------------------------------------------------- clock
    def now_ms(self):
        """Guest millisecond clock used by GetTickCount/timeGetTime/input."""
        if self.fixed_clock:
            counter = getattr(self, "_instruction_counter", None)
            instr = counter.value.value if counter is not None else self.instr
            return int(instr // self.instr_per_ms) + self.clock_bias_ms
        return int((time.time() - self.wall_start) * 1000)

    def now_seconds(self):
        return self.now_ms() // 1000

    def advance_clock_to(self, ms):
        """Fixed-clock mode: move virtual time forward to a sleeping deadline."""
        if not self.fixed_clock:
            return
        cur = self.now_ms()
        if ms > cur:
            self.clock_bias_ms += int(ms) - cur

    # ------------------------------------------------------- guest call
    def call_guest(self, fn, args=(), this=0, count=400000000, tag="call"):
        """Call one guest function from a scratch stack and return EAX.

        HYPOTHESIS(host-guest-call): the cooperative scheduler is not running
        while this executes, so a routine that only uses the guest heap and the
        Win32 stubs (e.g. the original SAV writer 0x4fd2a0) behaves as it does
        when the game itself calls it.  Only used to trigger an original
        routine after the run loop has stopped.
        """
        if getattr(self, "_in_guest_call", False):
            raise RuntimeError("call_guest nested")
        self._in_guest_call = True
        try:
            scratch = getattr(self, "_scratch_stack", None)
            if scratch is None:
                scratch = self.alloc_pages(0x40000)
                self._scratch_stack = scratch
                self._scratch_trap = scratch + 0x3FF00
                self.write(self._scratch_trap, b"\xc3")  # ret: emu_start target
            ctx = self.uc.context_save()
            esp = self._scratch_trap - 0x100
            for arg in reversed(list(args)):
                esp -= 4
                self.write_u32(esp, arg)
            esp -= 4
            self.write_u32(esp, self._scratch_trap)
            self.set_reg(UC_X86_REG_ESP, esp)
            self.set_reg(UC_X86_REG_ECX, this)
            self.set_reg(UC_X86_REG_EAX, 0)
            self.write_u32(self._scratch_trap - 8, 0)
            self.log("GUEST-CALL %s fn=0x%08x this=0x%x args=%s" % (
                tag, fn, this, " ".join("0x%x" % a for a in args)))
            t0 = time.time()
            try:
                self.uc.emu_start(fn, self._scratch_trap, count=count)
                err = None
            except Exception as exc:  # BlockThread / ThreadExit / UcError
                err = exc
            eax = self.get_reg(UC_X86_REG_EAX)
            eip = self.get_reg(UC_X86_REG_EIP)
            self.log("GUEST-CALL %s done eax=0x%x eip=0x%x wall=%.2fs%s" % (
                tag, eax, eip, time.time() - t0,
                "" if err is None else " err=%r" % (err,)))
            self.uc.context_restore(ctx)
            return eax
        finally:
            self._in_guest_call = False

    def push32(self, val):
        esp = (self.get_reg(UC_X86_REG_ESP) - 4) & 0xFFFFFFFF
        self.write_u32(esp, val)
        self.set_reg(UC_X86_REG_ESP, esp)

    def pop32(self):
        esp = self.get_reg(UC_X86_REG_ESP)
        val = self.read_u32(esp)
        self.set_reg(UC_X86_REG_ESP, (esp + 4) & 0xFFFFFFFF)
        return val

    def setup_cpu(self):
        u = self.uc
        self._reset_floating_point()
        gdt = bytearray(256)

        def desc(base, limit, access, flags):
            d = bytearray(8)
            struct.pack_into("<H", d, 0, limit & 0xFFFF)
            struct.pack_into("<H", d, 2, base & 0xFFFF)
            d[4] = (base >> 16) & 0xFF
            d[5] = access
            d[6] = ((limit >> 16) & 0x0F) | (flags & 0xF0)
            d[7] = (base >> 24) & 0xFF
            return d

        gdt[8:16] = desc(0, 0xFFFFF, 0x9A, 0xC0)
        gdt[16:24] = desc(0, 0xFFFFF, 0x92, 0xC0)
        gdt[24:32] = desc(0, 0xFFFFF, 0xFA, 0xC0)
        for i, teb in enumerate(TEB_SLOTS):
            off = FS_SELECTORS[i]
            gdt[off:off + 8] = desc(teb, 0xFFF, 0x92, 0x40)
        self.write(GDT_ADDR, bytes(gdt))
        u.reg_write(UC_X86_REG_GDTR, (0, GDT_ADDR, 256 - 1, 0))
        # Loading CS needs a far jump; the reset CS (base 0) is already correct.
        u.reg_write(UC_X86_REG_DS, 0x10)
        u.reg_write(UC_X86_REG_ES, 0x10)
        u.reg_write(UC_X86_REG_SS, 0x10)
        u.reg_write(UC_X86_REG_FS, 0x20)
        u.reg_write(UC_X86_REG_EBP, 0)
        u.reg_write(UC_X86_REG_ESP, STACK_TOP)
        u.reg_write(UC_X86_REG_EIP, self.image.entry)
        # TEB
        self.write_u32(TEB_ADDR + 0x00, 0xFFFFFFFF)  # SEH chain end
        self.write_u32(TEB_ADDR + 0x04, STACK_TOP)
        self.write_u32(TEB_ADDR + 0x08, STACK_BASE)
        self.write_u32(TEB_ADDR + 0x18, TEB_ADDR)
        self.write_u32(TEB_ADDR + 0x20, 0x00001000)  # client id process
        self.write_u32(TEB_ADDR + 0x24, 0x00001004)  # client id thread
        self.write_u32(TEB_ADDR + 0x2C, 0)
        self.write_u32(TEB_ADDR + 0x30, PEB_ADDR)
        # PEB
        self.write_u32(PEB_ADDR + 0x00, 0)
        self.write_u8(PEB_ADDR + 0x02, 0)  # not being debugged
        self.write_u32(PEB_ADDR + 0x08, self.image.base)
        procparams = self.alloc(0x100, 128)
        self.write_u32(PEB_ADDR + 0x10, procparams)
        # Push a return trap so a returning entry point exits cleanly.
        self.push32(EXIT_TRAP)
        self.main_thread = ThreadContext(0x1004, TEB_ADDR, FS_SELECTORS[0],
                                         STACK_BASE, STACK_TOP, "main")
        self.threads.append(self.main_thread)

    def _reset_floating_point(self):
        # HYPOTHESIS(windows-x86-fp-initial-state): Windows/MSVC starts each
        # thread masked, round-to-nearest, with double x87 precision. Unicorn's
        # new Uc instead starts with zero control words and nonempty x87 tags.
        # The DATA1024 CRT tests for its expected 0x27f at 0x7734e6.
        # Confirm against the specific Windows version used for the original.
        from unicorn.x86_const import (UC_X86_REG_FPCW, UC_X86_REG_FPSW,
                                       UC_X86_REG_FPTAG, UC_X86_REG_MXCSR)
        for reg, value in ((UC_X86_REG_FPCW, 0x27f), (UC_X86_REG_FPSW, 0),
                           (UC_X86_REG_FPTAG, 0xffff), (UC_X86_REG_MXCSR, 0x1f80)):
            self.uc.reg_write(reg, value)

    def _fill_teb(self, teb, tid, stack_base, stack_top):
        self.write_u32(teb + 0x00, 0xFFFFFFFF)
        self.write_u32(teb + 0x04, stack_top)
        self.write_u32(teb + 0x08, stack_base)
        self.write_u32(teb + 0x18, teb)
        self.write_u32(teb + 0x20, 0x00001000)
        self.write_u32(teb + 0x24, tid)
        self.write_u32(teb + 0x2C, 0)
        self.write_u32(teb + 0x30, PEB_ADDR)

    def spawn_thread(self, start, param, name="worker"):
        """Create a guest thread context at `start(param)` (stdcall)."""
        if self.main_thread is None or self.main_thread.ctx is None:
            raise StopRun("spawn_thread before CPU setup")
        slot = None
        for i in range(1, len(TEB_SLOTS)):
            teb = TEB_SLOTS[i]
            if not any(t.teb == teb for t in self.threads):
                slot = i
                break
        if slot is None:
            self.log("  thread slots exhausted; running thread %s inline" % name)
            slot = 1
        teb = TEB_SLOTS[slot]
        fs = FS_SELECTORS[slot]
        base = THREAD_STACK_REGION + slot * THREAD_STACK_SIZE
        top = base + THREAD_STACK_SIZE
        self.ensure(base, THREAD_STACK_SIZE)
        self.write(base, b"\x00" * THREAD_STACK_SIZE)
        tid = self._next_thread_id
        self._next_thread_id += 4
        self._fill_teb(teb, tid, base, top - 0x100)
        saved = self.uc.context_save()
        self.uc.context_restore(self.main_thread.ctx)
        self._reset_floating_point()
        entry = top - 8
        self.write_u32(entry, THREAD_TRAP)
        self.write_u32(entry + 4, param)
        for reg in (UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX,
                    UC_X86_REG_EDX, UC_X86_REG_ESI, UC_X86_REG_EDI,
                    UC_X86_REG_EBP):
            self.uc.reg_write(reg, 0)
        self.uc.reg_write(UC_X86_REG_ESP, entry)
        self.uc.reg_write(UC_X86_REG_EIP, start)
        self.uc.reg_write(UC_X86_REG_EFLAGS, 0x202)
        self.uc.reg_write(UC_X86_REG_FS, fs)
        th = ThreadContext(tid, teb, fs, base, top - 0x100, name)
        th.ctx = self.uc.context_save()
        self.uc.context_restore(saved)
        self.threads.append(th)
        return th

    # ------------------------------------------------------------ blocking
    SLEEP_HANDLE = 0xFFFFFFFF

    def block_current(self, handle, timeout_ms):
        # HYPOTHESIS(threads): blocking is cooperative and wall-clock based;
        # Windows wait/event semantics and priority are not modelled.
        th = self.cur_thread
        if th is None:
            raise BlockThread()
        th.blocked = True
        th.block_handle = handle
        th.block_deadline = (None if timeout_ms == 0xFFFFFFFF
                             else self.now_ms() + max(0, timeout_ms))
        raise BlockThread()

    def wake_handle(self, handle):
        for th in self.threads:
            if th.blocked and th.block_handle == handle:
                th.blocked = False
                th.block_handle = 0
                th.block_deadline = None

    def finish_thread(self, th):
        if th.done:
            return
        th.done = True
        h = th.handle
        if h and h in self.handles:
            self.handles[h]["done"] = True
        self.wake_handle(h)

    # ---------------------------------------------------------------- stubs
    def add_stub(self, dll, name, nargs=0, cdecl=False, fn=None, reuse=True):
        from api import norm
        key = (norm(dll), name)
        if reuse and key in self.stubs_by_key:
            st = self.stubs_by_key[key]
            if nargs:
                st.nargs = nargs
            if fn is not None:
                st.fn = fn
            return st
        if self.stub_count >= (STUB_SIZE - 0x100) // 16:
            raise StopRun("stub table exhausted")
        addr = STUB_BASE + 16 * self.stub_count
        self.stub_count += 1
        st = Stub(addr, dll, name, nargs, cdecl, fn)
        self.stubs_by_addr[addr] = st
        self.stubs_by_key[key] = st
        self.uc.mem_write(addr, b"\xc3")
        return st

    def install_iat(self):
        from api import lookup
        for dll, name, iat in self.image.imports:
            info = lookup(dll, name)
            nargs = info.nargs if info else 0
            cdecl = info.cdecl if info else False
            fn = info.fn if info else None
            st = self.add_stub(dll, name, nargs=nargs, cdecl=cdecl, fn=fn)
            self.write_u32(iat, st.addr)

    def stub_for_name(self, dll, name):
        from api import lookup, norm
        key = (norm(dll), name)
        if key in self.stubs_by_key:
            return self.stubs_by_key[key]
        info = lookup(dll, name)
        return self.add_stub(dll, name,
                             nargs=info.nargs if info else 0,
                             cdecl=info.cdecl if info else False,
                             fn=info.fn if info else None)

    def add_native(self, addr, nargs, cdecl, fn, name):
        """Replace a guest leaf function with a Python implementation.

        Purely an optimisation: semantics must match the guest code exactly.
        `fn(m, args)` returns an int, or None to fall back to guest code.
        """
        st = Stub(addr, "guest", name, nargs, cdecl, fn)
        self.natives[addr] = st
        return st

    def add_probe(self, addr, fn):
        self.probes[addr] = fn

    # ---------------------------------------------------------------- dispatch
    def finish_call(self, stub, eax):
        esp = self.get_reg(UC_X86_REG_ESP)
        ret = self.read_u32(esp)
        lo, hi = self.image.base, self.image.base + self.image.size_of_image
        if not (lo <= ret < hi or STUB_BASE <= ret < STUB_BASE + STUB_SIZE):
            self.log("BAD RETURN %s ret=0x%08x esp=0x%08x eax=0x%x" % (
                stub.key, ret, esp, eax & 0xFFFFFFFF))
        esp += 4 + (0 if stub.cdecl else 4 * stub.nargs)
        self.set_reg(UC_X86_REG_ESP, esp)
        self.set_reg(UC_X86_REG_EAX, eax)
        self.set_reg(UC_X86_REG_EIP, ret)

    def defer(self, target, args, nargs, on_return=None, guest_cleanup=0):
        """Call guest function `target(args)`; then finish the current API call."""
        esp = self.get_reg(UC_X86_REG_ESP)
        self.deferred.append((nargs, on_return, guest_cleanup))
        for a in reversed(args):
            esp = (esp - 4) & 0xFFFFFFFF
            self.write_u32(esp, a)
        esp = (esp - 4) & 0xFFFFFFFF
        self.write_u32(esp, TRAMPOLINE)
        self.set_reg(UC_X86_REG_ESP, esp)
        self.set_reg(UC_X86_REG_EIP, target)
        self.guest_calls += 1
        return DEFER

    def _stub_hook(self, uc, address, size, user):
        if self.deadline is not None and time.time() > self.deadline:
            self.stop_reason = "wall clock limit"
            uc.emu_stop()
            return
        if address == TRAMPOLINE:
            esp = self.get_reg(UC_X86_REG_ESP)
            ret = self.read_u32(esp)
            esp = (esp + 4) & 0xFFFFFFFF
            nargs, on_return, guest_cleanup = self.deferred.pop()
            esp = (esp + guest_cleanup) & 0xFFFFFFFF
            eax = self.get_reg(UC_X86_REG_EAX)
            if on_return is not None:
                try:
                    v = on_return(eax)
                    if v is not None:
                        eax = v & 0xFFFFFFFF
                except ProcessExit:
                    raise
                except StopRun:
                    raise
            self.set_reg(UC_X86_REG_EAX, eax)
            self.set_reg(UC_X86_REG_EIP, ret)
            # esp already points past the API return address (it was popped
            # above); emulate `ret 4*nargs` only.  Adding another 4 here
            # shifted the caller's frame up by one dword on every deferred
            # API call (first hit: UpdateWindow's WM_PAINT).
            self.set_reg(UC_X86_REG_ESP, (esp + 4 * nargs) & 0xFFFFFFFF)
            return
        if address == EXIT_TRAP:
            esp = self.get_reg(UC_X86_REG_ESP)
            code = self.read_u32(esp)
            raise ProcessExit(code)
        if address == THREAD_TRAP:
            th = self.cur_thread
            if th is not None and th is not self.main_thread:
                self.log("  thread %s (tid=0x%x) returned" % (th.name, th.tid))
                self.finish_thread(th)
                uc.emu_stop()
                return
            raise ProcessExit(0)
        probe = self.probes.get(address)
        if probe is not None:
            probe(self, address)
            if address not in self._rdtsc_addresses:
                return
        if address in self._rdtsc_addresses:
            if self.fixed_clock:
                # HYPOTHESIS(fixed-rdtsc-rate): a tick per instruction visit
                # and the same rate during virtual sleeps stand in for the
                # original machine's unrecorded hardware counter rate.
                ticks = (self._instruction_counter.value.value +
                         self.clock_bias_ms * self.instr_per_ms)
                self.set_reg(UC_X86_REG_EAX, ticks)
                self.set_reg(UC_X86_REG_EDX, ticks >> 32)
                self.set_reg(UC_X86_REG_EIP, address + 2)
            return
        nat = self.natives.get(address)
        if nat is not None:
            esp = self.get_reg(UC_X86_REG_ESP)
            retaddr = self.read_u32(esp)
            args = [self.read_u32(esp + 4 + 4 * i) for i in range(nat.nargs)]
            nat.hits += 1
            self.call_counts[nat.key] = self.call_counts.get(nat.key, 0) + 1
            if self.verbose and nat.hits <= 3:
                self.log("NATIVE %-42s %s ret=0x%08x" % (
                    nat.key, " ".join("0x%x" % a for a in args), retaddr))
            try:
                result = nat.fn(self, args)
            except (StopRun, ProcessExit):
                raise
            if result is not None:
                self.finish_call(nat, result)
            return
        stub = self.stubs_by_addr.get(address)
        if stub is None:
            self.stop_reason = "executed unknown stub at 0x%08x" % address
            uc.emu_stop()
            return
        esp = self.get_reg(UC_X86_REG_ESP)
        retaddr = self.read_u32(esp)
        args = [self.read_u32(esp + 4 + 4 * i) for i in range(stub.nargs)]
        stub.hits += 1
        self.call_counts[stub.key] = self.call_counts.get(stub.key, 0) + 1
        self.calls.append((stub.key, args, retaddr))
        if self.verbose or stub.hits == 1:
            self.log("CALL %-42s %s  ret=0x%08x esp=0x%08x" % (
                stub.key, " ".join("0x%x" % a for a in args), retaddr, esp))
        t0 = time.perf_counter()
        tstart = t0
        try:
            if stub.fn is None:
                raise StopRun("unimplemented")
            result = stub.fn(self, args)
        except StopRun:
            self.api_time += time.perf_counter() - t0
            self.stop_reason = "unimplemented %s" % stub.key
            self.log("UNIMPLEMENTED %s  caller=0x%08x args=%s" % (
                stub.key, retaddr, " ".join("0x%x" % a for a in args)))
            uc.emu_stop()
            return
        except ProcessExit:
            raise
        self.api_time += time.perf_counter() - t0
        self.api_times[stub.key] = self.api_times.get(stub.key, 0.0) + (
            time.perf_counter() - tstart)
        if result is DEFER:
            return
        if result is None:
            result = 0
        self.finish_call(stub, result)

    def _unmapped_hook(self, uc, access, address, size, value, user):
        eip = self.get_reg(UC_X86_REG_EIP)
        self.stop_reason = "unmapped memory access at 0x%08x (eip=0x%08x)" % (address, eip)
        self.log("FAULT: %s at 0x%08x size=%d eip=0x%08x" % (
            {1: "read", 2: "write", 4: "fetch"}.get(access, str(access)),
            address, size, eip))
        uc.emu_stop()
        return False

    def _intr_hook(self, uc, intno, user):
        eip = self.get_reg(UC_X86_REG_EIP)
        self.log("INT %d at eip=0x%08x (ignored)" % (intno, eip))

    # ---------------------------------------------------------------- run
    def start(self):
        self.setup_cpu()
        self.install_iat()
        self._install_hooks()
        self.log("entry=0x%08x image=0x%08x-0x%08x" % (
            self.image.entry, self.image.base,
            self.image.base + self.image.size_of_image))
        self.main_thread.ctx = self.uc.context_save()
        self.cur_thread = self.main_thread
        self.deferred = self.main_thread.deferred
        self._run_loop()

    def _install_hooks(self):
        u = self.uc
        if self.fixed_clock:
            from instruction_counter import InstructionCounter
            self._instruction_counter = InstructionCounter(u, self.out_dir)
            # A code hook only fires at an instruction boundary, so scanning
            # executable sections for the opcode also safely includes byte
            # pairs that happen to occur inside a different instruction.
            for section, pe_section in zip(self.image.sections, self.image.pe.sections):
                _, va, virtual_size, raw_size, _ = section
                if not (pe_section.Characteristics & 0x20000000):
                    continue
                data = bytes(self.read(va, min(virtual_size, raw_size)))
                pos = data.find(b"\x0f\x31")
                while pos >= 0:
                    self._rdtsc_addresses.add(va + pos)
                    pos = data.find(b"\x0f\x31", pos + 1)
        u.hook_add(UC_HOOK_CODE, self._stub_hook, None, STUB_BASE, STUB_BASE + STUB_SIZE - 1)
        for addr in self.natives:
            u.hook_add(UC_HOOK_CODE, self._stub_hook, None, addr, addr)
        for addr in sorted(self.probes.keys() | self._rdtsc_addresses):
            u.hook_add(UC_HOOK_CODE, self._stub_hook, None, addr, addr)
        u.hook_add(UC_HOOK_MEM_UNMAPPED, self._unmapped_hook)
        u.hook_add(UC_HOOK_INTR, self._intr_hook)
        if self.watch_stack:
            def stack_write(uc, access, address, size, value, user):
                if 0x1FF000 <= address < 0x200000:
                    self.log("STACKWRITE addr=0x%08x size=%d val=0x%x eip=0x%08x" % (
                        address, size, value, self.get_reg(UC_X86_REG_EIP)))
                return True
            u.hook_add(UC_HOOK_MEM_WRITE, stack_write, None, 0x1FFC00, 0x1FFCFF)

    def resume(self, seconds):
        """Continue from the current saved thread contexts (used after fork)."""
        self.finished = False
        self.stop_reason = None
        self._watchdog_fired = False
        self._emu_stopped = False
        self.deadline = time.time() + seconds
        self.cur_thread = self.main_thread
        self.deferred = self.main_thread.deferred
        self._run_loop()

    def _run_loop(self):
        u = self.uc
        t0 = time.time()
        # Small round-robin slices: worker threads can spend thousands of
        # instructions inside API hooks, and the main thread must get a turn
        # to see the flags they set.
        chunk = self.bench_count or self.chunk_size
        total = 0
        watchdog_done = threading.Event()
        watchdog_thread = None
        if self.deadline is not None:
            deadline = self.deadline
            def watchdog():
                if watchdog_done.wait(max(0, deadline - time.time())):
                    return
                self._watchdog_fired = True
                try:
                    self.uc.emu_stop()
                except Exception:
                    pass
            watchdog_thread = threading.Thread(target=watchdog, daemon=True)
            watchdog_thread.start()
        try:
            while True:
                if self._watchdog_fired:
                    self.stop_reason = "wall clock limit"
                    break
                if self.deadline is not None and time.time() > self.deadline:
                    self._watchdog_fired = True
                    self.stop_reason = "wall clock limit"
                    break
                any_run = False
                for th in self.threads:
                    if th.done:
                        continue
                    if th.blocked:
                        if (th.block_deadline is not None and
                                self.now_ms() >= th.block_deadline):
                            # Resume the thread but keep it marked blocked:
                            # the API handler that blocked it must see
                            # th.blocked to return its timeout result and
                            # clear the flag itself.  Clearing it here made
                            # Sleep()/WaitForSingleObject() re-block forever.
                            pass
                        else:
                            continue
                    any_run = True
                    self.cur_thread = th
                    self.deferred = th.deferred
                    u.context_restore(th.ctx)
                    try:
                        u.emu_start(self.get_reg(UC_X86_REG_EIP), 0xFFFFFFFF,
                                    count=chunk)
                    except ThreadExit:
                        self.finish_thread(th)
                    except BlockThread:
                        pass
                    th.deferred = self.deferred
                    th.ctx = u.context_save()
                    th.last_eip = self.get_reg(UC_X86_REG_EIP)
                    counter = getattr(self, "_instruction_counter", None)
                    if counter is not None:
                        current_instr = counter.value.value
                        total += current_instr - self.instr
                        self.instr = current_instr
                    else:
                        total += chunk
                        self.instr += chunk
                    self.chunks += 1
                    if self.stop_reason or self._watchdog_fired:
                        break
                    if self.bench_count and total >= self.bench_count:
                        break
                if not any_run:
                    # Threads that are blocked but have a wake-up deadline
                    # (Sleep / wait timeout) keep the process alive; wait
                    # for the earliest deadline instead of declaring a
                    # deadlock.
                    wake_at = [t.block_deadline for t in self.threads
                               if not t.done and t.blocked and
                               t.block_deadline is not None]
                    if wake_at:
                        if self.fixed_clock:
                            # No thread can execute, so no instruction time
                            # passes; move virtual time to the next deadline.
                            self.advance_clock_to(min(wake_at))
                            continue
                        dt = (min(wake_at) - self.now_ms()) / 1000.0
                        if dt > 0:
                            time.sleep(min(dt, 0.005))
                        continue
                    if all(t.done for t in self.threads):
                        self.stop_reason = self.stop_reason or "all threads exited"
                    else:
                        self.stop_reason = (self.stop_reason or
                                            "all threads blocked (deadlock)")
                    break
                if self.sample:
                    now = time.time()
                    if now - getattr(self, "_last_sample", 0) >= self.sample_period:
                        self._last_sample = now
                        eip_now = self.get_reg(UC_X86_REG_EIP)
                        nm = ""
                        st = self.stubs_by_addr.get(eip_now)
                        if st is not None:
                            nm = " (" + st.key + ")"
                        self.log("SAMPLE t=%.1f Mi=%.0f eip=%08x%s esp=%08x ebp=%08x "
                                 "eax=%08x ecx=%08x edx=%08x esi=%08x edi=%08x th=%s" % (
                                     now - t0, total / 1e6, eip_now, nm,
                                     self.get_reg(UC_X86_REG_ESP),
                                     self.get_reg(UC_X86_REG_EBP),
                                     self.get_reg(UC_X86_REG_EAX),
                                     self.get_reg(UC_X86_REG_ECX),
                                     self.get_reg(UC_X86_REG_EDX),
                                     self.get_reg(UC_X86_REG_ESI),
                                     self.get_reg(UC_X86_REG_EDI),
                                     self.cur_thread.name if self.cur_thread else "-"))
                        self.log("  THREADS " + " ".join(
                            "%s:%08x%s%s" % (t.name, t.last_eip,
                                             "B" if t.blocked else
                                             ("X" if t.done else ""),
                                             ("(%.2fs)" % (t.block_deadline - now)
                                              if t.blocked and t.block_deadline
                                              else ""))
                            for t in self.threads))
                        self.log("  BACKTRACE " + " ".join(
                            "0x%08x" % a for a in self.walk_stack(8)))
                if self.stop_reason:
                    break
                if self.bench_count:
                    self.stop_reason = "instruction count reached"
                    break
        except ProcessExit as e:
            self.log("process exit code %d" % e.code)
            self.stop_reason = "ExitProcess(%d)" % e.code
        except StopRun as e:
            self.stop_reason = str(e)
        except UcError as e:
            eip = self.get_reg(UC_X86_REG_EIP)
            esp = self.get_reg(UC_X86_REG_ESP)
            self.stop_reason = "uc error %s at eip=0x%08x esp=0x%08x" % (e, eip, esp)
            self.log("UC ERROR %s eip=0x%08x" % (e, eip))
            self.dump_context(eip, esp)
        finally:
            # A watchdog belongs to this run, not to the subsequent serializer
            # or a later resume.  An old deadline must not stop guest code in
            # either of those phases at a host-time-dependent point.
            watchdog_done.set()
            if watchdog_thread is not None:
                watchdog_thread.join()
            self.deadline = None
        self.executed = total
        if not self.stop_reason:
            self.stop_reason = ("instruction count reached" if self.bench_count
                                else "emu_start returned")
        if self.stop_reason == "wall clock limit":
            eip = self.get_reg(UC_X86_REG_EIP)
            self.log("WALL CLOCK LIMIT at eip=0x%08x" % eip)
            self.dump_context(eip, self.get_reg(UC_X86_REG_ESP))
        self.finished = True
        self.log("stopped: %s (%.2fs, %d api calls)" % (
            self.stop_reason, time.time() - t0, len(self.calls)))

    def dump_context(self, eip, esp):
        self.log("  regs: eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x" % (
            self.get_reg(UC_X86_REG_EAX), self.get_reg(UC_X86_REG_EBX),
            self.get_reg(UC_X86_REG_ECX), self.get_reg(UC_X86_REG_EDX),
            self.get_reg(UC_X86_REG_ESI), self.get_reg(UC_X86_REG_EDI),
            self.get_reg(UC_X86_REG_EBP)))
        md = None
        try:
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        except Exception:
            return
        if eip < 0x10000:
            self.log("  (cannot disassemble eip=0x%08x)" % eip)
            return
        try:
            data = bytes(self.read(eip - 16, 48))
        except Exception:
            return
        self.log("--- code around eip ---")
        for i in md.disasm(data, eip - 16):
            mark = ">>" if i.address == eip else "  "
            self.log("%s %08x  %-20s %s %s" % (
                mark, i.address, i.bytes.hex(), i.mnemonic, i.op_str))
        self.log("--- stack ---")
        for i in range(8):
            self.log("  [esp+%02x] = 0x%08x" % (4 * i, self.read_u32(esp + 4 * i)))

    def snapshots(self):
        u = self.uc
        return {name: u.reg_read(reg) for name, reg in (
            ("eax", UC_X86_REG_EAX), ("ebx", UC_X86_REG_EBX),
            ("ecx", UC_X86_REG_ECX), ("edx", UC_X86_REG_EDX),
            ("esi", UC_X86_REG_ESI), ("edi", UC_X86_REG_EDI),
            ("ebp", UC_X86_REG_EBP), ("esp", UC_X86_REG_ESP),
            ("eip", UC_X86_REG_EIP), ("eflags", UC_X86_REG_EFLAGS))}

    def walk_stack(self, depth=8):
        """Follow saved EBP links; return the return addresses."""
        out = []
        ebp = self.get_reg(UC_X86_REG_EBP)
        for _ in range(depth):
            if not (0x00010000 <= ebp < 0x08000000):
                break
            nxt = self.read_u32(ebp)
            ret = self.read_u32(ebp + 4)
            out.append(ret)
            if nxt <= ebp:
                break
            ebp = nxt
        return out
