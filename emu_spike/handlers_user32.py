"""USER32 handlers: classes, windows, messages, minimal GDI-adjacent text."""

import struct

from api import api


WM_CREATE = 0x0001
WM_DESTROY = 0x0002
WM_SIZE = 0x0005
WM_PAINT = 0x000F
WM_CLOSE = 0x0010
WM_QUIT = 0x0012
WM_ERASEBKGND = 0x0014
WM_SHOWWINDOW = 0x0018
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_CHAR = 0x0102
WM_NCCREATE = 0x0081
WM_NCDESTROY = 0x0082


def _init_state(m):
    if getattr(m, "u32_ready", False):
        return
    m.u32_ready = True
    m.classes = {}
    m.next_class = 0
    m.windows = {}
    m.next_hwnd = 0x00010001
    m.msg_queue = []
    m.sent_paint = False
    m.getmessage_paints = 0
    m.main_hwnd = 0
    m.props = {}
    m.next_dc = 0x00020001
    m.next_gdi = 0x00030001
    m.next_timer = 1
    m.cursor_show = 0
    m.capture = 0
    m.last_message_pos = 0


def _win(m, hwnd):
    return m.windows.get(hwnd)


def _wndproc(m, hwnd):
    w = m.windows.get(hwnd)
    if not w:
        return 0
    return w["wndproc"]


def _post(m, hwnd, msg, wp=0, lp=0):
    m.msg_queue.append((hwnd, msg, wp, lp))


def _write_msg(m, p, hwnd, msg, wp, lp):
    m.write(p, struct.pack("<IIIIIII", hwnd, msg, wp, lp, 0, 0, 0))
    if 0x200 <= msg <= 0x20F:
        m.last_message_pos = lp


# ---------------------------------------------------------------- classes
@api("user32", "RegisterClassA", 1)
def RegisterClassA(m, a):
    p = a[0]
    wndproc = m.read_u32(p + 4)
    namep = m.read_u32(p + 36)
    name = m.read_cstr(namep)
    atom = 0xC100 + m.next_class
    m.next_class += 1
    m.classes[name.lower()] = {"name": name, "wndproc": wndproc, "atom": atom,
                               "style": m.read_u32(p), "hinst": m.read_u32(p + 16),
                               "hbr": m.read_u32(p + 28)}
    m.log("  RegisterClassA(%s) wndproc=0x%08x atom=0x%x" % (name, wndproc, atom))
    return atom


@api("user32", "GetClassInfoA", 3)
def GetClassInfoA(m, a):
    hinst, namep, out = a
    name = m.read_cstr(namep).lower()
    c = m.classes.get(name)
    if not c:
        return 0
    m.write_u32(out + 4, c["wndproc"])
    m.write_u32(out + 36, 0)
    return 1


@api("user32", "RegisterWindowMessageA", 1)
def RegisterWindowMessageA(m, a):
    s = m.read_cstr(a[0])
    h = 0xC000
    for ch in s:
        h = (h * 31 + ord(ch)) & 0xFFFF
    return 0xC000 + h % 0x3FFF


# ---------------------------------------------------------------- windows
@api("user32", "CreateWindowExA", 12)
def CreateWindowExA(m, a):
    exstyle, clsp, titlep, style, x, y, w, h, parent, menu, hinst, param = a
    if clsp < 0x10000:
        cname = "#%d" % clsp
    else:
        cname = m.read_cstr(clsp)
    cls = m.classes.get(cname.lower())
    hwnd = m.next_hwnd
    m.next_hwnd += 4
    m.windows[hwnd] = {
        "class": cname, "title": m.read_cstr(titlep) if titlep else "",
        "wndproc": cls["wndproc"] if cls else 0,
        "style": style, "exstyle": exstyle, "x": x, "y": y, "w": w, "h": h,
        "parent": parent, "visible": bool(style & 0x10000000), "userdata": 0,
        "longs": {}, "destroyed": False,
    }
    if not m.main_hwnd:
        m.main_hwnd = hwnd
    m.log("  CreateWindowExA(%s, '%s', %dx%d) -> hwnd=0x%x wndproc=0x%08x" % (
        cname, m.windows[hwnd]["title"], w, h, hwnd, m.windows[hwnd]["wndproc"]))
    proc = m.windows[hwnd]["wndproc"]
    if proc:
        cs = m.alloc(0x50)
        m.write(cs, struct.pack("<IIIIIIIIIIII", 0x50, 0, hinst, menu, hwnd,
                                0, 0, 0, 0, 0, 0, param))
        return m.defer(proc, [hwnd, WM_CREATE, 0, cs], 12,
                       on_return=lambda eax: hwnd)
    return hwnd


