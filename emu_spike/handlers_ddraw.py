"""DirectDraw 1-7 fake COM implementation with a real shadow framebuffer."""

import os
import struct

from api import api
import png

DD_OK = 0
DDERR_GENERIC = 0x80004005
DDERR_INVALIDPARAMS = 0x80070057

DDSD_CAPS = 0x1
DDSD_HEIGHT = 0x2
DDSD_WIDTH = 0x4
DDSD_PITCH = 0x8
DDSD_BACKBUFFERCOUNT = 0x20
DDSD_PIXELFORMAT = 0x1000
DDSD_LPSURFACE = 0x00080000

DDSCAPS_BACKBUFFER = 0x4
DDSCAPS_COMPLEX = 0x8
DDSCAPS_FLIP = 0x10
DDSCAPS_FRONTBUFFER = 0x20
DDSCAPS_OFFSCREENPLAIN = 0x40
DDSCAPS_PRIMARYSURFACE = 0x200
DDSCAPS_TEXTURE = 0x1000

DD_PALETTE_METHODS = [
    ("QueryInterface", 3), ("AddRef", 1), ("Release", 1), ("GetCaps", 2),
    ("GetEntries", 4), ("Initialize", 3), ("SetEntries", 4),
]

DD_METHODS = [
    ("QueryInterface", 3), ("AddRef", 1), ("Release", 1), ("Compact", 1),
    ("CreateClipper", 4), ("CreatePalette", 5), ("CreateSurface", 4),
    ("DuplicateSurface", 3), ("EnumDisplayModes", 5), ("EnumSurfaces", 5),
    ("FlipToGDISurface", 1), ("GetCaps", 3), ("GetDisplayMode", 2),
    ("GetFourCCCodes", 3), ("GetGDISurface", 2), ("GetMonitorFrequency", 2),
    ("GetScanLine", 2), ("GetVerticalBlankStatus", 2), ("Initialize", 2),
    ("RestoreDisplayMode", 1), ("SetCooperativeLevel", 3),
    ("SetDisplayMode", 4), ("WaitForVerticalBlank", 3),
    ("GetAvailableVidMem", 4), ("GetSurfaceFromDC", 3),
    ("RestoreAllSurfaces", 1), ("TestCooperativeLevel", 1),
    ("GetDeviceIdentifier", 3), ("StartModeTest", 4), ("EvaluateMode", 3),
]

SURF_METHODS = [
    ("QueryInterface", 3), ("AddRef", 1), ("Release", 1),
    ("AddAttachedSurface", 2), ("AddOverlayDirtyRect", 2), ("Blt", 6),
    ("BltBatch", 3), ("BltFast", 6), ("DeleteAttachedSurface", 3),
    ("EnumAttachedSurfaces", 3), ("EnumOverlayZOrders", 4), ("Flip", 3),
    ("GetAttachedSurface", 3), ("GetBltStatus", 2), ("GetCaps", 2),
    ("GetClipper", 2), ("GetColorKey", 3), ("GetDC", 2), ("GetFlipStatus", 2),
    ("GetOverlayPosition", 3), ("GetPalette", 2), ("GetPixelFormat", 2),
    ("GetSurfaceDesc", 2), ("Initialize", 3), ("IsLost", 1), ("Lock", 5),
    ("ReleaseDC", 2), ("Restore", 1), ("SetClipper", 2), ("SetColorKey", 3),
    ("SetOverlayPosition", 3), ("SetPalette", 2), ("Unlock", 2),
    ("UpdateOverlay", 5), ("UpdateOverlayDisplay", 2),
    ("UpdateOverlayZOrder", 3), ("GetDDInterface", 2), ("PageLock", 2),
    ("PageUnlock", 2), ("SetSurfaceDesc", 3), ("SetPrivateData", 4),
    ("GetPrivateData", 4), ("FreePrivateData", 3), ("GetUniquenessValue", 2),
    ("ChangeUniquenessValue", 2), ("SetPriority", 2), ("GetPriority", 2),
    ("SetLOD", 2), ("GetLOD", 2),
]


