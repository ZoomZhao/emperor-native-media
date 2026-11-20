"""KERNEL32 handlers."""

import fnmatch
import os
import struct
import sys
import time

from api import api
import hostfs


WIN_EXE = "C:\\Emperor\\Emperor[CH].exe"
WIN_DIR = "C:\\Emperor"


def _init_state(m):
    if getattr(m, "k32_ready", False):
        return
    m.k32_ready = True
    m.files = {}
    m.virtual_file_times = {}
    m.finds = {}
    m.profile = {}
    m.modules = {}
    m.next_module = 1
    m.tls = {}
    m.next_tls = 0
    m.atoms = {}
    m.next_atom = 0xC000
    m.cwd = WIN_DIR
    m.proc_heap = 0x00A00000
    m.perf_freq = 1000000
    m.last_error = 0
    m.sync = {}
    m.current_dir = WIN_DIR
    m.env_a = 0
    m.env_w = 0
    m.cmdline = 0
    m.modname = 0


def _new_handle(m, obj):
    h = m.next_handle
    m.next_handle += 4
    m.handles[h] = obj
    return h


def _file(m, h):
    return m.handles.get(h)


def _set_error(m, e):
    m.last_error = e
    return 0


def _s32(v):
    return v - 0x100000000 if v & 0x80000000 else v


# ---------------------------------------------------------------- startup
@api("kernel32", "GetVersion", 0)
def GetVersion(m, a):
    return 0x0A280105  # HYPOTHESIS(version): report NT 5.1 build 2600


@api("kernel32", "GetVersionExA", 1)
def GetVersionExA(m, a):
    # HYPOTHESIS(version): mirrors GetVersion above.
    p = a[0]
    size = m.read_u32(p)
    m.write(p + 4, struct.pack("<IIII", 5, 1, 2600, 2))
    m.write(p + 20, b"\x00" * 128)
    return 1


@api("kernel32", "GetCommandLineA", 0)
def GetCommandLineA(m, a):
    if not m.cmdline:
        m.cmdline = m.alloc(256)
        m.write_cstr(m.cmdline, '"%s"' % WIN_EXE)
    return m.cmdline


@api("kernel32", "GetModuleFileNameA", 3)
def GetModuleFileNameA(m, a):
    hmod, buf, n = a
    name = m.modules.get(hmod, WIN_EXE)
    if hmod in (0, m.image.base):
        name = WIN_EXE
    s = name.encode("latin1") + b"\x00"
    if n:
        m.write(buf, s[:n - 1] + b"\x00")
    return min(len(s) - 1, max(n - 1, 0)) if n else len(s) - 1


@api("kernel32", "GetModuleHandleA", 1)
def GetModuleHandleA(m, a):
    name = m.read_cstr(a[0]) if a[0] else ""
    if not name:
        return m.image.base
    low = name.lower()
    if low.endswith("emperor[ch].exe") or low == "emperor[ch].exe":
        return m.image.base
    for h, n in m.modules.items():
        if n.lower() == low:
            return h
    h = 0x50000000 + 0x10000 * m.next_module
    m.next_module += 1
    m.modules[h] = name
    return h


@api("kernel32", "LoadLibraryA", 1)
def LoadLibraryA(m, a):
    name = m.read_cstr(a[0])
    if not name:
        return 0
    low = name.lower()
    for h, n in m.modules.items():
        if n.lower() == low:
            return h
    h = 0x50000000 + 0x10000 * m.next_module
    m.next_module += 1
    m.modules[h] = name
    m.log("  LoadLibraryA(%s) -> 0x%x (fake)" % (name, h))
    return h


@api("kernel32", "FreeLibrary", 1)
def FreeLibrary(m, a):
    return 1


@api("kernel32", "GetProcAddress", 2)
def GetProcAddress(m, a):
    hmod, namep = a
    if namep < 0x10000:
        name = "ORD%d" % namep
    else:
        name = m.read_cstr(namep)
    dll = m.modules.get(hmod, "")
    if not dll:
        dll = "unknown.dll"
    st = m.stub_for_name(os.path.basename(dll).lower(), name)
    m.log("  GetProcAddress(0x%x=%s, %s) -> 0x%x" % (hmod, dll, name, st.addr))
    return st.addr


@api("kernel32", "GetStartupInfoA", 1)
def GetStartupInfoA(m, a):
    p = a[0]
    m.write(p, b"\x00" * 68)
    m.write_u32(p, 68)
    return 0


@api("kernel32", "GetStdHandle", 1)
def GetStdHandle(m, a):
    n = a[0] & 0xFFFFFFFF
    return {0xFFFFFFF6: 3, 0xFFFFFFF5: 4, 0xFFFFFFF4: 5}.get(n, 3)


@api("kernel32", "SetStdHandle", 2)
def SetStdHandle(m, a):
    return 1


@api("kernel32", "GetFileType", 1)
def GetFileType(m, a):
    h = a[0]
    if h in (3, 4, 5):
        return 2
    f = m.handles.get(h)
    if f and f.get("kind") == "file":
        return 1
    return 0


@api("kernel32", "SetHandleCount", 1)
def SetHandleCount(m, a):
    return a[0]


# ---------------------------------------------------------------- environment
def _env_block(m, wide):
    entries = [
        "PATH=C:\\EMPEROR;C:\\WINDOWS;C:\\WINDOWS\\SYSTEM32",
        "TEMP=C:\\TEMP",
        "TMP=C:\\TEMP",
        "windir=C:\\WINDOWS",
        "SystemRoot=C:\\WINDOWS",
        "COMSPEC=C:\\WINDOWS\\SYSTEM32\\CMD.EXE",
        "OS=Windows_NT",
        "PROCESSOR_ARCHITECTURE=x86",
    ]
    if wide:
        data = b"".join((e + "\x00").encode("utf-16-le") for e in entries) + b"\x00\x00"
    else:
        data = b"".join((e + "\x00").encode("latin1") for e in entries) + b"\x00"
    p = m.alloc(len(data) + 16)
    m.write(p, data)
    return p


@api("kernel32", "GetEnvironmentStringsW", 0)
def GetEnvironmentStringsW(m, a):
    if not m.env_w:
        m.env_w = _env_block(m, True)
    return m.env_w