@api("user32", "DestroyWindow", 1)
def DestroyWindow(m, a):
    hwnd = a[0]
    w = m.windows.get(hwnd)
    if not w:
        return 0
    w["destroyed"] = True
    proc = w["wndproc"]
    if proc:
        return m.defer(proc, [hwnd, WM_DESTROY, 0, 0], 1, on_return=lambda eax: 1)
    return 1


@api("user32", "DefWindowProcA", 4)
def DefWindowProcA(m, a):
    hwnd, msg, wp, lp = a
    if msg == WM_ERASEBKGND:
        return 1
    if msg == WM_NCDESTROY:
        return 0
    return 0


@api("user32", "ShowWindow", 2)
def ShowWindow(m, a):
    hwnd, cmd = a
    w = m.windows.get(hwnd)
    if not w:
        return 0
    old = w["visible"]
    w["visible"] = cmd != 0
    return 0 if old else 1


@api("user32", "UpdateWindow", 1)
def UpdateWindow(m, a):
    hwnd = a[0]
    proc = _wndproc(m, hwnd)
    if proc:
        return m.defer(proc, [hwnd, WM_PAINT, 0, 0], 1, on_return=lambda eax: 1)
    return 1


@api("user32", "SetWindowPos", 7)
def SetWindowPos(m, a):
    hwnd, after, x, y, cx, cy, flags = a
    w = m.windows.get(hwnd)
    if w:
        if not (flags & 0x2):
            w["x"], w["y"] = x, y
        if not (flags & 0x1):
            w["w"], w["h"] = cx, cy
    return 1


@api("user32", "MoveWindow", 6)
def MoveWindow(m, a):
    hwnd, x, y, w, h, repaint = a
    win = m.windows.get(hwnd)
    if win:
        win.update(x=x, y=y, w=w, h=h)
    return 1


def _rect(m, p, l, t, r, b):
    m.write(p, struct.pack("<iiii", l, t, r, b))


@api("user32", "GetClientRect", 2)
def GetClientRect(m, a):
    hwnd, p = a
    w = m.windows.get(hwnd) or {"w": 1024, "h": 768}
    _rect(m, p, 0, 0, w["w"], w["h"])
    return 1


@api("user32", "GetWindowRect", 2)
def GetWindowRect(m, a):
    hwnd, p = a
    w = m.windows.get(hwnd) or {"x": 0, "y": 0, "w": 1024, "h": 768}
    _rect(m, p, w["x"], w["y"], w["x"] + w["w"], w["y"] + w["h"])
    return 1


@api("user32", "AdjustWindowRectEx", 4)
def AdjustWindowRectEx(m, a):
    p, style, menu, exstyle = a
    l, t, r, b = struct.unpack("<iiii", m.read(p, 16))
    frame = 4
    cap = 20 if style & 0x00C00000 else 0
    _rect(m, p, l - frame, t - cap - frame, r + frame, b + frame)
    return 1


@api("user32", "SetWindowLongA", 3)
def SetWindowLongA(m, a):
    hwnd, idx, val = a
    w = m.windows.get(hwnd)
    if not w:
        return 0
    if idx == -4:
        old = w["wndproc"]
        w["wndproc"] = val
        return old
    old = w["longs"].get(idx, 0)
    w["longs"][idx] = val
    if idx == -16:
        w["style"] = val
    return old


