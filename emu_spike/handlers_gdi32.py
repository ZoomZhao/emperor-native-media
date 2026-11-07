"""GDI32 handlers.  Bitmaps get real shadow surfaces so menu drawing works."""

import struct

from api import api


def _init_state(m):
    if getattr(m, "gdi_ready", False):
        return
    m.gdi_ready = True
    m.dcs = {}
    m.bitmaps = {}
    m.next_gdi = 0x00060001


def _new_obj(m, obj):
    h = m.next_gdi
    m.next_gdi += 4
    m.bitmaps[h] = obj
    return h


def _new_dc(m, bmp=None):
    h = m.next_gdi
    m.next_gdi += 4
    m.dcs[h] = {"bmp": bmp, "text_color": 0, "bk_color": 0, "bk_mode": 2}
    return h


def _make_bitmap(m, w, h, bpp):
    stride = ((w * bpp + 31) // 32) * 4
    size = stride * abs(h)
    bits = m.alloc(size + 16)
    m.write(bits, b"\x00" * size)
    return _new_obj(m, {"kind": "bmp", "w": w, "h": h, "bpp": bpp,
                        "stride": stride, "bits": bits, "size": size})


@api("gdi32", "CreateCompatibleDC", 1)
def CreateCompatibleDC(m, a):
    return _new_dc(m)


@api("gdi32", "CreateCompatibleBitmap", 3)
def CreateCompatibleBitmap(m, a):
    hdc, w, h = a
    dc = m.dcs.get(hdc, {})
    bmp = m.bitmaps.get(dc.get("bmp"))
    bpp = bmp["bpp"] if bmp else 16
    return _make_bitmap(m, w, h, bpp)


@api("gdi32", "CreateBitmap", 5)
def CreateBitmap(m, a):
    w, h, planes, bpp, bits = a
    return _make_bitmap(m, w, h, max(bpp, 1))


@api("gdi32", "CreateDIBSection", 6)
def CreateDIBSection(m, a):
    hdc, bmi, usage, bitsp, section, offset = a
    w = m.read_i32(bmi + 4)
    h = m.read_i32(bmi + 8)
    bpp = m.read_u16(bmi + 14)
    if bpp == 0:
        bpp = 16
    hb = _make_bitmap(m, w, abs(h), bpp)
    if bitsp:
        m.write_u32(bitsp, m.bitmaps[hb]["bits"])
    m.log("  CreateDIBSection(%dx%d, %dbpp) -> 0x%x bits=0x%x" % (
        w, h, bpp, hb, m.bitmaps[hb]["bits"]))
    return hb


@api("gdi32", "CreateDIBitmap", 6)
def CreateDIBitmap(m, a):
    hdc, hdr, init, bits, bmi, usage = a
    w = m.read_i32(hdr + 4)
    h = m.read_i32(hdr + 8)
    bpp = m.read_u16(hdr + 14) or 16
    return _make_bitmap(m, w, abs(h), bpp)


@api("gdi32", "SelectObject", 2)
def SelectObject(m, a):
    hdc, obj = a
    dc = m.dcs.get(hdc)
    if dc is None:
        return 0
    old = dc.get("bmp")
    if obj in m.bitmaps:
        dc["bmp"] = obj
    else:
        dc["brush"] = obj
    return old or 0x00060000


@api("gdi32", "DeleteObject", 1)
def DeleteObject(m, a):
    m.bitmaps.pop(a[0], None)
    return 1


@api("gdi32", "DeleteDC", 1)
def DeleteDC(m, a):
    m.dcs.pop(a[0], None)
    return 1


@api("gdi32", "GetObjectA", 3)
def GetObjectA(m, a):
    obj, size, p = a
    b = m.bitmaps.get(obj)
    if not b:
        return 0
    if size >= 24 and p:
        m.write(p, struct.pack("<IIiiiHH", 0, b["w"], b["h"], b["stride"],
                               1, b["bpp"], b["bits"]))
        return 24
    return 0


@api("gdi32", "CreateSolidBrush", 1)
def CreateSolidBrush(m, a):
    return _new_obj(m, {"kind": "brush", "color": a[0]})


@api("gdi32", "CreateBrushIndirect", 1)
def CreateBrushIndirect(m, a):
    return _new_obj(m, {"kind": "brush", "color": m.read_u32(a[0] + 4)})


@api("gdi32", "CreatePen", 3)
def CreatePen(m, a):
    return _new_obj(m, {"kind": "pen"})


@api("gdi32", "CreateFontA", 14)
def CreateFontA(m, a):
    return _new_obj(m, {"kind": "font", "face": m.read_cstr(a[13]) if a[13] else ""})


@api("gdi32", "GetStockObject", 1)
def GetStockObject(m, a):
    return 0x00070000 + a[0]


@api("gdi32", "SaveDC", 1)
def SaveDC(m, a):
    return 1


@api("gdi32", "RestoreDC", 2)
def RestoreDC(m, a):
    return 1


@api("gdi32", "SetMapMode", 2)
def SetMapMode(m, a):
    return 1


@api("gdi32", "SetBkMode", 2)
def SetBkMode(m, a):
    dc = m.dcs.get(a[0])
    old = dc["bk_mode"] if dc else 0
    if dc:
        dc["bk_mode"] = a[1]
    return old


@api("gdi32", "SetTextColor", 2)
def SetTextColor(m, a):
    dc = m.dcs.get(a[0])
    old = dc["text_color"] if dc else 0
    if dc:
        dc["text_color"] = a[1]
    return old


@api("gdi32", "SetBkColor", 2)
def SetBkColor(m, a):
    dc = m.dcs.get(a[0])
    old = dc["bk_color"] if dc else 0
    if dc:
        dc["bk_color"] = a[1]
    return old


@api("gdi32", "SetViewportOrgEx", 3)
def SetViewportOrgEx(m, a):
    return 1


@api("gdi32", "OffsetViewportOrgEx", 4)
def OffsetViewportOrgEx(m, a):
    return 1


@api("gdi32", "SetViewportExtEx", 3)
def SetViewportExtEx(m, a):
    return 1


@api("gdi32", "ScaleViewportExtEx", 5)
def ScaleViewportExtEx(m, a):
    return 1


@api("gdi32", "SetWindowExtEx", 3)
def SetWindowExtEx(m, a):
    return 1


@api("gdi32", "ScaleWindowExtEx", 5)
def ScaleWindowExtEx(m, a):
    return 1


@api("gdi32", "IntersectClipRect", 5)
def IntersectClipRect(m, a):
    return 1


@api("gdi32", "SelectClipRgn", 2)
def SelectClipRgn(m, a):
    return 1


@api("gdi32", "GetClipBox", 2)
def GetClipBox(m, a):
    m.write(a[1], struct.pack("<iiii", 0, 0, 1024, 768))
    return 1


@api("gdi32", "DPtoLP", 3)
def DPtoLP(m, a):
    return 1


@api("gdi32", "GetDeviceCaps", 2)
def GetDeviceCaps(m, a):
    idx = a[1]
    return {8: 1024, 10: 768, 12: 16, 14: 1, 24: 65536,
            88: 96, 90: 96, 104: 16, 106: 2, 108: 1}.get(idx, 0)


@api("gdi32", "GetTextMetricsA", 2)
def GetTextMetricsA(m, a):
    p = a[1]
    m.write(p, b"\x00" * 56)
    m.write(p, struct.pack("<iiiiii", 13, 10, 3, 0, 6, 12))
    m.write_u32(p + 24, 400)
    m.write_u16(p + 40, 0)
    m.write_u16(p + 42, 0)
    m.write_u16(p + 44, 0)
    m.write_u16(p + 46, 0)
    m.write_u8(p + 48, 0)
    m.write_u8(p + 49, 0)
    m.write_u8(p + 50, 0)
    m.write_u8(p + 51, 0)
    m.write_u8(p + 52, 0)
    return 1


@api("gdi32", "GetTextExtentPointA", 4)
def GetTextExtentPointA(m, a):
    # HYPOTHESIS(gdi): fixed 6x13 cell metrics; GDI text is never rasterised
    # into the DirectDraw framebuffer in this spike.
    hdc, s, n, size = a
    m.write(size, struct.pack("<ii", n * 6, 13))
    return 1


@api("gdi32", "GetTextExtentPoint32W", 4)
def GetTextExtentPoint32W(m, a):
    hdc, s, n, size = a
    m.write(size, struct.pack("<ii", n * 6, 13))
    return 1


@api("gdi32", "GetCharWidthW", 4)
def GetCharWidthW(m, a):
    hdc, first, last, out = a
    for i in range(max(0, last - first + 1)):
        m.write_u32(out + 4 * i, 6)
    return 1


@api("gdi32", "GetPaletteEntries", 4)
def GetPaletteEntries(m, a):
    return 0


@api("gdi32", "GetPixel", 3)
def GetPixel(m, a):
    return 0


@api("gdi32", "SetPixel", 4)
def SetPixel(m, a):
    return 0


@api("gdi32", "BitBlt", 9)
def BitBlt(m, a):
    dst, x, y, w, h, src, sx, sy, rop = a
    dd = m.dcs.get(dst)
    sd = m.dcs.get(src)
    if not dd or not sd:
        return 1
    db = m.bitmaps.get(dd.get("bmp"))
    sb = m.bitmaps.get(sd.get("bmp"))
    if not db or not sb:
        return 1
    bpp = min(db["bpp"], sb["bpp"]) // 8
    if bpp <= 0:
        return 1
    rows = min(h, sb["h"] - sy, db["h"] - y)
    cols = min(w, sb["w"] - sx, db["w"] - x)
    for row in range(max(rows, 0)):
        data = m.read(sb["bits"] + (sy + row) * sb["stride"] + sx * bpp, cols * bpp)
        m.write(db["bits"] + (y + row) * db["stride"] + x * bpp, data)
    return 1


def _noop(m, a):
    return 1


for _name, _n in (
    ("Polyline", 3), ("Rectangle", 5), ("Polygon", 3), ("Ellipse", 5),
    ("Arc", 9), ("TextOutA", 5), ("TextOutW", 5), ("ExtTextOutA", 8),
    ("RectVisible", 2), ("PtVisible", 3), ("Escape", 6),
): 
    api("gdi32", _name, _n)(_noop)


@api("gdi32", "GetDIBits", 7)
def GetDIBits(m, a):
    return 0