@api("kernel32", "GetEnvironmentStrings", 0)
def GetEnvironmentStrings(m, a):
    if not m.env_a:
        m.env_a = _env_block(m, False)
    return m.env_a


@api("kernel32", "FreeEnvironmentStringsW", 1)
def FreeEnvironmentStringsW(m, a):
    return 1


@api("kernel32", "FreeEnvironmentStringsA", 1)
def FreeEnvironmentStringsA(m, a):
    return 1


@api("kernel32", "GetEnvironmentVariableA", 3)
def GetEnvironmentVariableA(m, a):
    name, buf, size = a
    key = m.read_cstr(name).upper()
    val = {
        "PATH": "C:\\EMPEROR;C:\\WINDOWS;C:\\WINDOWS\\SYSTEM32",
        "TEMP": "C:\\TEMP",
        "TMP": "C:\\TEMP",
        "WINDIR": "C:\\WINDOWS",
        "SYSTEMROOT": "C:\\WINDOWS",
        "OS": "Windows_NT",
    }.get(key)
    if val is None:
        return 0
    if size:
        m.write(buf, val.encode("latin1") + b"\x00")
    return len(val) + 1


@api("kernel32", "SetEnvironmentVariableA", 2)
def SetEnvironmentVariableA(m, a):
    return 1


# ---------------------------------------------------------------- codepages
def _encode_cp(cp):
    return {936: "gbk", 950: "big5", 65001: "utf-8", 1252: "cp1252",
            437: "cp437", 1251: "cp1251", 932: "shift_jis"}.get(cp, "cp1252")


@api("kernel32", "GetACP", 0)
def GetACP(m, a):
    return 936


@api("kernel32", "GetOEMCP", 0)
def GetOEMCP(m, a):
    return 936


@api("kernel32", "IsValidCodePage", 1)
def IsValidCodePage(m, a):
    return 1 if a[0] in (936, 950, 932, 1252, 437, 1251, 65001, 0, 1) else 0


@api("kernel32", "GetCPInfo", 2)
def GetCPInfo(m, a):
    cp, p = a
    m.write_u32(p, 2)
    m.write(p + 4, b"\x3f\x00")
    lead = b"\x81\xfe"
    m.write(p + 6, lead + b"\x00" * 10)
    return 1


@api("kernel32", "MultiByteToWideChar", 6)
def MultiByteToWideChar(m, a):
    cp, flags, src, srclen, dst, dstlen = a
    srclen = _s32(srclen)
    dstlen = _s32(dstlen)
    if not src:
        return 0
    if srclen < 0:
        raw = m.read_cstr(src).encode("latin1")
        term = True
    else:
        raw = bytes(m.read(src, srclen))
        term = False
    try:
        text = raw.decode(_encode_cp(cp), "replace")
    except Exception:
        text = raw.decode("latin1", "replace")
    out = text + ("\x00" if term else "")
    if dstlen == 0:
        return len(out)
    n = min(len(out), dstlen)
    data = out[:n - 1].encode("utf-16-le") if n else b""
    if n:
        data += b"\x00\x00"
    m.write(dst, data)
    return n


@api("kernel32", "WideCharToMultiByte", 8)
def WideCharToMultiByte(m, a):
    cp, flags, src, srclen, dst, dstlen, dchar, dused = a
    srclen = _s32(srclen)
    dstlen = _s32(dstlen)
    if not src:
        return 0
    if srclen < 0:
        text = m.read_wstr(src)
        term = True
    else:
        raw = bytes(m.read(src, srclen * 2))
        text = raw.decode("utf-16-le", "replace")
        term = False
    try:
        data = text.encode(_encode_cp(cp), "replace")
    except Exception:
        data = text.encode("latin1", "replace")
    if term:
        data += b"\x00"
    if dused:
        m.write_u32(dused, 0)
    if dstlen == 0:
        return len(data)
    n = min(len(data), dstlen)
    m.write(dst, data[:n])
    return n


@api("kernel32", "GetLocaleInfoA", 4)
def GetLocaleInfoA(m, a):
    lcid, lctype, buf, cch = a
    val = ""
    if lctype == 0x00000005:  # LOCALE_SDECIMAL
        val = "."
    elif lctype == 0x00000006:
        val = ","
    elif lctype == 0x0000000F:
        val = "1"
    if cch:
        m.write(buf, val.encode("latin1") + b"\x00")
    return len(val) + 1


@api("kernel32", "GetLocaleInfoW", 4)
def GetLocaleInfoW(m, a):
    lcid, lctype, buf, cch = a
    val = ""
    if lctype == 0x00000005:
        val = "."
    if cch:
        m.write_wstr(buf, val)
    return len(val) + 1


@api("kernel32", "GetUserDefaultLCID", 0)
def GetUserDefaultLCID(m, a):
    return 0x0804


@api("kernel32", "IsValidLocale", 2)
def IsValidLocale(m, a):
    return 1


@api("kernel32", "EnumSystemLocalesA", 2)
def EnumSystemLocalesA(m, a):
    cb = a[0]
    s = m.alloc(16)
    m.write_cstr(s, "0804")
    return m.defer(cb, [s], 1)


@api("kernel32", "CompareStringA", 6)
def CompareStringA(m, a):
    lcid, flags, s1, n1, s2, n2 = a
    n1, n2 = _s32(n1), _s32(n2)
    a1 = m.read_cstr(s1) if n1 < 0 else m.read(s1, n1).decode("latin1", "replace")
    a2 = m.read_cstr(s2) if n2 < 0 else m.read(s2, n2).decode("latin1", "replace")
    if flags & 0x1:
        a1, a2 = a1.lower(), a2.lower()
    if a1 == a2:
        return 2
    return 1 if a1 < a2 else 3


@api("kernel32", "CompareStringW", 6)
def CompareStringW(m, a):
    lcid, flags, s1, n1, s2, n2 = a
    n1, n2 = _s32(n1), _s32(n2)
    a1 = m.read_wstr(s1) if n1 < 0 else m.read(s1, n1 * 2).decode("utf-16-le", "replace")
    a2 = m.read_wstr(s2) if n2 < 0 else m.read(s2, n2 * 2).decode("utf-16-le", "replace")
    if flags & 0x1:
        a1, a2 = a1.lower(), a2.lower()
    if a1 == a2:
        return 2
    return 1 if a1 < a2 else 3