@api("user32", "GetWindowLongA", 2)
def GetWindowLongA(m, a):
    hwnd, idx = a
    w = m.windows.get(hwnd)
    if not w:
        return 0
    if idx == -4:
        return w["wndproc"]
    if idx == -16:
        return w["style"]
    return w["longs"].get(idx, 0)


@api("user32", "GetClassLongA", 2)
def GetClassLongA(m, a):
    return 0


@api("user32", "GetWindowTextA", 3)
def GetWindowTextA(m, a):
    hwnd, buf, n = a
    w = m.windows.get(hwnd)
    s = w["title"] if w else ""
    if n:
        m.write(buf, s.encode("latin1")[:n - 1] + b"\x00")
    return len(s)


@api("user32", "SetWindowTextA", 2)
def SetWindowTextA(m, a):
    hwnd, s = a
    w = m.windows.get(hwnd)
    if w:
        w["title"] = m.read_cstr(s)
    return 1


@api("user32", "GetClassNameA", 3)
def GetClassNameA(m, a):
    hwnd, buf, n = a
    w = m.windows.get(hwnd)
    s = w["class"] if w else ""
    if n:
        m.write(buf, s.encode("latin1")[:n - 1] + b"\x00")
    return len(s)


@api("user32", "FindWindowA", 2)
def FindWindowA(m, a):
    clsp, titlep = a
    cname = m.read_cstr(clsp).lower() if clsp else None
    title = m.read_cstr(titlep).lower() if titlep else None
    for hwnd, w in m.windows.items():
        if cname and w["class"].lower() != cname:
            continue
        if title and w["title"].lower() != title:
            continue
        return hwnd
    return 0


@api("user32", "GetForegroundWindow", 0)
def GetForegroundWindow(m, a):
    return m.main_hwnd


@api("user32", "SetForegroundWindow", 1)
def SetForegroundWindow(m, a):
    return 1


@api("user32", "GetDesktopWindow", 0)
def GetDesktopWindow(m, a):
    return 0x00010000


@api("user32", "GetParent", 1)
def GetParent(m, a):
    w = m.windows.get(a[0])
    return w["parent"] if w else 0


@api("user32", "GetTopWindow", 1)
def GetTopWindow(m, a):
    return 0


@api("user32", "GetWindow", 2)
def GetWindow(m, a):
    return 0


@api("user32", "GetLastActivePopup", 1)
def GetLastActivePopup(m, a):
    return a[0]


@api("user32", "IsIconic", 1)
def IsIconic(m, a):
    return 0


@api("user32", "IsWindowVisible", 1)
def IsWindowVisible(m, a):
    w = m.windows.get(a[0])
    return 1 if (w and w["visible"]) else 0


@api("user32", "IsWindowEnabled", 1)
def IsWindowEnabled(m, a):
    return 1


@api("user32", "EnableWindow", 2)
def EnableWindow(m, a):
    return 1


@api("user32", "GetWindowPlacement", 2)
def GetWindowPlacement(m, a):
    m.write(a[1], b"\x00" * 44)
    return 1


@api("user32", "GetFocus", 0)
def GetFocus(m, a):
    return m.main_hwnd


@api("user32", "SetFocus", 1)
def SetFocus(m, a):
    return 0


@api("user32", "GetCapture", 0)
def GetCapture(m, a):
    return m.capture


@api("user32", "SetCapture", 1)
def SetCapture(m, a):
    old = m.capture
    m.capture = a[0]
    return old


@api("user32", "ReleaseCapture", 0)
def ReleaseCapture(m, a):
    m.capture = 0
    return 1


@api("user32", "WindowFromPoint", 2)
def WindowFromPoint(m, a):
    return m.main_hwnd