def _init_state(m):
    if getattr(m, "dd_ready", False):
        return
    m.dd_ready = True
    m.dd_objects = {}
    m.dd_vtables = {}
    m.display = {"w": 800, "h": 600, "bpp": 16}
    m.primary = 0
    m.frame_count = 0
    m.max_frames = 12
    m.dump_interval_ms = 0
    m.last_dump_ms = -10 ** 9
    m.frames_dir = os.path.join(m.out_dir, "frames")
    os.makedirs(m.frames_dir, exist_ok=True)


def _make_object(m, kind, methods, data, tag):
    obj = m.alloc(0x40)
    vtkey = (kind, tuple(n for n, _ in methods))
    if vtkey not in m.dd_vtables:
        vt = m.alloc(4 * len(methods))
        for i, (name, nargs) in enumerate(methods):
            st = m.add_stub("ddraw", "%s::%s" % (kind, name), nargs=nargs,
                            fn=_method_fn(m, kind, name))
            m.write_u32(vt + 4 * i, st.addr)
        m.dd_vtables[vtkey] = vt
    vt = m.dd_vtables[vtkey]
    data = dict(data)
    data["kind"] = kind
    data["this"] = obj
    data["tag"] = tag
    m.dd_objects[obj] = data
    m.write_u32(obj, vt)
    m.write_u32(obj + 4, 1)
    m.write_u32(obj + 8, 0xDD000000 | len(m.dd_objects))
    m.log("  DD: created %s 0x%08x (%s)" % (kind, obj, tag))
    return obj


def _method_fn(m, kind, name):
    def fn(mm, a):
        return _dispatch(mm, kind, name, a)
    fn.__name__ = "%s_%s" % (kind, name)
    return fn


def _obj(m, this):
    return m.dd_objects.get(this)


