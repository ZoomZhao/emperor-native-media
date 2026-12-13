"""Scripted mouse/keyboard input delivered through the existing message pump.

The original game polls GetCursorPos/GetAsyncKeyState and processes
WM_MOUSEMOVE/WM_LBUTTONDOWN/WM_LBUTTONUP through its normal window procedure,
so the script only feeds those two channels; no UI state is written directly.

Script format (JSON):

  {"events": [
     {"screen": 3, "move": [363, 332]},
     {"screen": 3, "click": [363, 332]},
     {"t_ms": 130000, "key": 27},
     {"t_ms": 140000, "text": "hello"}
  ]}

`screen` counts completed primary-surface presents (every Blt/Flip into the
primary surface, whether or not a PNG is dumped).  `t_ms` is the emulated
millisecond clock used by GetTickCount/timeGetTime. `mode` is the original
Chinese EXE's UI mode byte at 0x10de045. When several are given, an event
fires only when all conditions hold.
`updates` is a minimum admitted city-update count and `message` matches the
active DATA1024 message index at 0x10bf504. A `choice` labels the input;
the run log records it after the active dialog changes or closes.
One `click` or `rclick` may specify a `hold_ms` from 1 to 5000 guest
milliseconds for a held-button capture. The default remains 150.
Only explicit holds log both the deadline and the actual release poll
(INPUT_HOLD_RELEASE), not the time the game consumes the queued message.

HYPOTHESIS(message-ok-ack): load_first_save_ack.json clicks the visible
bottom-right OK button on the observed mode-5 notification. That input is
appropriate for this save's reference trajectory; verify other notifications
before reusing it.
The original load_first_save.json leaves the message open for diagnosis.
"""

import json
import hashlib
import time
from collections import Counter

WM_MOUSEMOVE = 0x0200
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
WM_RBUTTONDOWN = 0x0204
WM_RBUTTONUP = 0x0205
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_CHAR = 0x0102

MK_LBUTTON = 0x0001
MK_RBUTTON = 0x0002


def _make_event(spec):
    hold = spec.get("hold_ms")
    if "hold_ms" in spec and (type(hold) is not int or not 1 <= hold <= 5000
                              or bool(spec.get("click")) == bool(spec.get("rclick"))):
        raise ValueError("hold_ms needs exactly one click and 1..5000 guest milliseconds")
    ev = {
        "screen": spec.get("screen"),
        "t_ms": spec.get("t_ms"),
        "mode": spec.get("mode"),
        "updates": spec.get("updates"),
        "message": spec.get("message"),
        "record": spec.get("record"),
        "choice": spec.get("choice"),
        "ui_choice": spec.get("ui_choice"),
        "stable_ms": spec.get("stable_ms", 0),
        "stable_since": None,
        "stable_dialog": None,
        "move": spec.get("move"),
        "click": spec.get("click"),
        "rclick": spec.get("rclick"),
        "hold_ms": hold,
        "key_down": spec.get("key_down"),
        "key_up": spec.get("key_up"),
        "key": spec.get("key"),
        "text": spec.get("text"),
        "done": False,
        "desc": json.dumps(spec, ensure_ascii=False),
    }
    return ev