@api("user32", "CharUpperA", 1)
def CharUpperA(m, a):
    p = a[0]
    if p < 0x10000:
        return ord(chr(p).upper()) if chr(p).isalpha() else p
    s = m.read_cstr(p)
    m.write_cstr(p, s.upper())
    return p


# ---------------------------------------------------------------- messages
@api("user32", "PeekMessageA", 5)
def PeekMessageA(m, a):
    if not getattr(m, "_peek_logged", False):
        m._peek_logged = True
        m.log("PEEK first call input=%r" % (m.input,))
    if m.input is not None:
        m.input.poll(m)
    pmsg, hwnd, mn, mx, remove = a
    for i, (h, msg, wp, lp) in enumerate(m.msg_queue):
        if hwnd and h != hwnd:
            continue
        if (mn or mx) and (msg < mn or msg > mx):
            continue
        _write_msg(m, pmsg, h, msg, wp, lp)
        if remove:
            m.msg_queue.pop(i)
        return 1
    if remove:
        m.write(pmsg, b"\x00" * 28)
    return 0


@api("user32", "GetMessageA", 4)
def GetMessageA(m, a):
    if m.input is not None:
        m.input.poll(m)
    pmsg, hwnd, mn, mx = a
    for i, (h, msg, wp, lp) in enumerate(m.msg_queue):
        if hwnd and h != hwnd:
            continue
        if (mn or mx) and (msg < mn or msg > mx):
            continue
        _write_msg(m, pmsg, h, msg, wp, lp)
        m.msg_queue.pop(i)
        if msg == WM_QUIT:
            return 0
        return 1
    # HYPOTHESIS(input): no real input source; synthesize WM_PAINT so the game
    # keeps running its render path instead of blocking forever.
    target = m.main_hwnd
    if target and m.getmessage_paints < 100000:
        m.getmessage_paints += 1
        _write_msg(m, pmsg, target, WM_PAINT, 0, 0)
        return 1
    return 0


@api("user32", "DispatchMessageA", 1)
def DispatchMessageA(m, a):
    pmsg = a[0]
    hwnd, msg, wp, lp = struct.unpack("<IIII", m.read(pmsg, 16))
    proc = _wndproc(m, hwnd)
    if 0x200 <= msg <= 0x20F:
        m.log("  DISPATCH hwnd=0x%x msg=0x%x wp=0x%x lp=0x%x proc=0x%08x" % (
            hwnd, msg, wp, lp, proc))
    if proc:
        return m.defer(proc, [hwnd, msg, wp, lp], 1)
    return 0


@api("user32", "TranslateMessage", 1)
def TranslateMessage(m, a):
    pmsg = a[0]
    hwnd, msg, wp, lp = struct.unpack("<IIII", m.read(pmsg, 16))
    if msg == WM_KEYDOWN and 0x20 <= (wp & 0xFF) < 0x7F:
        _post(m, hwnd, 0x0102, wp & 0xFF, lp)
        return 1
    return 0


@api("user32", "PostQuitMessage", 1)
def PostQuitMessage(m, a):
    _post(m, 0, WM_QUIT, a[0], 0)
    return 0


@api("user32", "PostMessageA", 4)
def PostMessageA(m, a):
    hwnd, msg, wp, lp = a
    _post(m, hwnd, msg, wp, lp)
    return 1


@api("user32", "SendMessageA", 4)
def SendMessageA(m, a):
    hwnd, msg, wp, lp = a
    proc = _wndproc(m, hwnd)
    if proc:
        return m.defer(proc, [hwnd, msg, wp, lp], 4)
    return 0


@api("user32", "CallWindowProcA", 5)
def CallWindowProcA(m, a):
    proc, hwnd, msg, wp, lp = a
    if proc:
        return m.defer(proc, [hwnd, msg, wp, lp], 5)
    return 0


@api("user32", "WaitMessage", 0)
def WaitMessage(m, a):
    return 1


