"""WSOCK32, ADVAPI32, ole32, SHELL32, comdlg32, COMCTL32, WINSPOOL, WINMM, ijl10."""

import struct
import time
import os

from api import api
import hostfs
import jpg


# ---------------------------------------------------------------- winsock
@api("wsock32", "WSAStartup", 2)
def WSAStartup(m, a):
    ver, data = a
    m.write(data, b"\x00" * 400)
    m.write_u16(data, 0x0202)
    m.write_u16(data + 2, 0x0202)
    m.write_cstr(data + 4, "WinSock 2.0", 257)
    m.write_cstr(data + 261, "Running", 129)
    m.write_u16(data + 390, 100)
    m.write_u16(data + 392, 1472)
    return 0


@api("wsock32", "WSACleanup", 0)
def WSACleanup(m, a):
    return 0


@api("wsock32", "WSAGetLastError", 0)
def WSAGetLastError(m, a):
    return 10038


@api("wsock32", "socket", 3)
def socket_(m, a):
    return 0xFFFFFFFF


@api("wsock32", "gethostbyname", 1)
def gethostbyname(m, a):
    return 0


@api("wsock32", "inet_addr", 1)
def inet_addr(m, a):
    return 0xFFFFFFFF


@api("wsock32", "inet_ntoa", 1)
def inet_ntoa(m, a):
    p = m.alloc(16)
    m.write_cstr(p, "0.0.0.0")
    return p


for _name, _n in (("htonl", 1), ("ntohl", 1), ("htons", 1), ("ntohs", 1)):
    def _swap(m, a, _f=_name):
        v = a[0]
        if _f in ("htons", "ntohs"):
            return ((v & 0xFF) << 8) | ((v >> 8) & 0xFF)
        return (((v & 0xFF) << 24) | ((v & 0xFF00) << 8) |
                ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF))
    api("wsock32", _name, _n)(_swap)


def _fail(m, a):
    return 0xFFFFFFFF


for _name, _n in (("accept", 3), ("bind", 3), ("closesocket", 1),
                  ("connect", 3), ("getsockopt", 5), ("ioctlsocket", 3),
                  ("listen", 2), ("recv", 4), ("recvfrom", 6),
                  ("select", 5), ("send", 4), ("sendto", 6),
                  ("setsockopt", 5), ("shutdown", 2), ("gethostname", 2),
                  ("getsockname", 3), ("__WSAFDIsSet", 2)):
    api("wsock32", _name, _n)(_fail)


# ---------------------------------------------------------------- advapi32
@api("advapi32", "RegOpenKeyExA", 5)
def RegOpenKeyExA(m, a):
    # HYPOTHESIS(registry): no registry hive; every key looks absent and the
    # game falls back to its built-in defaults.
    m.log("  RegOpenKeyExA(%s) -> FILE_NOT_FOUND" % m.read_cstr(a[1]))
    return 2


@api("advapi32", "RegCreateKeyExA", 9)
def RegCreateKeyExA(m, a):
    m.log("  RegCreateKeyExA(%s) -> FILE_NOT_FOUND (defaults used)" %
          m.read_cstr(a[1]))
    return 2


@api("advapi32", "RegQueryValueExA", 6)
def RegQueryValueExA(m, a):
    # HYPOTHESIS(registry): see RegOpenKeyExA.
    return 2


@api("advapi32", "RegCloseKey", 1)
def RegCloseKey(m, a):
    return 0


@api("advapi32", "RegDeleteKeyA", 2)
def RegDeleteKeyA(m, a):
    return 0


# ---------------------------------------------------------------- ole32
@api("ole32", "CoInitialize", 1)
def CoInitialize(m, a):
    return 0


@api("ole32", "CoUninitialize", 0)
def CoUninitialize(m, a):
    return 0


@api("ole32", "CoCreateGuid", 1)
def CoCreateGuid(m, a):
    # HYPOTHESIS(guid): a fixed unique-looking GUID is enough for the front
    # end; uniqueness across runs/installs is not modelled.
    m.write(a[0], bytes.fromhex("00112233445566778899aabbccddeeff"))
    return 0


# ---------------------------------------------------------------- shell / dialogs
@api("shell32", "ShellExecuteA", 6)
def ShellExecuteA(m, a):
    m.log("  ShellExecuteA(%s) -> 33" % m.read_cstr(a[2]))
    return 33


@api("comdlg32", "GetFileTitleA", 3)
def GetFileTitleA(m, a):
    src, buf, n = a
    s = m.read_cstr(src).replace("/", "\\").split("\\")[-1]
    if n:
        m.write(buf, s.encode("latin1")[:n - 1] + b"\x00")
    return 0