@api("kernel32", "LCMapStringA", 6)
def LCMapStringA(m, a):
    lcid, flags, src, n, dst, dstn = a
    n, dstn = _s32(n), _s32(dstn)
    if n < 0:
        n = len(m.read_cstr(src))
    text = m.read(src, n).decode("latin1", "replace")
    if flags & 0x00000400:  # LCMAP_UPPERCASE
        text = text.upper()
    elif flags & 0x00000200:
        text = text.lower()
    data = text.encode("latin1", "replace")
    if dstn:
        m.write(dst, data[:dstn])
    return len(data)


@api("kernel32", "LCMapStringW", 6)
def LCMapStringW(m, a):
    lcid, flags, src, n, dst, dstn = a
    n, dstn = _s32(n), _s32(dstn)
    if n < 0:
        n = len(m.read_wstr(src))
    text = m.read(src, n * 2).decode("utf-16-le", "replace")
    if flags & 0x00000400:
        text = text.upper()
    elif flags & 0x00000200:
        text = text.lower()
    data = text.encode("utf-16-le")
    if dstn:
        m.write(dst, data[:dstn * 2])
    return len(data) // 2


@api("kernel32", "GetStringTypeA", 5)
def GetStringTypeA(m, a):
    lcid, dwtype, src, n, out = a
    n = _s32(n)
    if out and n > 0:
        m.write(out, b"\x00" * (2 * n))
    return 1


@api("kernel32", "GetStringTypeW", 4)
def GetStringTypeW(m, a):
    dwtype, src, n, out = a
    n = _s32(n)
    if out and n > 0:
        m.write(out, b"\x00" * (2 * n))
    return 1


# ---------------------------------------------------------------- time
@api("kernel32", "GetTickCount", 0)
def GetTickCount(m, a):
    return m.now_ms() & 0xFFFFFFFF


@api("kernel32", "QueryPerformanceFrequency", 1)
def QueryPerformanceFrequency(m, a):
    m.write_u32(a[0], m.perf_freq)
    return 1


@api("kernel32", "QueryPerformanceCounter", 1)
def QueryPerformanceCounter(m, a):
    # Microseconds on the same emulated clock as GetTickCount: fixed mode is
    # reproducible, wall mode tracks elapsed host time.
    m.write_u32(a[0], (m.now_ms() * 1000) & 0xFFFFFFFF)
    return 1


@api("kernel32", "GetSystemTime", 1)
def GetSystemTime(m, a):
    t = time.gmtime(m.epoch + m.now_ms() / 1000.0 if m.fixed_clock else time.time())
    st = (t.tm_year, t.tm_mon, t.tm_wday, t.tm_mday, t.tm_hour, t.tm_min,
          t.tm_sec, 0)
    hostfs.write_systemtime(m, a[0], st)
    return 0


@api("kernel32", "GetLocalTime", 1)
def GetLocalTime(m, a):
    t = time.gmtime(m.epoch + m.now_ms() / 1000.0 if m.fixed_clock else time.time())
    st = (t.tm_year, t.tm_mon, t.tm_wday, t.tm_mday, t.tm_hour, t.tm_min,
          t.tm_sec, 0)
    hostfs.write_systemtime(m, a[0], st)
    return 0


@api("kernel32", "GetTimeZoneInformation", 1)
def GetTimeZoneInformation(m, a):
    p = a[0]
    m.write(p, b"\x00" * 172)
    m.write_u32(p + 0, 0)
    m.write_wstr(p + 4, "Standard Time")
    return 1