@api("user32", "GetMessagePos", 0)
def GetMessagePos(m, a):
    return getattr(m, "last_message_pos", 0)


@api("user32", "GetMessageTime", 0)
def GetMessageTime(m, a):
    return m.now_ms() & 0xFFFFFFFF


@api("user32", "MessageBoxA", 4)
def MessageBoxA(m, a):
    hwnd, text, caption, typ = a
    m.log("  MessageBoxA('%s', '%s', 0x%x) -> IDOK" % (
        m.read_cstr(caption), m.read_cstr(text), typ))
    return 1


# ---------------------------------------------------------------- painting / dc
@api("user32", "GetDC", 1)
def GetDC(m, a):
    h = m.next_dc
    m.next_dc += 4
    return h


@api("user32", "ReleaseDC", 2)
def ReleaseDC(m, a):
    return 1


@api("user32", "BeginPaint", 2)
def BeginPaint(m, a):
    hwnd, ps = a
    m.write(ps, b"\x00" * 64)
    m.write_u32(ps, m.next_dc)
    m.next_dc += 4
    return m.read_u32(ps)


@api("user32", "EndPaint", 2)
def EndPaint(m, a):
    return 1


@api("user32", "InvalidateRect", 3)
def InvalidateRect(m, a):
    return 1


@api("user32", "ScreenToClient", 2)
def ScreenToClient(m, a):
    return 1


@api("user32", "ClientToScreen", 2)
def ClientToScreen(m, a):
    hwnd, p = a
    w = m.windows.get(hwnd)
    if w:
        x, y = struct.unpack("<ii", m.read(p, 8))
        m.write(p, struct.pack("<ii", x + w["x"], y + w["y"]))
    return 1


@api("user32", "MapWindowPoints", 4)
def MapWindowPoints(m, a):
    return 1


@api("user32", "CopyRect", 2)
def CopyRect(m, a):
    m.write(a[0], m.read(a[1], 16))
    return 1


@api("user32", "SetRect", 5)
def SetRect(m, a):
    p, l, t, r, b = a
    _rect(m, p, l, t, r, b)
    return 1


@api("user32", "PtInRect", 3)
def PtInRect(m, a):
    p, x, y = a
    l, t, r, b = struct.unpack("<iiii", m.read(p, 16))
    return 1 if (l <= x < r and t <= y < b) else 0


@api("user32", "GetCursorPos", 1)
def GetCursorPos(m, a):
    # The scripted source drives the real cursor; without one the pointer
    # sits at the client origin.
    if m.input is not None:
        x, y = m.input.cursor
    else:
        x, y = 0, 0
    m.write(a[0], struct.pack("<ii", x, y))
    return 1


@api("user32", "SetCursor", 1)
def SetCursor(m, a):
    return 0


@api("user32", "ShowCursor", 1)
def ShowCursor(m, a):
    m.cursor_show += 1 if a[0] else -1
    return m.cursor_show


@api("user32", "LoadCursorA", 2)
def LoadCursorA(m, a):
    return 0x00040001


@api("user32", "LoadIconA", 2)
def LoadIconA(m, a):
    return 0x00040002


@api("user32", "LoadBitmapA", 2)
def LoadBitmapA(m, a):
    return 0x00040003


@api("user32", "DestroyIcon", 1)
def DestroyIcon(m, a):
    return 1


@api("user32", "DestroyCursor", 1)
def DestroyCursor(m, a):
    return 1


@api("user32", "CreateIconIndirect", 1)
def CreateIconIndirect(m, a):
    return 0x00040004


@api("user32", "CreateCursor", 7)
def CreateCursor(m, a):
    return 0x00040005


@api("user32", "GetSysColor", 1)
def GetSysColor(m, a):
    return {0: 0x00C0C0C0, 1: 0x00808080, 5: 0x00FFFFFF,
            8: 0x00000000, 15: 0x00FFFFFF}.get(a[0], 0x00C0C0C0)


