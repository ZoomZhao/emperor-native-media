"""Tests for the reference run's timeout and save boundaries."""

import time
import tempfile
import unittest
import subprocess
import sys
import importlib.util
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import machine
import run
import handlers_kernel32
import input as scripted_input
import instruction_counter
import videomode
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE


class ReferenceRunTests(unittest.TestCase):
    def test_reference_validation_accepts_per_save_parent_output(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        exp = {"name": "zoom1_n1", "updates": 1, "player": "zoom",
               "original": "source.sav", "save": "n1"}
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder)
            for nested in (False, True):
                out = base / ("nested" if nested else "flat")
                parent = out / "zoom1" if nested else out
                path = parent / "exp_zoom1_n1"
                (path / "fs" / "save" / "zoom").mkdir(parents=True)
                (path / "run.log").write_text(
                    "CreateFileA(save\\zoom\\source.sav) access=0x80000000\n"
                    "UPDATE 1 wall=0 guest_ms=0\nstop=reached 1 city updates\n")
                expected = path / "fs" / "save" / "zoom" / "n1.sav"
                expected.write_bytes(b"save")
                self.assertEqual(recipe.validate_results(out, [exp])["zoom1_n1"], expected)
                self.assertEqual(recipe.update_clocks(expected), [("1", "0")])
                (path / "run.log").write_text(
                    "CreateFileA(save\\zoom\\source.sav) access=0x80000000\n"
                    "stop=reached 1 city updates\n")
                with self.assertRaisesRegex(RuntimeError, "update clocks"):
                    recipe.validate_results(out, [exp])

    def test_reference_recipe_rejects_a_different_executable(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            exe = root / "wrong.exe"
            exe.write_bytes(b"not the documented executable")
            out = root / "out"
            script = Path(__file__).with_name("scripts") / "reference.py"
            result = subprocess.run([sys.executable, str(script), "--exe", str(exe),
                                     "--data-root", str(root), "--out", str(out)],
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("SHA-256 mismatch", result.stderr)
            self.assertFalse(out.exists())

    def test_reference_comparison_checks_guest_time_as_well_as_bytes(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_compare", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            saves = []
            for name, wall in (("first", 1), ("second", 2)):
                exp = Path(folder) / name / "exp_zoom1_n1"
                path = exp / "fs" / "save" / "zoom" / "n1.sav"
                path.parent.mkdir(parents=True)
                path.write_bytes(b"same")
                (exp / "run.log").write_text("UPDATE 1 wall=%d guest_ms=42\n" % wall)
                saves.append(path)
            recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")
            (saves[1].parents[3] / "run.log").write_text("UPDATE 1 wall=2 guest_ms=43\n")
            with self.assertRaisesRegex(RuntimeError, "update-clock mismatch"):
                recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")
            (saves[0].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=1 guest_ms=42\nFARM_CLOCK update=1 address=4c3b8c value=100\n")
            (saves[1].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=2 guest_ms=42\nFARM_CLOCK update=1 address=4c3b8c value=101\n")
            with self.assertRaisesRegex(RuntimeError, "farmer-clock mismatch"):
                recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")
            saves[1].write_bytes(b"different")
            with self.assertRaisesRegex(RuntimeError, "SAV mismatch"):
                recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")

    def test_native_display_constants_need_no_write(self):
        for native in (True, False):
            memory = {addr: (new if native else old)
                      for addr, old, new in videomode.MODE3_PATCHES}
            writes = []
            m = SimpleNamespace(read=lambda addr, size: memory[addr],
                                write=lambda addr, data: writes.append((addr, data)),
                                log=lambda msg: None)
            self.assertTrue(videomode.force_native_1024(m))
            self.assertTrue(m.native_1024)
            self.assertEqual(len(writes), 0 if native else 4)

    def test_instruction_counter_tracks_early_stop_with_probe(self):
        counts = []
        with tempfile.TemporaryDirectory() as folder:
            for probe in (False, True):
                cpu = Uc(UC_ARCH_X86, UC_MODE_32)
                cpu.mem_map(0x1000, 0x1000)
                cpu.mem_write(0x1000, b"\x90" * 16)
                counter = instruction_counter.InstructionCounter(cpu, folder)
                if probe:
                    cpu.hook_add(UC_HOOK_CODE, lambda *args: None, None, 0x1001, 0x1001)
                cpu.hook_add(UC_HOOK_CODE, lambda uc, *args: uc.emu_stop(),
                             None, 0x1003, 0x1003)
                cpu.emu_start(0x1000, 0x1010, count=100)
                counts.append(counter.value.value)
        self.assertEqual(counts, [4, 4])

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

    def test_fixed_file_times_do_not_depend_on_host_mtime(self):
        m = SimpleNamespace(fixed_clock=True, epoch=946684800,
                            virtual_file_times={"output": 42})
        stat = SimpleNamespace(st_mtime=123456789)
        self.assertEqual(handlers_kernel32._file_time(m, "output", stat), 42)
        first = handlers_kernel32._file_time(m, "input", stat)
        stat.st_mtime += 86400
        self.assertEqual(handlers_kernel32._file_time(m, "input", stat), first)
        self.assertEqual(first, (m.epoch + 11644473600) * 10000000)
        m.fixed_clock = False
        self.assertEqual(handlers_kernel32._file_time(m, "input", stat),
                         int((stat.st_mtime + 11644473600) * 10000000))

    def test_fixed_find_order_is_independent_of_host_enumeration(self):
        def enumerate_names(names):
            m = SimpleNamespace(fixed_clock=True, data_root="root", handles={},
                                finds={}, next_handle=4, read_cstr=lambda _: "*.sav",
                                log=lambda _: None)
            with patch.object(handlers_kernel32.hostfs, "resolve_ci", return_value="root"), \
                 patch.object(handlers_kernel32.os.path, "isdir", return_value=True), \
                 patch.object(handlers_kernel32.os, "listdir", return_value=names), \
                 patch.object(handlers_kernel32, "_fill_find"):
                handle = handlers_kernel32.FindFirstFileA(m, [0, 0])
            return m.handles[handle]["names"]

        names = ["z.sav", "A.sav", "b.sav"]
        self.assertEqual(enumerate_names(names), ["A.sav", "b.sav", "z.sav"])
        self.assertEqual(enumerate_names(list(reversed(names))), enumerate_names(names))

    def test_find_filter_hides_unlisted_saves(self):
        m = SimpleNamespace(fixed_clock=True, data_root="root", handles={}, finds={},
                            next_handle=4, read_cstr=lambda _: r"save\zoom\*.sav",
                            find_filter={"save/zoom/*.sav": {"wanted.sav"}},
                            log=lambda _: None)
        with patch.object(handlers_kernel32.hostfs, "resolve_ci", return_value="root"), \
             patch.object(handlers_kernel32.os.path, "isdir", return_value=True), \
             patch.object(handlers_kernel32.os, "listdir", return_value=["other.sav", "wanted.sav"]), \
             patch.object(handlers_kernel32, "_fill_find"):
            handle = handlers_kernel32.FindFirstFileA(m, [0, 0])
        self.assertEqual(m.handles[handle]["names"], ["wanted.sav"])

    def test_unlisted_wildcard_is_empty_or_refused(self):
        m = SimpleNamespace(fixed_clock=True, read_cstr=lambda _: r"unknown\*.sav",
                            find_filter={"save/zoom/*.sav": {"wanted.sav"}},
                            strict_find_filter=False, last_error=0, log=lambda _: None)
        self.assertEqual(handlers_kernel32.FindFirstFileA(m, [0, 0]), 0xFFFFFFFF)
        self.assertEqual(m.last_error, 2)
        m.strict_find_filter = True
        with self.assertRaises(machine.StopRun):
            handlers_kernel32.FindFirstFileA(m, [0, 0])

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
