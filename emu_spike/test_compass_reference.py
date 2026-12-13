"""No assets: controlled traces of posted, dispatched and delayed events."""
import unittest

from scripts.compass_reference import actions, audit


def trace(paused):
    lines = []
    for screen in range(50, 88 if paused else 72):
        frame, update = screen - 49, 1 if paused else screen - 49
        lines.append(f"FRAME_OBSERVATION frame={frame} guest_ms={500 * screen} "
                     f"screen={screen} update={update} mode=1")
        for i, x in enumerate((861, 872, 885, 872)):
            trigger = 55 + 8 * i if paused else 53 + 6 * i
            if not paused and i == 3:
                continue
            start = trigger * 500
            if screen == trigger:
                lines.append(f"INPUT_HOLD left down_guest_ms={start} release_due_guest_ms={start+850}")
                lines.append(f" DISPATCH msg=0x201 wp=0x1 lp=0x2ec{x:04x} proc=stub")
            if screen == trigger + 2:
                lines.append(f"INPUT_HOLD_RELEASE left at ({x},748) down_guest_ms={start} "
                             f"release_due_guest_ms={start+850} release_guest_ms={start+1000} "
                             f"screen={screen} update={update}")
                lines.append(f" DISPATCH msg=0x202 wp=0x0 lp=0x2ec{x:04x} proc=stub")
    return lines


class CompassReferenceTests(unittest.TestCase):
    def test_gates(self):
        for paused in (True, False):
            clicks = [a for a in actions(paused) if "click" in a]
            self.assertEqual([c["screen"] for c in clicks], [55, 63, 71, 79] if paused else [53, 59, 65])
            self.assertEqual([c["click"][0] for c in clicks], [861, 872, 885, 872] if paused else [861, 872, 885])
            self.assertTrue(all(c["hold_ms"] == 850 and "t_ms" not in c for c in clicks))

    def test_running_trace(self):
        rows = audit(trace(False), False)
        self.assertEqual(rows[-1], (885, 16, 32500, 18, 33500))
        self.assertEqual(len(rows), 3)

    def test_paused_trace(self):
        rows = audit(trace(True), True)
        self.assertEqual(rows[0], (861, 6, 27500, 8, 28500))
        self.assertEqual(len(rows), 4)

    def test_reject_mixed_or_incomplete_traces(self):
        lines = trace(True)
        pos = next(i for i, line in enumerate(lines) if line.startswith("INPUT_HOLD "))
        for bad in (lines[:pos+1] + lines[pos:], lines[:-9], trace(False),
                    [s.replace("0x2ec035d", "0x2ec0375") for s in lines],
                    [s for s in lines if "msg=0x202" not in s],
                    [s for s in lines if " frame=9 " not in s]):
            with self.assertRaises(ValueError):
                audit(bad, True)
