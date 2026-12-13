"""Original-reference diagnostic capture never needs to know popup modes."""

import unittest
from types import SimpleNamespace
from unittest.mock import patch

import handlers_ddraw as ddraw
from run import validate_fork_start


class DiagnosticCaptureTimeTests(unittest.TestCase):
    def test_required_parent_present_count_is_not_optional_after_a_timeout(self):
        with self.assertRaisesRegex(RuntimeError, "0/60.*wall clock limit"):
            validate_fork_start(0, 60, "wall clock limit")
        with self.assertRaisesRegex(RuntimeError, "59/60"):
            validate_fork_start(59, 60, None)
        validate_fork_start(60, 60, "screen target 60")
        validate_fork_start(10, 0, "wall clock limit")

    def test_absolute_gate_does_not_consume_budget_and_allows_new_mode(self):
        dumped = []
        m = SimpleNamespace(clock=0, mode=1, screen_updates=0, frame_count=0,
                            max_frames=2, diagnostic_capture_at_or_after_ms=1000,
                            now_ms=lambda: m.clock, read_u8=lambda _: m.mode)
        surface = {"caps": ddraw.DDSCAPS_PRIMARYSURFACE}

        def record(_, __, why):
            dumped.append((m.clock, m.mode, m.screen_updates, why))
            m.frame_count += 1

        with patch.object(ddraw, "_dump", side_effect=record):
            ddraw._maybe_dump(m, surface, "city")
            m.clock, m.mode = 999, 42
            ddraw._maybe_dump(m, surface, "before")
            self.assertEqual(dumped, [])
            self.assertEqual(m.frame_count, 0)
            m.clock = 1000
            ddraw._maybe_dump(m, surface, "popup")
        self.assertEqual(dumped, [(1000, 42, 3, "popup")])

    def test_absolute_gate_still_requires_requested_mode(self):
        m = SimpleNamespace(screen_updates=0, frame_count=0, max_frames=2,
                            diagnostic_capture_at_or_after_ms=1000,
                            diagnostic_capture_mode=1,
                            now_ms=lambda: 1500, read_u8=lambda _: 42)
        with patch.object(ddraw, "_dump") as dump:
            ddraw._maybe_dump(m, {"caps": ddraw.DDSCAPS_PRIMARYSURFACE}, "wrong mode")
            dump.assert_not_called()