def _new_surface(m, w, h, bpp, caps, tag, palette=None, pitch=None):
    if bpp == 0:
        bpp = m.display["bpp"]
    if pitch is None:
        pitch = ((w * bpp + 31) // 32) * 4
    size = pitch * abs(h)
    buf = m.alloc(max(size, 4))
    m.write(buf, b"\x00" * size)
    masks = (0, 0, 0)
    if bpp == 16:
        masks = (0xF800, 0x07E0, 0x001F)
    elif bpp == 32:
        masks = (0x00FF0000, 0x0000FF00, 0x000000FF)
    return _make_object(m, "IDirectDrawSurface", SURF_METHODS, {
        "w": w, "h": h, "bpp": bpp, "pitch": pitch, "buf": buf, "size": size,
        "caps": caps, "locked": False, "palette": palette, "masks": masks,
        "attached": {}, "front": None, "owner": 0, "dumped": False,
    }, tag)


def _write_desc(m, p, s, extra_flags=0):
    size = m.read_u32(p)
    fields = struct.pack("<IIII", DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH |
                         DDSD_PITCH | DDSD_PIXELFORMAT | extra_flags,
                         s["h"], s["w"], s["pitch"])
    m.write(p + 4, fields)
    m.write(p + 36, struct.pack("<I", s["buf"]))
    m.write(p + 72, struct.pack("<IIIIIIII", 32, 1, 0, s["bpp"],
                                s["masks"][0], s["masks"][1], s["masks"][2], 0))
    m.write_u32(p + 104, s["caps"])


def _rect(m, p):
    if not p:
        return 0, 0, 0, 0
    l, t, r, b = struct.unpack("<iiii", m.read(p, 16))
    return l, t, r, b


def _copy_rect(m, dst, src, dx, dy, sx, sy, w, h):
    bytespp = max(dst["bpp"] // 8, 1)
    src_bytespp = max(src["bpp"] // 8, 1)
    if bytespp != src_bytespp:
        return
    if dx < 0:
        sx -= dx
        w += dx
        dx = 0
    if dy < 0:
        sy -= dy
        h += dy
        dy = 0
    if sx < 0:
        dx -= sx
        w += sx
        sx = 0
    if sy < 0:
        dy -= sy
        h += sy
        sy = 0
    w = max(0, min(w, dst["w"] - dx, src["w"] - sx))
    h = max(0, min(h, dst["h"] - dy, src["h"] - sy))
    if w <= 0 or h <= 0:
        return
    if w * bytespp == src["pitch"] == dst["pitch"]:
        data = m.read(src["buf"] + sy * src["pitch"], w * bytespp * h)
        m.write(dst["buf"] + dy * dst["pitch"], data)
        return
    for y in range(h):
        data = m.read(src["buf"] + (sy + y) * src["pitch"] + sx * src_bytespp,
                      w * src_bytespp)
        m.write(dst["buf"] + (dy + y) * dst["pitch"] + dx * bytespp, data)


def _maybe_dump(m, s, why):
    """Dump the primary surface after a draw, up to --frames, then stop."""
    if not (s["caps"] & DDSCAPS_PRIMARYSURFACE):
        return
    m.screen_updates += 1
    if getattr(m, "stop_after_screen", 0) and m.screen_updates >= m.stop_after_screen:
        m.stop_reason = "screen target %d" % m.stop_after_screen
        m.uc.emu_stop()
        return
    capture_mode = getattr(m, "diagnostic_capture_mode", None)
    if capture_mode is not None:
        if m.read_u8(0x10DE045) != capture_mode:
            m._diagnostic_mode_since = None
            return
        delay = getattr(m, "diagnostic_capture_after_ms", 0)
        if delay:
            now = m.now_ms()
            if getattr(m, "_diagnostic_mode_since", None) is None:
                m._diagnostic_mode_since = now
            if now - m._diagnostic_mode_since < delay:
                return
    capture_not_before = getattr(m, "diagnostic_capture_at_or_after_ms", 0)
    if capture_not_before and m.now_ms() < capture_not_before:
        return
    if m.frame_count >= m.max_frames:
        return
    _dump(m, s, why)
    if m.frame_count >= m.max_frames:
        m.stop_reason = "captured %d frames" % m.frame_count
        m.uc.emu_stop()


def _dump(m, s, why):
    if m.frame_count >= m.max_frames:
        return
    now = m.now_ms()
    if m.dump_interval_ms and now - m.last_dump_ms < m.dump_interval_ms:
        return
    m.last_dump_ms = now
    m.frame_count += 1
    w, h = s["w"], abs(s["h"])
    pitch = s["pitch"]
    raw = bytes(m.read(s["buf"], pitch * h))
    path = os.path.join(m.frames_dir, "frame_%03d.png" % m.frame_count)
    try:
        if s["bpp"] == 16:
            rgb = png.expand_16bpp(raw, w, h, pitch, *s["masks"])
        elif s["bpp"] == 32:
            rgb = png.expand_32bpp(raw, w, h, pitch, *s["masks"])
        elif s["bpp"] == 8:
            pal = {}
            if s.get("palette"):
                pobj = m.dd_objects.get(s["palette"])
                if pobj:
                    for i in range(256):
                        r, g, b, _ = struct.unpack("<BBBB", m.read(pobj["colors"] + 4 * i, 4))
                        pal[i] = (r, g, b)
            rgb = png.expand_8bpp(raw, w, h, pitch, pal)
        else:
            return
        png.write_png(path, w, h, rgb)
        m.log("FRAME %d %dx%d %dbpp (%s) -> %s" % (
            m.frame_count, w, h, s["bpp"], why, path))
        mode = getattr(m, "diagnostic_capture_mode", None)
        if mode is not None or getattr(m, "diagnostic_capture_at_or_after_ms", 0):
            m.log("FRAME_OBSERVATION frame=%d guest_ms=%d screen=%d update=%d mode=%d" %
                  (m.frame_count, now, m.screen_updates, m.update_count, m.read_u8(0x10DE045)))
    except Exception as e:
        m.log("FRAME dump failed: %s" % e)


def _dispatch(m, kind, name, a):
    this = a[0] if a else 0
    if getattr(m, "verbose", False):
        m.log("  DD %s::%s this=0x%08x args=%s" % (
            kind, name, this, " ".join("0x%x" % x for x in a[1:])))
    o = _obj(m, this)
    if kind == "IDirectDrawPalette":
        return _palette_method(m, o, name, a)
    if kind == "IDirectDraw":
        return _dd_method(m, o, name, a)
    return _surf_method(m, o, name, a)


# ---------------------------------------------------------------- palette
def _palette_method(m, o, name, a):
    if name == "QueryInterface":
        if a[2]:
            m.write_u32(a[2], o["this"])
        return 0
    if name == "AddRef":
        return m.read_u32(o["this"] + 4) + 1
    if name == "Release":
        return 0
    if name == "GetEntries":
        start, count, entries = a[1], a[2], a[3]
        data = m.read(o["colors"] + start * 4, min(count, 256 - start) * 4)
        m.write(entries, data)
        return 0
    return 0


# ---------------------------------------------------------------- IDirectDraw
def _dd_method(m, o, name, a):
    if name == "QueryInterface":
        if a[2]:
            m.write_u32(a[2], o["this"])
        return 0
    if name == "AddRef":
        return m.read_u32(o["this"] + 4) + 1
    if name == "Release":
        return 0
    if name == "SetCooperativeLevel":
        m.log("  DD SetCooperativeLevel(hwnd=0x%x, flags=0x%x)" % (a[1], a[2]))
        m.coop_hwnd = a[1]
        m.coop_flags = a[2]
        # DDSCL_FULLSCREEN: the fake display is the whole window, so the
        # window's client area follows the display mode.  The guest learns
        # that from WM_SIZE (see SetDisplayMode below), exactly like a real
        # fullscreen DirectDraw handoff.
        m.fullscreen_hwnd = a[1] if (a[2] & 0x1) else 0
        return 0
    if name == "SetDisplayMode":
        w, h, bpp = a[1], a[2], a[3]
        # HYPOTHESIS(ddraw): accept any requested mode and keep drawing into
        # a shadow framebuffer; the guest's own mode choice is not corrected.
        m.display.update(w=w, h=h, bpp=bpp)
        m.log("  DD SetDisplayMode(%dx%d, %dbpp)" % (w, h, bpp))
        hwnd = getattr(m, "fullscreen_hwnd", 0)
        win = m.windows.get(hwnd) if hwnd else None
        if win and (win["w"] != w or win["h"] != h):
            win["w"], win["h"] = w, h
            from handlers_user32 import _post, WM_SIZE
            _post(m, hwnd, WM_SIZE, 0, ((h & 0xFFFF) << 16) | (w & 0xFFFF))
        return 0
    if name == "RestoreDisplayMode":
        return 0
    if name == "GetDisplayMode":
        p = a[1]
        size = m.read_u32(p)
        m.write(p + 4, struct.pack("<IIII", 1, m.display["w"], m.display["h"],
                                   m.display["bpp"]))
        return 0
    if name == "CreateSurface":
        return _create_surface(m, o, a[1], a[2])
    if name == "CreatePalette":
        flags, entries, outp = a[1], a[2], a[3]
        colors = m.alloc(1024)
        m.write(colors, bytes(m.read(entries, 1024)))
        pal = _make_object(m, "IDirectDrawPalette", DD_PALETTE_METHODS, {
            "colors": colors, "flags": flags}, "palette")
        m.write_u32(outp, pal)
        return 0
    if name == "CreateClipper":
        return DDERR_GENERIC
    if name == "GetCaps":
        p = a[1]
        m.write(p, struct.pack("<IIII", 0x4000, 0x4000, 0, 0))
        return 0
    if name == "GetAvailableVidMem":
        if a[2]:
            m.write_u32(a[2], 0x4000000)
        if a[3]:
            m.write_u32(a[3], 0x3F00000)
        return 0
    if name == "GetVerticalBlankStatus":
        if a[1]:
            m.write_u32(a[1], 1)
        return 0
    if name == "GetMonitorFrequency":
        if a[1]:
            m.write_u32(a[1], 60)
        return 0
    if name == "GetScanLine":
        if a[1]:
            m.write_u32(a[1], 0)
        return 0
    if name == "GetDeviceIdentifier":
        p = a[1]
        m.write(p, b"\x00" * 100)
        m.write_cstr(p + 4, "Emulated DirectDraw")
        return 0
    if name == "GetGDISurface":
        if a[1]:
            m.write_u32(a[1], m.primary)
        return 0
    if name in ("Compact", "RestoreAllSurfaces", "TestCooperativeLevel",
                "FlipToGDISurface", "Initialize", "WaitForVerticalBlank"):
        return 0
    if name in ("EnumDisplayModes", "EnumSurfaces"):
        return 0
    m.log("  DD unimplemented method %s -> DD_OK" % name)
    return 0


def _create_surface(m, o, desc, outp):
    flags = m.read_u32(desc + 4)
    h = m.read_u32(desc + 8)
    w = m.read_u32(desc + 12)
    pitch = m.read_i32(desc + 16) if flags & DDSD_PITCH else None
    backcount = m.read_u32(desc + 20) if flags & DDSD_BACKBUFFERCOUNT else 0
    caps = m.read_u32(desc + 104) if m.read_u32(desc) >= 104 else 0
    bpp = m.read_u32(desc + 84) if flags & DDSD_PIXELFORMAT else 0
    if not w:
        w = m.display["w"]
    if not h:
        h = m.display["h"]
    if not bpp:
        bpp = m.display["bpp"]
    if caps & DDSCAPS_PRIMARYSURFACE:
        if not w or w < 64:
            w = m.display["w"]
        if not h or h < 64:
            h = m.display["h"]
    pal = 0
    if caps & 0x100 and m.dd_objects:
        pal = 0
    s = _new_surface(m, w, h, bpp, caps, "primary" if caps & DDSCAPS_PRIMARYSURFACE else "surface",
                     palette=pal, pitch=pitch)
    so = m.dd_objects[s]
    m.write_u32(outp, s)
    if caps & DDSCAPS_PRIMARYSURFACE:
        m.primary = s
        so["front"] = s
        count = 1 if (caps & (DDSCAPS_FLIP | DDSCAPS_COMPLEX) and backcount == 0) else backcount
        back = None
        for i in range(count):
            b = _new_surface(m, w, abs(h), bpp, DDSCAPS_BACKBUFFER | DDSCAPS_FLIP,
                             "back%d" % i, pitch=pitch)
            m.dd_objects[b]["front"] = s
            m.dd_objects[b]["owner"] = s
            so["attached"][DDSCAPS_BACKBUFFER | DDSCAPS_FLIP] = b
            so["attached"][DDSCAPS_BACKBUFFER] = b
            back = b
        m.log("  DD CreateSurface PRIMARY %dx%d %dbpp caps=0x%x back=%d -> 0x%x" % (
            w, h, bpp, caps, count, s))
    else:
        m.log("  DD CreateSurface %dx%d %dbpp caps=0x%x -> 0x%x" % (w, h, bpp, caps, s))
    return 0


# ---------------------------------------------------------------- surface
def _surf_method(m, o, name, a):
    if name == "QueryInterface":
        if a[2]:
            m.write_u32(a[2], o["this"])
        return 0
    if name == "AddRef":
        return m.read_u32(o["this"] + 4) + 1
    if name == "Release":
        return 0
    if name == "Lock":
        rect, desc = a[1], a[2]
        # HYPOTHESIS(ddraw): Lock exposes the shadow framebuffer directly;
        # no real display memory or bank switching exists.
        l, t, r, b = _rect(m, rect)
        size = m.read_u32(desc)
        ptr = o["buf"] + t * o["pitch"] + l * max(o["bpp"] // 8, 1)
        if size >= 108:
            m.write_u32(desc + 4, DDSD_LPSURFACE | DDSD_PITCH | DDSD_WIDTH |
                        DDSD_HEIGHT | DDSD_PIXELFORMAT)
            m.write_u32(desc + 8, o["h"])
            m.write_u32(desc + 12, o["w"])
            m.write_u32(desc + 16, o["pitch"])
            m.write_u32(desc + 36, ptr)
            m.write(desc + 72, struct.pack("<IIIIIIII", 32, 1, 0, o["bpp"],
                                           o["masks"][0], o["masks"][1],
                                           o["masks"][2], 0))
            m.write_u32(desc + 104, o["caps"])
        o["locked"] = True
        return 0
    if name == "Unlock":
        o["locked"] = False
        if o["caps"] & DDSCAPS_PRIMARYSURFACE and not o["front"]:
            _dump(m, o, "unlock primary")
        return 0
    if name == "Flip":
        front = o if o["caps"] & DDSCAPS_PRIMARYSURFACE else m.dd_objects.get(o.get("owner"))
        if front:
            back = front["attached"].get(DDSCAPS_BACKBUFFER)
            if back:
                bs = m.dd_objects[back]
                _copy_rect(m, front, bs, 0, 0, 0, 0, min(front["w"], bs["w"]),
                           min(abs(front["h"]), abs(bs["h"])))
            m.screen_updates += 1
            _dump(m, front, "flip")
        return 0
    if name == "Blt":
        dstrect, src, srcrect = a[1], a[2], a[3]
        s = _obj(m, src)
        if s:
            dl, dt, dr, db = _rect(m, dstrect)
            sl, st, sr, sb = _rect(m, srcrect)
            _copy_rect(m, o, s, dl, dt, sl, st, dr - dl, db - dt)
        _maybe_dump(m, o, "blt")
        return 0
    if name == "BltFast":
        x, y, src, srcrect = a[1], a[2], a[3], a[4]
        s = _obj(m, src)
        if s:
            sl, st, sr, sb = _rect(m, srcrect)
            if sr == 0 and sb == 0:
                sr, sb = s["w"], abs(s["h"])
            _copy_rect(m, o, s, x, y, sl, st, sr - sl, sb - st)
        _maybe_dump(m, o, "bltfast")
        return 0
    if name == "GetAttachedSurface":
        capsp, outp = a[1], a[2]
        caps = m.read_u32(capsp) if capsp else DDSCAPS_BACKBUFFER
        att = o["attached"].get(caps) or o["attached"].get(DDSCAPS_BACKBUFFER)
        if att:
            m.write_u32(outp, att)
            m.log("  DD GetAttachedSurface caps=0x%x -> 0x%x" % (caps, att))
            return 0
        return DDERR_GENERIC
    if name == "GetSurfaceDesc":
        _write_desc(m, a[1], o)
        return 0
    if name == "GetPixelFormat":
        p = a[1]
        m.write_u32(p, 32)
        m.write(p + 4, struct.pack("<IIIIIII", 1, 0, o["bpp"], o["masks"][0],
                                   o["masks"][1], o["masks"][2], 0))
        return 0
    if name == "GetCaps":
        if a[1]:
            m.write_u32(a[1], o["caps"])
        return 0
    if name == "IsLost":
        return 0
    if name == "Restore":
        return 0
    if name == "SetPalette":
        o["palette"] = a[1]
        return 0
    if name == "GetPalette":
        if a[1]:
            m.write_u32(a[1], o.get("palette") or 0)
        return 0
    if name == "SetColorKey":
        return 0
    if name == "GetColorKey":
        return DDERR_GENERIC
    if name == "GetDDInterface":
        if a[1]:
            m.write_u32(a[1], 0)
        return DDERR_GENERIC
    if name == "GetDC":
        if a[1]:
            m.write_u32(a[1], 0x00080001)
        return 0
    if name == "ReleaseDC":
        return 0
    if name in ("GetBltStatus", "GetFlipStatus"):
        if a[1]:
            m.write_u32(a[1], 0)
        return 0
    if name in ("SetClipper", "GetClipper", "AddAttachedSurface",
                "DeleteAttachedSurface", "Restore", "UpdateOverlay",
                "UpdateOverlayDisplay", "UpdateOverlayZOrder",
                "SetOverlayPosition", "GetOverlayPosition", "PageLock",
                "PageUnlock", "SetPrivateData", "FreePrivateData",
                "ChangeUniquenessValue", "SetPriority", "SetLOD",
                "AddOverlayDirtyRect", "BltBatch", "Initialize"):
        return 0
    if name == "GetPriority":
        if a[1]:
            m.write_u32(a[1], 0)
        return 0
    if name == "GetLOD":
        if a[1]:
            m.write_u32(a[1], 0x1000)
        return 0
    if name == "GetUniquenessValue":
        if a[1]:
            m.write_u32(a[1], 0)
        return 0
    m.log("  DD unimplemented surface method %s -> DD_OK" % name)
    return 0


# ---------------------------------------------------------------- exports
@api("ddraw", "DirectDrawCreate", 3)
def DirectDrawCreate(m, a):
    guid, outp, outer = a
    dd = _make_object(m, "IDirectDraw", DD_METHODS, {"w": 0, "h": 0}, "directdraw")
    if outp:
        m.write_u32(outp, dd)
    if outer and guid:
        m.log("  NOTE: DirectDrawCreate outer object ignored")
    return 0


@api("ddraw", "DirectDrawCreateEx", 4)
def DirectDrawCreateEx(m, a):
    guid, outp, iid, outer = a
    dd = _make_object(m, "IDirectDraw", DD_METHODS, {"w": 0, "h": 0}, "directdraw-ex")
    if outp:
        m.write_u32(outp, dd)
    return 0
