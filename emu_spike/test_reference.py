"""Tests for the reference run's timeout and save boundaries."""

import time
import unittest
from types import SimpleNamespace
from unittest.mock import patch

import machine
import run
import handlers_kernel32
import input as scripted_input


class ReferenceRunTests(unittest.TestCase):
    def test_watchdog_does_not_stop_later_guest_calls(self):
        m = machine.Machine.__new__(machine.Machine)
        m.bench_count = 0
        m.chunk_size = 1
        m.deadline = time.time() + 0.1
        m._watchdog_fired = False
        m.stop_reason = None
        m.sample = False
        m.instr = m.chunks = 0
        m.calls = []
        m.log = lambda *args: None
        m.get_reg = lambda reg: 0
        m.threads = [SimpleNamespace(done=False, blocked=False, ctx=None,
                                     deferred=[], last_eip=0)]

        class CPU:
            stop_calls = 0

            def context_restore(self, ctx):
                pass

            def context_save(self):
                return None

            def emu_start(self, *args, **kwargs):
                m.stop_reason = "target reached"

            def emu_stop(self):
                self.stop_calls += 1

        m.uc = CPU()
        m._run_loop()
        time.sleep(0.15)
        self.assertEqual(m.uc.stop_calls, 0)
        self.assertIsNone(m.deadline)

    def test_save_is_refused_when_update_target_was_not_reached(self):
        m = SimpleNamespace(updates_target=100, stop_reason="wall clock limit")
        with patch.object(run, "trigger_save") as save:
            self.assertFalse(run.save_after_target(m, "ref", lambda msg: None))
            save.assert_not_called()
        m.stop_reason = "reached 100 city updates"
        with patch.object(run, "trigger_save", return_value=True) as save:
            self.assertTrue(run.save_after_target(m, "ref", lambda msg: None))
            save.assert_called_once()

    def test_redirected_file_time_uses_guest_clock_metadata(self):
        m = SimpleNamespace(fixed_clock=True, virtual_file_times={"output": 42})
        stat = SimpleNamespace(st_mtime=123456789)
        self.assertEqual(handlers_kernel32._file_time(m, "output", stat), 42)
        # Input-file timestamps are stable properties of the supplied data.
        self.assertEqual(handlers_kernel32._file_time(m, "input", stat),
                         int((stat.st_mtime + 11644473600) * 10000000))

    def test_script_waits_for_message_mode_and_screen(self):
        script = scripted_input.InputScript(events=[{"screen": 80, "mode": 5}])
        m = SimpleNamespace(screen_updates=79, mode=5, now_ms=lambda: 100,
                            log=lambda msg: None)
        m.read_u8 = lambda addr: m.mode
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.screen_updates, m.mode = 80, 1
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.mode = 5
        script.poll(m)
        self.assertTrue(script.events[0]["done"])


if __name__ == "__main__":
    unittest.main()