@api("kernel32", "GetSystemTimeAsFileTime", 1)
def GetSystemTimeAsFileTime(m, a):
    ft = hostfs.filetime_now(m.epoch if m.fixed_clock else None,
                             m.now_ms() if m.fixed_clock else 0)
    m.write(a[0], struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    return 0


@api("kernel32", "FileTimeToSystemTime", 2)
def FileTimeToSystemTime(m, a):
    ftp, stp = a
    lo, hi = struct.unpack("<II", m.read(ftp, 8))
    st = hostfs.filetime_to_systemtime(lo | (hi << 32))
    hostfs.write_systemtime(m, stp, st)
    return 1


@api("kernel32", "SystemTimeToFileTime", 2)
def SystemTimeToFileTime(m, a):
    stp, ftp = a
    st = struct.unpack("<8H", m.read(stp, 16))
    ft = hostfs.systemtime_to_filetime(st)
    m.write(ftp, struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    return 1


@api("kernel32", "FileTimeToLocalFileTime", 2)
def FileTimeToLocalFileTime(m, a):
    src, dst = a
    m.write(dst, m.read(src, 8))
    return 1


@api("kernel32", "LocalFileTimeToFileTime", 2)
def LocalFileTimeToFileTime(m, a):
    src, dst = a
    m.write(dst, m.read(src, 8))
    return 1


@api("kernel32", "CompareFileTime", 2)
def CompareFileTime(m, a):
    p1, p2 = a
    v1 = struct.unpack("<II", m.read(p1, 8))
    v2 = struct.unpack("<II", m.read(p2, 8))
    t1 = v1[0] | (v1[1] << 32)
    t2 = v2[0] | (v2[1] << 32)
    return 0xFFFFFFFF if t1 < t2 else (1 if t1 > t2 else 0)


@api("kernel32", "Sleep", 1)
def Sleep(m, a):
    ms = a[0]
    import machine as _machine
    th = getattr(m, "cur_thread", None)
    if ms == 0 or th is None:
        return 0
    if th.blocked and th.block_handle == _machine.Machine.SLEEP_HANDLE:
        if th.block_deadline is not None and m.now_ms() < th.block_deadline:
            raise _machine.BlockThread()
        th.blocked = False
        th.block_handle = 0
        th.block_deadline = None
        return 0
    m.block_current(_machine.Machine.SLEEP_HANDLE, ms)


# ---------------------------------------------------------------- heap
@api("kernel32", "HeapCreate", 3)
def HeapCreate(m, a):
    h = 0x00A00000 + 0x1000 * len([k for k in m.handles if k >= 0x00A00000])
    m.handles[h] = {"kind": "heap"}
    return h


@api("kernel32", "HeapDestroy", 1)
def HeapDestroy(m, a):
    return 1


@api("kernel32", "HeapAlloc", 3)
def HeapAlloc(m, a):
    h, flags, size = a
    p = m.alloc(size if size else 1)
    if flags & 0x8:
        m.write(p, b"\x00" * size)
    return p


@api("kernel32", "HeapFree", 3)
def HeapFree(m, a):
    return 1


@api("kernel32", "HeapReAlloc", 4)
def HeapReAlloc(m, a):
    h, flags, old, size = a
    p = m.alloc(size if size else 1)
    m.write(p, bytes(m.read(old, min(size, m.allocations.get("h%d" % old, size)))))
    if flags & 0x8:
        m.write(p, b"\x00" * size)
    return p


@api("kernel32", "HeapSize", 3)
def HeapSize(m, a):
    h, flags, p = a
    return m.allocations.get("h%d" % p, 0x1000)


@api("kernel32", "VirtualAlloc", 4)
def VirtualAlloc(m, a):
    addr, size, typ, prot = a
    if size > 0x400000:
        m.log("  VirtualAlloc(0x%x, 0x%x, 0x%x, 0x%x) BIG" % (addr, size, typ, prot))
    if addr and not (m._is_mapped(addr)):
        m.ensure(addr, size)
        return addr
    return m.alloc_pages(size if size else 0x1000)


@api("kernel32", "VirtualFree", 3)
def VirtualFree(m, a):
    return 1


@api("kernel32", "VirtualQueryEx", 5)
def VirtualQueryEx(m, a):
    proc, addr, buf, size = a[0], a[1], a[2], a[3]
    base = addr & ~0xFFFF
    m.write(buf, struct.pack("<IIII", base, base, 0x1000, 0x10000,
                            0x1000, 4, 0x20000))
    return 28


@api("kernel32", "LocalAlloc", 2)
def LocalAlloc(m, a):
    flags, size = a
    p = m.alloc(size if size else 1)
    if flags & 0x40:
        m.write(p, b"\x00" * size)
    return p


@api("kernel32", "LocalFree", 1)
def LocalFree(m, a):
    return 0


@api("kernel32", "LocalReAlloc", 3)
def LocalReAlloc(m, a):
    h, size, flags = a
    p = m.alloc(size if size else 1)
    m.write(p, bytes(m.read(h, min(size, m.allocations.get("h%d" % h, size)))))
    return p


@api("kernel32", "GlobalAlloc", 2)
def GlobalAlloc(m, a):
    flags, size = a
    p = m.alloc(size if size else 1)
    if flags & 0x40:
        m.write(p, b"\x00" * size)
    return p


@api("kernel32", "GlobalFree", 1)
def GlobalFree(m, a):
    return 0


@api("kernel32", "GlobalReAlloc", 3)
def GlobalReAlloc(m, a):
    h, size, flags = a
    p = m.alloc(size if size else 1)
    m.write(p, bytes(m.read(h, min(size, m.allocations.get("h%d" % h, size)))))
    return p


@api("kernel32", "GlobalHandle", 1)
def GlobalHandle(m, a):
    return a[0]


@api("kernel32", "GlobalLock", 1)
def GlobalLock(m, a):
    return a[0]


@api("kernel32", "GlobalUnlock", 1)
def GlobalUnlock(m, a):
    return 0


@api("kernel32", "GlobalFlags", 1)
def GlobalFlags(m, a):
    return 0


@api("kernel32", "TlsAlloc", 0)
def TlsAlloc(m, a):
    i = m.next_tls
    m.next_tls += 1
    return i


@api("kernel32", "TlsSetValue", 2)
def TlsSetValue(m, a):
    idx, val = a
    m.tls[idx] = val
    return 1


@api("kernel32", "TlsGetValue", 1)
def TlsGetValue(m, a):
    return m.tls.get(a[0], 0)


# ---------------------------------------------------------------- sync
@api("kernel32", "InitializeCriticalSection", 1)
def InitializeCriticalSection(m, a):
    m.write(a[0], b"\x00" * 24)
    return 0


@api("kernel32", "EnterCriticalSection", 1)
def EnterCriticalSection(m, a):
    return 0


@api("kernel32", "LeaveCriticalSection", 1)
def LeaveCriticalSection(m, a):
    return 0


@api("kernel32", "DeleteCriticalSection", 1)
def DeleteCriticalSection(m, a):
    return 0


@api("kernel32", "CreateMutexA", 3)
def CreateMutexA(m, a):
    sec, initial, name = a
    h = _new_handle(m, {"kind": "mutex", "owned": bool(initial)})
    return h


@api("kernel32", "ReleaseMutex", 1)
def ReleaseMutex(m, a):
    return 1


@api("kernel32", "CreateEventA", 4)
def CreateEventA(m, a):
    sec, manual, initial, name = a
    h = _new_handle(m, {"kind": "event", "signaled": bool(initial),
                        "manual": bool(manual)})
    return h


@api("kernel32", "SetEvent", 1)
def SetEvent(m, a):
    o = m.handles.get(a[0])
    if o:
        o["signaled"] = True
    m.wake_handle(a[0])
    return 1


@api("kernel32", "WaitForSingleObject", 2)
def WaitForSingleObject(m, a):
    return _wait_one(m, a[0], a[1])


@api("kernel32", "WaitForSingleObjectEx", 3)
def WaitForSingleObjectEx(m, a):
    return _wait_one(m, a[0], a[1])


WAIT_TIMEOUT = 0x102
WAIT_FAILED = 0xFFFFFFFF


def _object_signaled(o):
    if not o:
        return True
    kind = o.get("kind")
    if kind == "event":
        return bool(o.get("signaled"))
    if kind == "mutex":
        return not o.get("owned")
    if kind == "thread":
        return bool(o.get("done"))
    return True


def _wait_one(m, h, ms):
    """Cooperative wait.  Not-signalled blocks the thread; the API call is
    re-executed when signalled or when the timeout expires."""
    import machine as _machine
    o = m.handles.get(h)
    if _object_signaled(o):
        if o and o.get("kind") == "event" and not o.get("manual"):
            o["signaled"] = False
        return 0
    th = getattr(m, "cur_thread", None)
    if th is not None and th.blocked and th.block_handle == h:
        if th.block_deadline is None or m.now_ms() < th.block_deadline:
            raise _machine.BlockThread()
        th.blocked = False
        th.block_handle = 0
        th.block_deadline = None
        return WAIT_TIMEOUT
    if ms == 0:
        return WAIT_TIMEOUT
    m.block_current(h, ms)


@api("kernel32", "WaitForMultipleObjects", 4)
def WaitForMultipleObjects(m, a):
    return 0


@api("kernel32", "InterlockedIncrement", 1)
def InterlockedIncrement(m, a):
    v = (m.read_u32(a[0]) + 1) & 0xFFFFFFFF
    m.write_u32(a[0], v)
    return v


@api("kernel32", "InterlockedDecrement", 1)
def InterlockedDecrement(m, a):
    v = (m.read_u32(a[0]) - 1) & 0xFFFFFFFF
    m.write_u32(a[0], v)
    return v


@api("kernel32", "InterlockedExchange", 2)
def InterlockedExchange(m, a):
    old = m.read_u32(a[0])
    m.write_u32(a[0], a[1])
    return old


@api("kernel32", "GetCurrentProcess", 0)
def GetCurrentProcess(m, a):
    return 0xFFFFFFFF


@api("kernel32", "GetCurrentThread", 0)
def GetCurrentThread(m, a):
    return 0xFFFFFFFE


@api("kernel32", "GetCurrentProcessId", 0)
def GetCurrentProcessId(m, a):
    return 0x1000


@api("kernel32", "GetCurrentThreadId", 0)
def GetCurrentThreadId(m, a):
    th = getattr(m, "cur_thread", None)
    return th.tid if th else 0x1004


@api("kernel32", "CreateThread", 6)
def CreateThread(m, a):
    sec, stacksize, start, param, flags, tidptr = a
    th = m.spawn_thread(start, param, "worker%d" % len(m.threads))
    h = _new_handle(m, {"kind": "thread", "start": start, "param": param,
                        "done": False, "id": th.tid, "ctx": th})
    th.handle = h
    tid = th.tid
    if tidptr:
        m.write_u32(tidptr, tid)
    m.log("  CreateThread(fn=0x%08x, param=0x%x) -> 0x%x tid=0x%x "
          "(cooperative scheduler)" % (start, param, h, tid))
    return h


@api("kernel32", "ResumeThread", 1)
def ResumeThread(m, a):
    return 1


@api("kernel32", "SetThreadPriority", 2)
def SetThreadPriority(m, a):
    return 1


@api("kernel32", "ExitThread", 1)
def ExitThread(m, a):
    raise __import__("machine").ThreadExit()


@api("kernel32", "ExitProcess", 1)
def ExitProcess(m, a):
    raise __import__("machine").ProcessExit(a[0])


@api("kernel32", "TerminateProcess", 2)
def TerminateProcess(m, a):
    raise __import__("machine").ProcessExit(a[1])


@api("kernel32", "GetLastError", 0)
def GetLastError(m, a):
    return m.last_error


@api("kernel32", "SetLastError", 1)
def SetLastError(m, a):
    m.last_error = a[0]
    return 0


@api("kernel32", "RaiseException", 4)
def RaiseException(m, a):
    code, flags, nargs, args = a
    m.log("  RaiseException(0x%x flags=0x%x nargs=%d) -> stop" % (code, flags, nargs))
    raise __import__("machine").StopRun("RaiseException 0x%x" % code)


@api("kernel32", "RtlUnwind", 4)
def RtlUnwind(m, a):
    return 0


@api("kernel32", "UnhandledExceptionFilter", 1)
def UnhandledExceptionFilter(m, a):
    return 1


@api("kernel32", "SetUnhandledExceptionFilter", 1)
def SetUnhandledExceptionFilter(m, a):
    return 0


@api("kernel32", "GetThreadContext", 2)
def GetThreadContext(m, a):
    return 0


@api("kernel32", "CreateProcessA", 10)
def CreateProcessA(m, a):
    m.last_error = 2
    return 0


@api("kernel32", "DuplicateHandle", 7)
def DuplicateHandle(m, a):
    hp, h, hp2, outp, access, inherit, options = a
    obj = m.handles.get(h)
    if obj is None:
        return 0
    nh = _new_handle(m, dict(obj))
    m.write_u32(outp, nh)
    return 1


# ---------------------------------------------------------------- atoms
@api("kernel32", "GlobalAddAtomA", 1)
def GlobalAddAtomA(m, a):
    name = m.read_cstr(a[0])
    for k, v in m.atoms.items():
        if k.lower() == name.lower():
            return v
    v = m.next_atom
    m.next_atom += 1
    m.atoms[name] = v
    return v


@api("kernel32", "GlobalFindAtomA", 1)
def GlobalFindAtomA(m, a):
    name = m.read_cstr(a[0])
    for k, v in m.atoms.items():
        if k.lower() == name.lower():
            return v
    return 0


@api("kernel32", "GlobalGetAtomNameA", 3)
def GlobalGetAtomNameA(m, a):
    atom, buf, n = a
    for k, v in m.atoms.items():
        if v == atom:
            m.write(buf, k.encode("latin1") + b"\x00")
            return len(k)
    return 0


@api("kernel32", "GlobalDeleteAtom", 1)
def GlobalDeleteAtom(m, a):
    return 0


# ---------------------------------------------------------------- misc
@api("kernel32", "OutputDebugStringA", 1)
def OutputDebugStringA(m, a):
    m.log("  OutputDebugString: %s" % m.read_cstr(a[0]))
    return 0


@api("kernel32", "GetWindowsDirectoryA", 2)
def GetWindowsDirectoryA(m, a):
    buf, n = a
    s = "C:\\WINDOWS"
    if n:
        m.write(buf, s.encode() + b"\x00")
    return len(s)


@api("kernel32", "GetCurrentDirectoryA", 2)
def GetCurrentDirectoryA(m, a):
    n, buf = a
    s = m.cwd
    if n:
        m.write(buf, s.encode() + b"\x00")
    return len(s)


@api("kernel32", "SetCurrentDirectoryA", 1)
def SetCurrentDirectoryA(m, a):
    m.cwd = m.read_cstr(a[0])
    return 1


@api("kernel32", "GetFullPathNameA", 4)
def GetFullPathNameA(m, a):
    name, n, buf, filepart = a
    raw = m.read_cstr(name).replace("/", "\\")
    if len(raw) > 2 and raw[1] == ":":
        full = raw
    elif raw.startswith("\\"):
        full = m.cwd + raw
    else:
        full = m.cwd + "\\" + raw
    if n:
        m.write(buf, full.encode("latin1") + b"\x00")
    if filepart:
        idx = full.rfind("\\")
        m.write_u32(filepart, buf + idx + 1 if n else 0)
    return len(full)


@api("kernel32", "GetShortPathNameA", 3)
def GetShortPathNameA(m, a):
    src, dst, n = a
    s = m.read_cstr(src)
    if n:
        m.write(dst, s.encode("latin1") + b"\x00")
    return len(s)


@api("kernel32", "GetDriveTypeA", 1)
def GetDriveTypeA(m, a):
    return 3


@api("kernel32", "GetVolumeInformationA", 8)
def GetVolumeInformationA(m, a):
    root, vol, voln, serial, maxc, flags, fs, fsn = a
    if vol and voln:
        m.write(vol, b"EMPEROR\x00")
    if serial:
        m.write_u32(serial, 0x12345678)
    if maxc:
        m.write_u32(maxc, 255)
    if flags:
        m.write_u32(flags, 0)
    if fs and fsn:
        m.write(fs, b"NTFS\x00")
    return 1


@api("kernel32", "GetDiskFreeSpaceA", 5)
def GetDiskFreeSpaceA(m, a):
    root, spc, bps, freec, totalc = a
    for p, v in ((spc, 63), (bps, 512), (freec, 100000), (totalc, 200000)):
        if p:
            m.write_u32(p, v)
    return 1


@api("kernel32", "GetProcessVersion", 1)
def GetProcessVersion(m, a):
    return 0x00040000


@api("kernel32", "MulDiv", 3)
def MulDiv(m, a):
    x, y, z = a
    if z == 0:
        return 0xFFFFFFFF
    return int(x * y / z)


@api("kernel32", "IsBadReadPtr", 2)
def IsBadReadPtr(m, a):
    return 0


@api("kernel32", "IsBadWritePtr", 2)
def IsBadWritePtr(m, a):
    return 0


@api("kernel32", "IsBadCodePtr", 1)
def IsBadCodePtr(m, a):
    return 0


@api("kernel32", "lstrlenA", 1)
def lstrlenA(m, a):
    return len(m.read_cstr(a[0]))


@api("kernel32", "lstrcpyA", 2)
def lstrcpyA(m, a):
    dst, src = a
    m.write_cstr(dst, m.read_cstr(src))
    return dst


@api("kernel32", "lstrcpynA", 3)
def lstrcpynA(m, a):
    dst, src, n = a
    s = m.read_cstr(src)
    m.write_cstr(dst, s[:max(n - 1, 0)])
    return dst


@api("kernel32", "lstrcatA", 2)
def lstrcatA(m, a):
    dst, src = a
    m.write_cstr(dst + len(m.read_cstr(dst)), m.read_cstr(src))
    return dst


@api("kernel32", "lstrcmpA", 2)
def lstrcmpA(m, a):
    a1, a2 = m.read_cstr(a[0]), m.read_cstr(a[1])
    return -1 if a1 < a2 else (1 if a1 > a2 else 0)


@api("kernel32", "lstrcmpiA", 2)
def lstrcmpiA(m, a):
    a1, a2 = m.read_cstr(a[0]).lower(), m.read_cstr(a[1]).lower()
    return -1 if a1 < a2 else (1 if a1 > a2 else 0)


# ---------------------------------------------------------------- files
@api("kernel32", "CreateFileA", 7)
def CreateFileA(m, a):
    name, access, share, sec, disp, flags, templ = a
    win = m.read_cstr(name)
    write = hostfs.is_write_access(access) or disp in (1, 2, 4, 5)
    if write:
        path = hostfs.resolve_write(m, win)
        if not os.path.exists(path):
            src = hostfs.resolve_read(m, win)
            if src and os.path.isfile(src):
                try:
                    import shutil
                    shutil.copyfile(src, path)
                except OSError:
                    pass
        mode = "w+b"
        if disp == 3 and os.path.exists(path):
            mode = "r+b"
        if disp != 2 and disp != 1 and os.path.exists(path):
            mode = "r+b"
        try:
            f = open(path, mode)
        except OSError as e:
            m.log("  CreateFileA(%s) write open failed: %s" % (win, e))
            return 0xFFFFFFFF
    else:
        path = hostfs.resolve_read(m, win)
        if path is None or not os.path.isfile(path):
            m.log("  CreateFileA(%s) -> not found" % win)
            m.last_error = 2
            return 0xFFFFFFFF
        try:
            f = open(path, "rb")
        except OSError:
            return 0xFFFFFFFF
    if write and m.fixed_clock and path not in m.virtual_file_times:
        # HYPOTHESIS(virtual-filetime): redirected files share one timestamp
        # for creation, access and modification, as the existing stubs do.
        # Their timestamp must come from the guest clock, not the host's mtime.
        m.virtual_file_times[path] = hostfs.filetime_now(m.epoch, m.now_ms())
    h = _new_handle(m, {"kind": "file", "fp": f, "path": path, "name": win,
                        "writable": write})
    size = os.path.getsize(path)
    m.log("  CreateFileA(%s) access=0x%x disp=%d -> h=0x%x size=%d%s" % (
        win, access, disp, h, size, " [WRITE-REDIRECT]" if write else ""))
    return h


@api("kernel32", "ReadFile", 5)
def ReadFile(m, a):
    h, buf, n, readp, ov = a
    if h in (3, 5):
        if readp:
            m.write_u32(readp, 0)
        return 1
    o = m.handles.get(h)
    if not o or o.get("kind") != "file":
        if readp:
            m.write_u32(readp, 0)
        return 0
    data = o["fp"].read(n)
    m.write(buf, data)
    if readp:
        m.write_u32(readp, len(data))
    return 1


@api("kernel32", "WriteFile", 5)
def WriteFile(m, a):
    h, buf, n, writp, ov = a
    data = bytes(m.read(buf, n))
    if h == 4:
        try:
            sys.stdout.write(data.decode("latin1", "replace"))
            sys.stdout.flush()
        except Exception:
            pass
        if writp:
            m.write_u32(writp, n)
        return 1
    o = m.handles.get(h)
    if not o or o.get("kind") != "file":
        if writp:
            m.write_u32(writp, 0)
        return 0
    try:
        o["fp"].write(data)
        o["fp"].flush()
    except OSError:
        return 0
    if m.fixed_clock and o.get("writable"):
        m.virtual_file_times[o["path"]] = hostfs.filetime_now(m.epoch, m.now_ms())
    if writp:
        m.write_u32(writp, n)
    return 1


@api("kernel32", "SetFilePointer", 4)
def SetFilePointer(m, a):
    h, low, highp, method = a
    o = m.handles.get(h)
    if not o or o.get("kind") != "file":
        return 0xFFFFFFFF
    high = m.read_u32(highp) if highp else 0
    off = (low | (high << 32))
    if off & 0x80000000:
        off -= 1 << 32
    try:
        if method == 0:
            o["fp"].seek(off, os.SEEK_SET)
        elif method == 1:
            o["fp"].seek(off, os.SEEK_CUR)
        else:
            o["fp"].seek(off, os.SEEK_END)
        pos = o["fp"].tell()
    except OSError:
        return 0xFFFFFFFF
    if highp:
        m.write_u32(highp, pos >> 32)
    return pos & 0xFFFFFFFF


@api("kernel32", "GetFileSize", 2)
def GetFileSize(m, a):
    h, highp = a
    o = m.handles.get(h)
    if not o or o.get("kind") != "file":
        return 0xFFFFFFFF
    size = os.fstat(o["fp"].fileno()).st_size
    if highp:
        m.write_u32(highp, size >> 32)
    return size & 0xFFFFFFFF


@api("kernel32", "CloseHandle", 1)
def CloseHandle(m, a):
    h = a[0]
    o = m.handles.pop(h, None)
    if o and o.get("kind") == "file":
        try:
            o["fp"].close()
        except Exception:
            pass
    return 1


@api("kernel32", "SetEndOfFile", 1)
def SetEndOfFile(m, a):
    o = m.handles.get(a[0])
    if o and o.get("kind") == "file":
        try:
            o["fp"].truncate()
        except OSError:
            return 0
    return 1


@api("kernel32", "FlushFileBuffers", 1)
def FlushFileBuffers(m, a):
    return 1


@api("kernel32", "LockFile", 5)
def LockFile(m, a):
    return 1


@api("kernel32", "UnlockFile", 5)
def UnlockFile(m, a):
    return 1


@api("kernel32", "DeleteFileA", 1)
def DeleteFileA(m, a):
    return 1


@api("kernel32", "GetFileAttributesA", 1)
def GetFileAttributesA(m, a):
    path = hostfs.resolve_read(m, m.read_cstr(a[0]))
    if path is None:
        m.last_error = 2
        return 0xFFFFFFFF
    return 0x10 if os.path.isdir(path) else 0x80


@api("kernel32", "SetFileAttributesA", 2)
def SetFileAttributesA(m, a):
    return 1


@api("kernel32", "CreateDirectoryA", 2)
def CreateDirectoryA(m, a):
    path = hostfs.resolve_write(m, m.read_cstr(a[0]))
    os.makedirs(path, exist_ok=True)
    return 1


@api("kernel32", "RemoveDirectoryA", 1)
def RemoveDirectoryA(m, a):
    return 1


@api("kernel32", "CopyFileA", 3)
def CopyFileA(m, a):
    src = hostfs.resolve_read(m, m.read_cstr(a[0]))
    if src is None:
        m.last_error = 2
        return 0
    dst = hostfs.resolve_write(m, m.read_cstr(a[1]))
    try:
        with open(src, "rb") as f:
            data = f.read()
        with open(dst, "wb") as f:
            f.write(data)
    except OSError:
        return 0
    return 1


@api("kernel32", "FindFirstFileA", 2)
def FindFirstFileA(m, a):
    pat, data = a
    win = m.read_cstr(pat)
    parts = hostfs.split_win_path(win)
    if not parts:
        return 0xFFFFFFFF
    pattern = parts[-1]
    base_parts = parts[:-1]
    find_filter = getattr(m, "find_filter", None)
    allowed = None
    if find_filter is not None:
        keys = ["/".join(parts[i:]).casefold() for i in range(len(parts))]
        key = next((candidate for candidate in keys if candidate in find_filter), None)
        if key is not None:
            allowed = find_filter[key]
        elif "*" in pattern or "?" in pattern:
            # HYPOTHESIS(unlisted-find-empty): a wildcard outside the pinned
            # reference inputs has no relevant entries. Strict mode refuses
            # instead, so an unobserved enumeration can be investigated.
            if getattr(m, "strict_find_filter", False):
                m.log("FIND-FILTER: refusing unlisted wildcard %s" % win)
                raise __import__("machine").StopRun("unlisted wildcard")
            m.last_error = 2
            return 0xFFFFFFFF
    for i in range(len(base_parts) + 1):
        cand = hostfs.resolve_ci(m.data_root, base_parts[i:])
        if cand and os.path.isdir(cand):
            base = cand
            break
    else:
        m.last_error = 2
        return 0xFFFFFFFF
    try:
        names = os.listdir(base)
    except OSError:
        return 0xFFFFFFFF
    names = [n for n in names if fnmatch.fnmatch(n.lower(), pattern.lower())]
    if allowed is not None:
        names = [name for name in names if name.casefold() in allowed]
    if m.fixed_clock:
        # HYPOTHESIS(fixed-find-order): a stable case-insensitive order is a
        # reproducible substitute for the original Windows enumeration order.
        names.sort(key=lambda name: (name.casefold(), name))
    if not names:
        m.last_error = 2
        return 0xFFFFFFFF
    h = _new_handle(m, {"kind": "find", "dir": base, "names": names, "idx": 0})
    m.finds[h] = h
    _fill_find(m, data, os.path.join(base, names[0]), names[0])
    m.log("  FindFirstFileA(%s) -> 0x%x first=%s" % (win, h, names[0]))
    return h


def _file_time(m, path, st):
    if m.fixed_clock:
        if path in m.virtual_file_times:
            return m.virtual_file_times[path]
        # HYPOTHESIS(fixed-input-filetime): input timestamps are represented by
        # the fixed epoch. The original files do not encode their Windows
        # timestamps, and host mtimes are not a reproducible game input.
        return hostfs.filetime_now(m.epoch)
    return int((st.st_mtime + 11644473600) * 10000000)


def _fill_find(m, data, path, name):
    try:
        st = os.stat(path)
        size = st.st_size
        ft = _file_time(m, path, st)
    except OSError:
        size = 0
        ft = 0
    attrs = 0x10 if os.path.isdir(path) else 0x20
    m.write(data, struct.pack("<III", attrs, ft & 0xFFFFFFFF, ft >> 32))
    m.write(data + 12, struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    m.write(data + 20, struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    m.write(data + 28, struct.pack("<II", size >> 32, size & 0xFFFFFFFF))
    m.write(data + 36, b"\x00" * 8)
    m.write(data + 44, b"\x00" * 260)
    m.write(data + 44, hostfs.encode_win(name)[:259] + b"\x00")
    m.write(data + 304, b"\x00" * 14)


@api("kernel32", "FindNextFileA", 2)
def FindNextFileA(m, a):
    h, data = a
    o = m.handles.get(h)
    if not o or o.get("kind") != "find":
        return 0
    o["idx"] += 1
    if o["idx"] >= len(o["names"]):
        return 0
    name = o["names"][o["idx"]]
    _fill_find(m, data, os.path.join(o["dir"], name), name)
    return 1


@api("kernel32", "FindClose", 1)
def FindClose(m, a):
    m.handles.pop(a[0], None)
    return 1


@api("kernel32", "GetFileInformationByHandle", 2)
def GetFileInformationByHandle(m, a):
    h, buf = a
    o = m.handles.get(h)
    if not o or o.get("kind") != "file":
        return 0
    try:
        st = os.fstat(o["fp"].fileno())
        size = st.st_size
        ft = _file_time(m, o["path"], st)
    except OSError:
        size = 0
        ft = 0
    m.write_u32(buf + 0, 0x80)
    m.write(buf + 4, struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32) * 3)
    m.write_u32(buf + 28, 0x12345678)
    m.write_u32(buf + 32, size >> 32)
    m.write_u32(buf + 36, size & 0xFFFFFFFF)
    m.write_u32(buf + 40, 1)
    m.write_u32(buf + 44, 0)
    m.write_u32(buf + 48, 0)
    return 1


@api("kernel32", "GetFileTime", 4)
def GetFileTime(m, a):
    h, c, ac, wr = a
    o = m.handles.get(h)
    ft = 0
    if o and o.get("kind") == "file":
        st = os.fstat(o["fp"].fileno())
        ft = _file_time(m, o["path"], st)
    for p in (c, ac, wr):
        if p:
            m.write(p, struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    return 1


@api("kernel32", "SetFileTime", 4)
def SetFileTime(m, a):
    return 1


# ---------------------------------------------------------------- ini
def _parse_ini(m, win):
    path = hostfs.resolve_read(m, win)
    out = {}
    if not path:
        return out
    try:
        text = open(path, "rb").read().decode("latin1")
    except OSError:
        return out
    sec = ""
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("[") and s.endswith("]"):
            sec = s[1:-1].lower()
        elif "=" in s:
            k, v = s.split("=", 1)
            out[(sec, k.strip().lower())] = v.strip()
    return out


@api("kernel32", "GetPrivateProfileStringA", 6)
def GetPrivateProfileStringA(m, a):
    secp, keyp, defp, buf, n, filep = a
    sec = m.read_cstr(secp).lower()
    key = m.read_cstr(keyp).lower()
    dflt = m.read_cstr(defp)
    filep_s = m.read_cstr(filep)
    val = m.profile.get((sec, key))
    if val is None:
        val = _parse_ini(m, filep_s).get((sec, key), dflt)
    # HYPOTHESIS(no-movies): this spike has no Bink playback.  The retail
    # Emperor.ini says PlayIntroMovie=yes but the Binks folder in this
    # user's data is empty, so the real game's movie screen would fail
    # anyway.  Report "no" so the front end starts directly.
    if key == "playintromovie":
        val = "no"
    if n:
        m.write(buf, val.encode("latin1", "replace")[:n - 1] + b"\x00")
    return len(val)


@api("kernel32", "WritePrivateProfileStringA", 4)
def WritePrivateProfileStringA(m, a):
    # HYPOTHESIS(profile): writes update the in-memory profile only; they are
    # not persisted to a redirected copy of the .ini file.
    secp, keyp, valp, filep = a
    sec = m.read_cstr(secp).lower()
    key = m.read_cstr(keyp).lower()
    val = m.read_cstr(valp) if valp else None
    if val is None:
        m.profile.pop((sec, key), None)
    else:
        m.profile[(sec, key)] = val
    return 1


# ---------------------------------------------------------------- profile / names
@api("kernel32", "GetSystemTimeAsFileTime", 1)
def _dup_get_system_time_as_file_time(m, a):
    ft = hostfs.filetime_now(m.epoch if m.fixed_clock else None,
                             m.now_ms() if m.fixed_clock else 0)
    m.write(a[0], struct.pack("<II", ft & 0xFFFFFFFF, ft >> 32))
    return 0


@api("kernel32", "IsProcessorFeaturePresent", 1)
def IsProcessorFeaturePresent(m, a):
    return 0


@api("kernel32", "GetSystemInfo", 1)
def GetSystemInfo(m, a):
    p = a[0]
    m.write(p, struct.pack("<HHHHIIII", 0, 1, 586, 0, 0x1000, 0x10000,
                           0x7FFE0000, 1))
    return 0


@api("kernel32", "GlobalMemoryStatus", 1)
def GlobalMemoryStatus(m, a):
    p = a[0]
    m.write(p, struct.pack("<IIIIIIII", 64, 0x20000000, 0x10000000,
                           0x40000000, 0x80000000, 0x80000000, 0, 0))
    return 0


@api("kernel32", "InitializeCriticalSectionAndSpinCount", 2)
def InitializeCriticalSectionAndSpinCount(m, a):
    m.write(a[0], b"\x00" * 24)
    return 1