@api("user32", "GetSysColorBrush", 1)
def GetSysColorBrush(m, a):
    return 0x00040010 + (a[0] & 0xFF)


@api("user32", "GetSystemMetrics", 1)
def GetSystemMetrics(m, a):
    idx = a[0]
    vals = {0: 1024, 1: 768, 2: 4, 3: 4, 4: 20, 5: 4, 6: 4, 7: 4,
            8: 4, 9: 4, 11: 32, 12: 32, 15: 4, 16: 4, 19: 1, 20: 1,
            32: 4, 33: 4, 36: 1, 37: 1, 43: 4, 44: 4, 45: 2, 46: 2,
            48: 0, 49: 0, 50: 0, 67: 1, 68: 1, 69: 1, 70: 1,
            75: 1024, 76: 768, 78: 1024, 79: 768}
    return vals.get(idx, 0)


@api("user32", "SystemParametersInfoA", 4)
def SystemParametersInfoA(m, a):
    action, param, pv, ini = a
    if action == 0x0030 and pv:  # SPI_GETWORKAREA
        _rect(m, pv, 0, 0, 1024, 768)
        return 1
    if action == 0x0048 and pv:  # SPI_GETICONTITLELOGFONT
        m.write(pv, b"\x00" * 92)
        return 1
    if action == 0x000A and pv:  # SPI_GETMOUSE
        m.write(pv, b"\x00" * 12)
        return 1
    return 1


@api("user32", "GetWindowDC", 1)
def GetWindowDC(m, a):
    h = m.next_dc
    m.next_dc += 4
    return h


# ---------------------------------------------------------------- clipboard / props
@api("user32", "OpenClipboard", 1)
def OpenClipboard(m, a):
    return 1


@api("user32", "CloseClipboard", 0)
def CloseClipboard(m, a):
    return 1


@api("user32", "EmptyClipboard", 0)
def EmptyClipboard(m, a):
    return 1


@api("user32", "GetClipboardData", 1)
def GetClipboardData(m, a):
    return 0


@api("user32", "SetClipboardData", 2)
def SetClipboardData(m, a):
    return 0


@api("user32", "SetPropA", 3)
def SetPropA(m, a):
    hwnd, namep, val = a
    name = m.read_cstr(namep)
    m.props[(hwnd, name)] = val
    return 1


@api("user32", "GetPropA", 2)
def GetPropA(m, a):
    hwnd, namep = a
    return m.props.get((hwnd, m.read_cstr(namep)), 0)


@api("user32", "RemovePropA", 2)
def RemovePropA(m, a):
    hwnd, namep = a
    return m.props.pop((hwnd, m.read_cstr(namep)), 0)


# ---------------------------------------------------------------- timers / input
@api("user32", "SetTimer", 4)
def SetTimer(m, a):
    hwnd, tid, ms, proc = a
    if tid:
        return tid
    m.next_timer += 1
    return m.next_timer


@api("user32", "KillTimer", 2)
def KillTimer(m, a):
    return 1


@api("user32", "GetAsyncKeyState", 1)
def GetAsyncKeyState(m, a):
    if m.input is not None:
        return m.input.async_key_state(a[0])
    return 0


@api("user32", "GetKeyState", 1)
def GetKeyState(m, a):
    if m.input is not None:
        return m.input.key_state(a[0])
    return 0


@api("user32", "GetKeyboardLayout", 1)
def GetKeyboardLayout(m, a):
    return 0x08040804


# ---------------------------------------------------------------- menus / misc
@api("user32", "GetMenu", 1)
def GetMenu(m, a):
    return 0


@api("user32", "SetMenu", 2)
def SetMenu(m, a):
    return 1


@api("user32", "DestroyMenu", 1)
def DestroyMenu(m, a):
    return 1


@api("user32", "EnableMenuItem", 3)
def EnableMenuItem(m, a):
    return 0