class InputScript:
    def __init__(self, path=None, events=None, wait_unknown_dialog=False):
        self.events = []
        self.path = path
        self.wait_unknown_dialog = wait_unknown_dialog
        if path:
            with open(path, "r", encoding="utf-8") as f:
                data = json.load(f)
            for spec in data.get("events", []):
                self.events.append(_make_event(spec))
        elif events:
            for spec in events:
                self.events.append(_make_event(spec))
        self.cursor = [0, 0]
        self.keys_down = set()
        self.keys_pressed = set()
        self.mouse_buttons = 0
        self.pending = []  # (guest_ms, callable)
        self.dialog_pending = None
        self.ui_choice_pending = None
        self.observed_dialog = None
        self.observed_mode = None
        self.fired = 0

    def _known_dialog(self, m):
        message = m.read_u32(0x10BF504)
        record = m.read_u32(0x1192B24)
        return any(not ev["done"] and ev["choice"] is not None and
                   ev["mode"] == 5 and
                   (ev["updates"] is None or m.update_count >= ev["updates"]) and
                   (ev["message"] is None or ev["message"] == message) and
                   (ev["record"] is None or ev["record"] == record)
                   for ev in self.events)

    def _known_ui_choice(self, m, mode):
        return any(not ev["done"] and ev["ui_choice"] is not None and
                   ev["mode"] == mode and
                   (ev["updates"] is None or m.update_count >= ev["updates"])
                   for ev in self.events)

    def _wait_for_policy(self, m, mode):
        """Pause inside the guest hook, before any more guest instructions run."""
        if not m.fixed_clock or not self.path:
            raise ValueError("waiting for dialog policy requires a fixed clock and script path")
        identity = ("message=%d record=%d" % (m.read_u32(0x10BF504), m.read_u32(0x1192B24))
                    if mode == 5 else "mode=%d" % mode)
        tag = "DIALOG" if mode == 5 else "UI"
        m.log("%s_POLICY_WAIT update=%d %s" % (tag, m.update_count, identity))
        known_choice = (lambda: self._known_dialog(m)) if mode == 5 else (
            lambda: self._known_ui_choice(m, mode))
        known = Counter(ev["desc"] for ev in self.events)
        while not known_choice():
            if getattr(m, "_watchdog_fired", False):
                raise TimeoutError("wall clock limit waiting for dialog policy")
            time.sleep(0.5)
            with open(self.path, "r", encoding="utf-8") as f:
                specs = json.load(f).get("events", [])
            revised = [_make_event(spec) for spec in specs]
            if known - Counter(ev["desc"] for ev in revised):
                raise ValueError("live dialog policy must append events without changing existing events")
            seen = Counter()
            for ev in revised:
                seen[ev["desc"]] += 1
                if seen[ev["desc"]] > known[ev["desc"]]:
                    self.events.append(ev)
                    known[ev["desc"]] += 1
        with open(self.path, "rb") as f:
            policy_sha256 = hashlib.sha256(f.read()).hexdigest()
        m.log("%s_POLICY_RESUME update=%d %s policy_sha256=%s" % (
            tag, m.update_count, identity, policy_sha256))

    # ------------------------------------------------------------ delivery
    def shift(self, screen=0, ms=0):
        """Offset every trigger by the current screen/clock (for phase 2)."""
        for ev in self.events:
            if ev["screen"] is not None:
                ev["screen"] += screen
            if ev["t_ms"] is not None:
                ev["t_ms"] += ms

    def _post(self, m, msg, wp, lp):
        from handlers_user32 import _post
        _post(m, m.main_hwnd, msg, wp, lp)

    def _lp(self, x, y):
        return ((y & 0xFFFF) << 16) | (x & 0xFFFF)

    def _move_to(self, m, x, y, buttons=0):
        self.cursor = [int(x), int(y)]
        self._post(m, WM_MOUSEMOVE, buttons, self._lp(x, y))

    def _click(self, m, x, y, button="left", hold_ms=None):
        self._move_to(m, x, y)
        if button == "left":
            self.mouse_buttons |= MK_LBUTTON
            self.keys_pressed.add(1)
            self._post(m, WM_LBUTTONDOWN, MK_LBUTTON, self._lp(x, y))
        else:
            self.mouse_buttons |= MK_RBUTTON
            self.keys_pressed.add(2)
            self._post(m, WM_RBUTTONDOWN, MK_RBUTTON, self._lp(x, y))
        now = m.now_ms()
        due = now + (150 if hold_ms is None else hold_ms)

        def release(poll_ms):
            self._release(m, x, y, button)
            if hold_ms is not None:
                m.log("INPUT_HOLD_RELEASE %s at (%d,%d) down_guest_ms=%d "
                      "release_due_guest_ms=%d release_guest_ms=%d screen=%d update=%d" %
                      (button, x, y, now, due, poll_ms,
                       getattr(m, "screen_updates", 0), getattr(m, "update_count", 0)))

        self.pending.append((due, release))
        m.log("INPUT click %s at (%d,%d)" % (button, x, y))
        if hold_ms is not None:
            m.log("INPUT_HOLD %s down_guest_ms=%d release_due_guest_ms=%d" %
                  (button, now, due))

    def _release(self, m, x, y, button):
        if button == "left":
            self.mouse_buttons &= ~MK_LBUTTON
            self._post(m, WM_LBUTTONUP, 0, self._lp(x, y))
        else:
            self.mouse_buttons &= ~MK_RBUTTON
            self._post(m, WM_RBUTTONUP, 0, self._lp(x, y))
        m.log("INPUT release %s at (%d,%d)" % (button, x, y))

    def _key_down(self, m, vk):
        vk = int(vk)
        if vk not in self.keys_down:
            self.keys_down.add(vk)
            self.keys_pressed.add(vk)
        self._post(m, WM_KEYDOWN, vk, 1 | ((vk & 0xFF) << 16))
        m.log("INPUT key_down %d" % vk)

    def _key_up(self, m, vk):
        vk = int(vk)
        self.keys_down.discard(vk)
        self._post(m, WM_KEYUP, vk, 0xC0000001 | ((vk & 0xFF) << 16))
        m.log("INPUT key_up %d" % vk)

    def _text(self, m, s):
        for ch in s:
            if ch in "\r\n":
                self._key_down(m, 13)
                self._key_up(m, 13)
            else:
                self._post(m, WM_CHAR, ord(ch), 1)
        m.log("INPUT text %r" % s)

    def apply(self, m, ev):
        if ev["move"]:
            self._move_to(m, ev["move"][0], ev["move"][1])
        if ev["click"]:
            self._click(m, ev["click"][0], ev["click"][1], hold_ms=ev["hold_ms"])
        if ev["rclick"]:
            self._click(m, ev["rclick"][0], ev["rclick"][1], "right", ev["hold_ms"])
        if ev["key_down"] is not None:
            self._key_down(m, ev["key_down"])
        if ev["key_up"] is not None:
            self._key_up(m, ev["key_up"])
        if ev["key"] is not None:
            self._key_down(m, ev["key"])
            self._key_up(m, ev["key"])
        if ev["text"]:
            self._text(m, ev["text"])
        ev["done"] = True

    # ---------------------------------------------------------------- poll
    def poll(self, m):
        if not getattr(self, "_poll_logged", False):
            self._poll_logged = True
            m.log("INPUT poll started (%d events)" % len(self.events))
        now = m.now_ms()
        if getattr(m, "update_count", 0):
            mode = m.read_u8(0x10DE045)
            if mode != self.observed_mode:
                m.log("UI_MODE update=%d mode=%d" % (m.update_count, mode))
                self.observed_mode = mode
            # HYPOTHESIS(victory-checkpoint-boundary): the city update has
            # completed when its victory panel opens. Capture before Proceed,
            # which leaves the city and may prevent another update hook.
            checkpoints = getattr(m, "chain_checkpoints", None)
            if mode == 66 and checkpoints and checkpoints[0]["updates"] == m.update_count:
                m.log("CHECKPOINT_BOUNDARY update=%d mode=66 before-victory-choice" % m.update_count)
                m.chain_checkpoint()
                return
            if mode == 5:
                dialog = (m.read_u32(0x10BF504), m.read_u32(0x1192B24))
                if dialog != self.observed_dialog:
                    m.log("DIALOG_OPEN update=%d message=%d record=%d" % (
                        m.update_count, *dialog))
                    self.observed_dialog = dialog
            else:
                self.observed_dialog = None
        if self.dialog_pending is not None:
            update, message, record, choice = self.dialog_pending
            if (m.read_u8(0x10DE045) != 5 or m.read_u32(0x10BF504) != message or
                    m.read_u32(0x1192B24) != record):
                m.log("DIALOG_CHOICE update=%d message=%d record=%d choice=%s" % (
                    update, message, record, choice))
                self.dialog_pending = None
        if self.ui_choice_pending is not None:
            update, mode, choice = self.ui_choice_pending
            if m.read_u8(0x10DE045) != mode:
                m.log("UI_CHOICE update=%d mode=%d choice=%s" % (update, mode, choice))
                self.ui_choice_pending = None
        if self.pending:
            due = [p for p in self.pending if p[0] <= now]
            if due:
                self.pending = [p for p in self.pending if p[0] > now]
                for _, fn in due:
                    fn(now)
        if self.wait_unknown_dialog and getattr(m, "update_count", 0) and not self.pending:
            mode = m.read_u8(0x10DE045)
            if mode == 5 and self.dialog_pending is None and not self._known_dialog(m):
                self._wait_for_policy(m, mode)
            elif mode == 66 and self.ui_choice_pending is None and not self._known_ui_choice(m, mode):
                self._wait_for_policy(m, mode)
        if not self.events:
            return
        screen = getattr(m, "screen_updates", 0)
        for ev in self.events:
            if ev["done"]:
                continue
            if ev["stable_ms"] and m.read_u8(0x10DE045) != (ev["mode"] if ev["mode"] is not None else 5):
                ev["stable_dialog"] = ev["stable_since"] = None
            if ev["t_ms"] is not None and now < ev["t_ms"]:
                continue
            if ev["screen"] is not None and screen < ev["screen"]:
                continue
            if ev["mode"] is not None and m.read_u8(0x10DE045) != ev["mode"]:
                continue
            if ev["updates"] is not None and getattr(m, "update_count", 0) < ev["updates"]:
                continue
            if ev["message"] is not None and (m.read_u8(0x10DE045) != 5 or
                                                  m.read_u32(0x10BF504) != ev["message"]):
                continue
            if ev["record"] is not None and m.read_u32(0x1192B24) != ev["record"]:
                continue
            if ev["choice"] is not None and self.dialog_pending is not None:
                continue
            if ev["ui_choice"] is not None and self.ui_choice_pending is not None:
                continue
            if ev["stable_ms"]:
                dialog = (m.read_u32(0x10BF504), m.read_u32(0x1192B24))
                if ev["stable_dialog"] != dialog:
                    ev["stable_dialog"] = dialog
                    ev["stable_since"] = now
                if now - ev["stable_since"] < ev["stable_ms"]:
                    continue
            m.log("INPUT fire at t=%dms screen=%d: %s" % (now, screen, ev["desc"]))
            if ev["choice"] is not None:
                self.dialog_pending = (getattr(m, "update_count", 0),
                                       m.read_u32(0x10BF504), m.read_u32(0x1192B24),
                                       ev["choice"])
            if ev["ui_choice"] is not None:
                self.ui_choice_pending = (getattr(m, "update_count", 0),
                                          m.read_u8(0x10DE045), ev["ui_choice"])
            self.apply(m, ev)

    def async_key_state(self, vk):
        vk = int(vk) & 0xFF
        state = 0
        down = vk in self.keys_down
        if vk == 1:
            down = bool(self.mouse_buttons & MK_LBUTTON)
        elif vk == 2:
            down = bool(self.mouse_buttons & MK_RBUTTON)
        if down:
            state |= 0x8000
        if vk in self.keys_pressed:
            self.keys_pressed.discard(vk)
            state |= 0x0001
        return state

    def key_state(self, vk):
        vk = int(vk) & 0xFF
        if vk == 1:
            return 0x8000 if self.mouse_buttons & MK_LBUTTON else 0
        if vk == 2:
            return 0x8000 if self.mouse_buttons & MK_RBUTTON else 0
        return 0x8000 if vk in self.keys_down else 0