@api("comctl32", "ORD17", 0)
def InitCommonControls(m, a):
    return 0


# ---------------------------------------------------------------- winspool
@api("winspool.drv", "OpenPrinterA", 3)
def OpenPrinterA(m, a):
    return 0


@api("winspool.drv", "ClosePrinter", 1)
def ClosePrinter(m, a):
    return 1


@api("winspool.drv", "DocumentPropertiesA", 6)
def DocumentPropertiesA(m, a):
    return 0xFFFFFFFF


# ---------------------------------------------------------------- winmm
@api("winmm", "timeGetTime", 0)
def timeGetTime(m, a):
    return int((time.time() - m.start_tick) * 1000) & 0xFFFFFFFF


# ---------------------------------------------------------------- ijl10
# IJL 1.0 exports by ordinal only.  Call sites at 0x525b10 and 0x525cd0
# zero a 0x4e40-byte JPEG_CORE_PROPERTIES at 0x10c1f60, then:
#   ORD2(init, 1 arg), ORD4(read, 2 args: props, color), ORD3(free, 1 arg).
# Layout derived from ijl10.dll's own ijlRead (0x60019ce0), which copies
# props+0x04.. into its internal state and writes back:
#   +0x04 DIBBytes  +0x08 DIBWidth  +0x0c DIBHeight  +0x10 DIBPadBytes
#   +0x14 DIBChannels +0x18 DIBColor +0x1c DIBColorOrder
#   +0x20 JPGFile   +0x24 JPGBuffer +0x28 JPGBufferSize
#   +0x2c jpeg_width +0x30 jpeg_height +0x34 jpeg_color_space
# The game reads +0x2c/+0x30/+0x34 after the first (color=0) read.
IJL_OK = 0
IJL_INVALID_JPEG = 3


@api("ijl10", "ORD2", 1)
def ijlInit(m, a):
    """ORD2 = ijlInit(JPEG_CORE_PROPERTIES*).  Returns 0."""
    return 0


@api("ijl10", "ORD3", 1)
def ijlFree(m, a):
    """ORD3 = ijlFree(JPEG_CORE_PROPERTIES*).  Returns 0."""
    m.log("  ijlFree(0x%x)" % a[0])
    return 0


@api("ijl10", "ORD4", 2)
def ijlRead(m, a):
    """ORD4 = ijlRead(props, color).  color 0 = header only, 2 = decode
    into props->DIBBytes as top-down RGB triplets (the guest converts that
    to RGB555/565 in 0x525910, so the byte order is proven by the caller)."""
    props, color = a
    if not props:
        return IJL_INVALID_JPEG

    fname = m.read_u32(props + 0x20)
    jbuf = m.read_u32(props + 0x24)
    jsize = m.read_u32(props + 0x28)
    cache = os.path.join(m.out_dir, "jpgcache")
    data = None
    src = None
    if fname:
        name = m.read_cstr(fname)
        src = hostfs.resolve_read(m, name)
        if src:
            with open(src, "rb") as f:
                data = f.read()
    if data is None and jbuf and 0 < jsize < 0x4000000:
        data = m.read(jbuf, jsize)
    if data is None:
        m.log("  ijlRead(props=0x%x color=%d) file %r -> 3 (not found)"
              % (props, color, m.read_cstr(fname) if fname else "<buffer>"))
        return IJL_INVALID_JPEG
    try:
        w, h, rgb = jpg.decode_bytes(data, cache)
    except Exception as exc:
        m.log("  ijlRead(%r) decode failed: %s" % (src, exc))
        return IJL_INVALID_JPEG

    m.write_u32(props + 0x2C, w)
    m.write_u32(props + 0x30, h)
    m.write_u32(props + 0x34, 3)          # IJL_YCBCR/RGB colour space

    dib = m.read_u32(props + 0x04)
    if dib and color != 0:
        dw = m.read_u32(props + 0x08) or w
        dh = m.read_u32(props + 0x0C) or h
        pad = m.read_u32(props + 0x10)
        stride = dw * 3 + pad
        out = bytearray(stride * dh)
        rows = min(dh, h)
        cols = min(dw, w)
        for y in range(rows):
            s = y * w * 3
            d = y * stride
            out[d:d + cols * 3] = rgb[s:s + cols * 3]
        m.write(dib, bytes(out))
    if m.verbose:
        m.log("  ijlRead(%s, color=%d) -> %dx%d%s" % (
            os.path.basename(src) if src else "<buffer>", color, w, h,
            " decoded" if (dib and color != 0) else ""))
    return IJL_OK