@api("user32", "CheckMenuItem", 3)
def CheckMenuItem(m, a):
    return 0


@api("user32", "ModifyMenuA", 5)
def ModifyMenuA(m, a):
    return 1


@api("user32", "GetMenuState", 3)
def GetMenuState(m, a):
    return 0


@api("user32", "GetMenuItemID", 2)
def GetMenuItemID(m, a):
    return 0


@api("user32", "GetSubMenu", 2)
def GetSubMenu(m, a):
    return 0


@api("user32", "GetMenuItemCount", 1)
def GetMenuItemCount(m, a):
    return 0


@api("user32", "GetMenuCheckMarkDimensions", 0)
def GetMenuCheckMarkDimensions(m, a):
    return 0x000D000D


@api("user32", "SetMenuItemBitmaps", 5)
def SetMenuItemBitmaps(m, a):
    return 1


@api("user32", "GetDlgCtrlID", 1)
def GetDlgCtrlID(m, a):
    return 0


@api("user32", "GetDlgItem", 2)
def GetDlgItem(m, a):
    return 0


@api("user32", "GetNextDlgTabItem", 3)
def GetNextDlgTabItem(m, a):
    return 0


@api("user32", "WinHelpA", 4)
def WinHelpA(m, a):
    return 1


@api("user32", "SetWindowsHookExA", 4)
def SetWindowsHookExA(m, a):
    return 0x00050001


@api("user32", "UnhookWindowsHookEx", 1)
def UnhookWindowsHookEx(m, a):
    return 1


@api("user32", "CallNextHookEx", 4)
def CallNextHookEx(m, a):
    return 0


@api("user32", "LoadStringA", 4)
def LoadStringA(m, a):
    return 0


# ---------------------------------------------------------------- text drawing (in user32)
@api("user32", "DrawTextA", 5)
def DrawTextA(m, a):
    return 1


@api("user32", "TabbedTextOutA", 7)
def TabbedTextOutA(m, a):
    return 0


@api("user32", "GrayStringA", 9)
def GrayStringA(m, a):
    return 1


# ---------------------------------------------------------------- wsprintfA
def _fmt_printf(fmt, args, getstr):
    out = []
    i = 0
    ai = 0
    while i < len(fmt):
        ch = fmt[i]
        if ch != "%":
            out.append(ch)
            i += 1
            continue
        i += 1
        if i >= len(fmt):
            break
        spec = ""
        while i < len(fmt) and fmt[i] in "-+ #0123456789.*lLh":
            spec += fmt[i]
            i += 1
        if i >= len(fmt):
            break
        c = fmt[i]
        i += 1
        if c == "%":
            out.append("%")
            continue
        val = args[ai] if ai < len(args) else 0
        ai += 1
        spec2 = spec.replace("l", "").replace("h", "")
        try:
            if c in "diu":
                out.append(("%" + spec2 + "d") % (val if val < 0x80000000 else val - 0x100000000))
            elif c == "u":
                out.append(("%" + spec2 + "d") % val)
            elif c in "xX":
                out.append(("%" + spec2 + c) % val)
            elif c == "p":
                out.append("0x%08X" % val)
            elif c == "c":
                out.append(chr(val & 0xFF))
            elif c == "s":
                out.append(getstr(val))
            else:
                out.append("%" + spec + c)
        except Exception:
            out.append("")
    return "".join(out)


@api("user32", "wsprintfA", 2, cdecl=True)
def wsprintfA(m, a):
    outp, fmtp = a
    fmt = m.read_cstr(fmtp)
    esp = m.get_reg(0x14)  # UC_X86_REG_ESP
    vals = []
    for i in range(32):
        vals.append(m.read_u32(esp + 12 + 4 * i))
    text = _fmt_printf(fmt, vals, lambda p: m.read_cstr(p))
    m.write_cstr(outp, text, 2048)
    m.write(outp + len(text), b"\x00")
    return len(text)
