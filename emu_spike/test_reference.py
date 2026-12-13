"""Tests for the reference run's timeout and save boundaries."""

import time
import json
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
import handlers_ddraw
import input as scripted_input
import instruction_counter
import videomode
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE


class ReferenceRunTests(unittest.TestCase):
    def test_diagnostic_frame_waits_for_requested_mode(self):
        stopped = []
        m = SimpleNamespace(screen_updates=0, stop_after_screen=0,
                            diagnostic_capture_mode=84, mode=66,
                            read_u8=lambda _: m.mode, frame_count=0, max_frames=1,
                            uc=SimpleNamespace(emu_stop=lambda: stopped.append(True)))
        surface = {"caps": handlers_ddraw.DDSCAPS_PRIMARYSURFACE}
        with patch.object(handlers_ddraw, "_dump", side_effect=lambda *args: setattr(m, "frame_count", 1)) as dump:
            handlers_ddraw._maybe_dump(m, surface, "test")
            self.assertFalse(dump.called)
            m.mode = 84
            handlers_ddraw._maybe_dump(m, surface, "test")
            self.assertTrue(dump.called)
        self.assertEqual(stopped, [True])

    def test_diagnostic_frame_waits_for_mode_to_settle(self):
        m = SimpleNamespace(screen_updates=0, stop_after_screen=0,
                            diagnostic_capture_mode=53, diagnostic_capture_after_ms=1000,
                            clock=0, read_u8=lambda _: 53, now_ms=lambda: m.clock,
                            frame_count=0, max_frames=1, uc=SimpleNamespace(emu_stop=lambda: None))
        surface = {"caps": handlers_ddraw.DDSCAPS_PRIMARYSURFACE}
        with patch.object(handlers_ddraw, "_dump", side_effect=lambda *args: setattr(m, "frame_count", 1)) as dump:
            handlers_ddraw._maybe_dump(m, surface, "test")
            m.clock = 999
            handlers_ddraw._maybe_dump(m, surface, "test")
            self.assertFalse(dump.called)
            m.clock = 1000
            handlers_ddraw._maybe_dump(m, surface, "test")
            self.assertTrue(dump.called)

    def test_chained_validation_reads_current_recipe_after_policy_update(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_reload", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            updated = Path(folder) / "reference.py"
            updated.write_text("def validate_results(*args):\n    return 'updated'\n")
            with patch.object(recipe, "__file__", str(updated)):
                self.assertEqual(recipe.current_validation_recipe().validate_results(), "updated")

    def test_chain_child_stops_before_next_update(self):
        stopped = []
        checkpoint = {"updates": 5, "save": "n5"}
        m = SimpleNamespace(chain_checkpoints=[checkpoint], update_count=5,
                            uc=SimpleNamespace(emu_stop=lambda: stopped.append(True)))
        with patch.object(run.os, "fork", return_value=0):
            run.probe_city_update(m, 0x5371a0)
        self.assertEqual(m.update_count, 5)
        self.assertEqual(m.chain_save, checkpoint)
        self.assertEqual(m.stop_reason, "reached 5 city updates")
        self.assertEqual(stopped, [True])

    def test_chain_parent_continues_without_stopping_at_intermediate_checkpoint(self):
        m = SimpleNamespace(chain_checkpoints=[{"updates": 5}, {"updates": 10}],
                            update_count=5, updates_target=0, update_times=[],
                            wall_start=time.time(), now_ms=lambda: 123,
                            log=lambda message: None, uc=SimpleNamespace(emu_stop=lambda: self.fail("stopped")))
        with patch.object(run.os, "fork", return_value=12), patch.object(run.os, "waitpid", return_value=(12, 0)):
            run.probe_city_update(m, 0x5371a0)
        self.assertEqual(m.update_count, 6)
        self.assertEqual(m.chain_checkpoints, [{"updates": 10}])

    def test_chain_serializer_failure_stops_trajectory(self):
        stopped = []
        m = SimpleNamespace(chain_checkpoints=[{"updates": 5}], update_count=5,
                            uc=SimpleNamespace(emu_stop=lambda: stopped.append(True)))
        with patch.object(run.os, "fork", return_value=12), patch.object(run.os, "waitpid", return_value=(12, 256)):
            run.probe_city_update(m, 0x5371a0)
        self.assertEqual(m.update_count, 5)
        self.assertIn("serializer failed", m.stop_reason)
        self.assertEqual(stopped, [True])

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
                    "MARKET_CLOCK_LOG complete=1\nUPDATE 1 wall=0 guest_ms=0\nstop=reached 1 city updates\n")
                expected = path / "fs" / "save" / "zoom" / "n1.sav"
                expected.write_bytes(b"save")
                self.assertEqual(recipe.validate_results(out, [exp])["zoom1_n1"], expected)
                self.assertEqual(recipe.update_clocks(expected), [("1", "0")])
                (path / "run.log").write_text(
                    "CreateFileA(save\\zoom\\source.sav) access=0x80000000\n"
                    "MARKET_CLOCK_LOG complete=1\nstop=reached 1 city updates\n")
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

    def test_reference_validation_rejects_missing_recorded_choices(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_choices", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        exp = {"name": "xiang2_n200", "updates": 200, "player": "test",
               "original": "source.sav", "save": "n200"}
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            run_dir = out / "exp_xiang2_n200"
            save = run_dir / "fs" / "save" / "test" / "n200.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 201, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP xiang2_n200 stop=reached 200 city updates\n")
            (run_dir / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "market-clock log"):
                recipe.validate_results(out, [exp])
            log += "MARKET_CLOCK_LOG complete=1\n"
            (run_dir / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run_dir / "run.log").write_text(log +
                "DIALOG_CHOICE update=102 message=225 record=1 choice=accept-cash-gift\n"
                "DIALOG_CHOICE update=108 message=225 record=0 choice=accept-cash-gift\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

    def test_zoom2_late_notice_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_late_notice", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "zoom2")
            events = json.loads(inputs.read_text())["events"]
            self.assertIn({"mode": 5, "updates": 1632, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 5, "updates": 4437, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 66, "updates": 4896, "stable_ms": 1000,
                           "click": [500, 640], "ui_choice": "proceed-victory"}, events)
            self.assertIn({"mode": 53, "updates": 4896, "stable_ms": 5000,
                           "click": [716, 576], "ui_choice": "start-next-city"}, events)
            exp = {"name": "zoom2_n1632", "updates": 1632, "player": "test",
                   "original": "source.sav", "save": "n1632"}
            run = out / "exp_zoom2_n1632"
            save = run / "fs" / "save" / "test" / "n1632.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 1633, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n" +
                   "MARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP zoom2_n1632 stop=reached 1632 city updates\n" +
                   "DIALOG_CHOICE update=816 message=224 record=0 choice=permit-emissary\n" +
                   "DIALOG_CHOICE update=816 message=225 record=0 choice=accept-cash-gift\n")
            (run / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log +
                "DIALOG_CHOICE update=1632 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

            exp.update(name="zoom2_n4437", updates=4437, save="n4437")
            late = out / "exp_zoom2_n4437"
            late_save = late / "fs" / "save" / "test" / "n4437.sav"
            late_save.parent.mkdir(parents=True)
            late_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 4438, 10)))
            choices = ("DIALOG_CHOICE update=816 message=224 record=0 choice=permit-emissary\n"
                       "DIALOG_CHOICE update=816 message=225 record=0 choice=accept-cash-gift\n"
                       "DIALOG_CHOICE update=1632 message=224 record=0 choice=ok\n")
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom2_n4437 stop=reached 4437 city updates\n" + choices)
            (late / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (late / "run.log").write_text(log +
                "DIALOG_CHOICE update=4437 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], late_save)

            exp.update(name="zoom2_n4896", updates=4896, save="n4896")
            victory = out / "exp_zoom2_n4896"
            victory_save = victory / "fs" / "save" / "test" / "n4896.sav"
            victory_save.parent.mkdir(parents=True)
            victory_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 4897, 10)))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom2_n4896 stop=reached 4896 city updates\n" + choices +
                   "DIALOG_CHOICE update=4437 message=224 record=0 choice=ok\n")
            (victory / "run.log").write_text(log)
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], victory_save)
            (victory / "run.log").write_text(log +
                "UI_CHOICE update=4896 mode=66 choice=proceed-victory\n")
            with self.assertRaisesRegex(RuntimeError, "UI choices"):
                recipe.validate_results(out, [exp])

            exp.update(name="zoom2_n4897", updates=4897, save="n4897")
            continued = out / "exp_zoom2_n4897"
            continued_save = continued / "fs" / "save" / "test" / "n4897.sav"
            continued_save.parent.mkdir(parents=True)
            continued_save.write_bytes(b"save")
            continued_log = log.replace("zoom2_n4896 stop=reached 4896", "zoom2_n4897 stop=reached 4897")
            continued_log += "UI_CHOICE update=4896 mode=66 choice=proceed-victory\n"
            (continued / "run.log").write_text(continued_log)
            with self.assertRaisesRegex(RuntimeError, "UI choices"):
                recipe.validate_results(out, [exp])
            (continued / "run.log").write_text(continued_log +
                "UI_CHOICE update=4896 mode=53 choice=start-next-city\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], continued_save)
            log_path = continued / "run.log"
            with self.assertRaisesRegex(RuntimeError, "incomplete mission-clock"):
                recipe.validate_results(out, [exp], require_mission_clock=True)
            marked_log = "MISSION_CLOCK_LOG complete=1\n" + continued_log
            clock = "MISSION_CLOCK update=4896 address=00535547 value=4294967295\n"
            start = "UI_CHOICE update=4896 mode=53 choice=start-next-city\n"
            for reads in ("", clock * 2, clock.replace("4896", "4895"),
                          clock.replace("4294967295", "4294967296")):
                log_path.write_text(marked_log + reads + start)
                with self.assertRaisesRegex(RuntimeError, "mission-clock"):
                    recipe.validate_results(out, [exp], require_mission_clock=True)
            log_path.write_text(marked_log + clock + start)
            self.assertEqual(recipe.validate_results(out, [exp], require_mission_clock=True)[exp["name"]],
                             continued_save)
            self.assertEqual(recipe.ordered_inputs(log_path)[-2:], [clock.strip(), start.strip()])

    def test_xiang1_late_notice_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_xiang1_notice", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "xiang1")
            self.assertIn({"mode": 5, "updates": 2302, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, json.loads(inputs.read_text())["events"])
            exp = {"name": "xiang1_n2302", "updates": 2302, "player": "test",
                   "original": "source.sav", "save": "n2302"}
            run = out / "exp_xiang1_n2302"
            save = run / "fs" / "save" / "test" / "n2302.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 2303, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\nMARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP xiang1_n2302 stop=reached 2302 city updates\n" +
                   "DIALOG_CHOICE update=77 message=220 record=0 choice=ok\n" +
                   "DIALOG_CHOICE update=638 message=220 record=1 choice=ok\n")
            (run / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log +
                "DIALOG_CHOICE update=2302 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

    def test_xiang3_second_notice_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_xiang3_notice", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "xiang3")
            events = json.loads(inputs.read_text())["events"]
            self.assertIn({"mode": 5, "updates": 1269, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 220,
                           "record": 0}, events)
            exp = {"name": "xiang3_n1269", "updates": 1269, "player": "test",
                   "original": "source.sav", "save": "n1269"}
            run = out / "exp_xiang3_n1269"
            save = run / "fs" / "save" / "test" / "n1269.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 1270, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\nMARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP xiang3_n1269 stop=reached 1269 city updates\n" +
                   "DIALOG_CHOICE update=963 message=220 record=0 choice=ok\n")
            (run / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log +
                "DIALOG_CHOICE update=1269 message=220 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

    def test_zoom3_late_notice_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_zoom3_notice", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "zoom3")
            events = json.loads(inputs.read_text())["events"]
            self.assertIn({"mode": 5, "updates": 3086, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 5, "updates": 4080, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 5, "updates": 6528, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 5, "updates": 9333, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224,
                           "record": 0}, events)
            self.assertIn({"mode": 66, "updates": 9792, "stable_ms": 1000,
                           "click": [500, 640], "ui_choice": "proceed-victory"}, events)
            for label, message in (("permit-emissary", 224), ("accept-cash-gift", 225)):
                self.assertIn({"mode": 5, "updates": 4896, "stable_ms": 1000,
                               "click": [140, 738], "choice": label, "message": message,
                               "record": 0}, events)
            exp = {"name": "zoom3_n3086", "updates": 3086, "player": "test",
                   "original": "source.sav", "save": "n3086"}
            run = out / "exp_zoom3_n3086"
            save = run / "fs" / "save" / "test" / "n3086.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 3087, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\nMARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP zoom3_n3086 stop=reached 3086 city updates\n" +
                   "DIALOG_CHOICE update=24 message=224 record=0 choice=ok\n" +
                   "DIALOG_CHOICE update=816 message=224 record=0 choice=ok\n")
            (run / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log +
                "DIALOG_CHOICE update=3086 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

            exp.update(name="zoom3_n4080", updates=4080, save="n4080")
            later = out / "exp_zoom3_n4080"
            later_save = later / "fs" / "save" / "test" / "n4080.sav"
            later_save.parent.mkdir(parents=True)
            later_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 4081, 10)))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom3_n4080 stop=reached 4080 city updates\n" +
                   "DIALOG_CHOICE update=24 message=224 record=0 choice=ok\n" +
                   "DIALOG_CHOICE update=816 message=224 record=0 choice=ok\n" +
                   "DIALOG_CHOICE update=3086 message=224 record=0 choice=ok\n")
            (later / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (later / "run.log").write_text(log +
                "DIALOG_CHOICE update=4080 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], later_save)

            exp.update(name="zoom3_n4896", updates=4896, save="n4896")
            gift = out / "exp_zoom3_n4896"
            gift_save = gift / "fs" / "save" / "test" / "n4896.sav"
            gift_save.parent.mkdir(parents=True)
            gift_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 4897, 10)))
            choices = ("DIALOG_CHOICE update=24 message=224 record=0 choice=ok\n"
                       "DIALOG_CHOICE update=816 message=224 record=0 choice=ok\n"
                       "DIALOG_CHOICE update=3086 message=224 record=0 choice=ok\n"
                       "DIALOG_CHOICE update=4080 message=224 record=0 choice=ok\n")
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom3_n4896 stop=reached 4896 city updates\n" + choices)
            (gift / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (gift / "run.log").write_text(log +
                "DIALOG_CHOICE update=4896 message=224 record=0 choice=permit-emissary\n"
                "DIALOG_CHOICE update=4896 message=225 record=0 choice=accept-cash-gift\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], gift_save)

            exp.update(name="zoom3_n6528", updates=6528, save="n6528")
            notice = out / "exp_zoom3_n6528"
            notice_save = notice / "fs" / "save" / "test" / "n6528.sav"
            notice_save.parent.mkdir(parents=True)
            notice_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 6529, 10)))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom3_n6528 stop=reached 6528 city updates\n" + choices +
                   "DIALOG_CHOICE update=4896 message=224 record=0 choice=permit-emissary\n"
                   "DIALOG_CHOICE update=4896 message=225 record=0 choice=accept-cash-gift\n")
            (notice / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (notice / "run.log").write_text(log +
                "DIALOG_CHOICE update=6528 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], notice_save)

            exp.update(name="zoom3_n9333", updates=9333, save="n9333")
            final_notice = out / "exp_zoom3_n9333"
            final_save = final_notice / "fs" / "save" / "test" / "n9333.sav"
            final_save.parent.mkdir(parents=True)
            final_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 9334, 10)))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom3_n9333 stop=reached 9333 city updates\n" + choices +
                   "DIALOG_CHOICE update=4896 message=224 record=0 choice=permit-emissary\n"
                   "DIALOG_CHOICE update=4896 message=225 record=0 choice=accept-cash-gift\n"
                   "DIALOG_CHOICE update=6528 message=224 record=0 choice=ok\n")
            (final_notice / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (final_notice / "run.log").write_text(log +
                "DIALOG_CHOICE update=9333 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], final_save)

            exp.update(name="zoom3_n9792", updates=9792, save="n9792")
            victory = out / "exp_zoom3_n9792"
            victory_save = victory / "fs" / "save" / "test" / "n9792.sav"
            victory_save.parent.mkdir(parents=True)
            victory_save.write_bytes(b"save")
            clocks = "".join("UPDATE %d wall=0 guest_ms=0\n" % n
                             for n in [1, 2, 3] + list(range(10, 9793, 10)))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\n"
                   "MARKET_CLOCK_LOG complete=1\n" + clocks +
                   "EXP zoom3_n9792 stop=reached 9792 city updates\n" + choices +
                   "DIALOG_CHOICE update=4896 message=224 record=0 choice=permit-emissary\n"
                   "DIALOG_CHOICE update=4896 message=225 record=0 choice=accept-cash-gift\n"
                   "DIALOG_CHOICE update=6528 message=224 record=0 choice=ok\n"
                   "DIALOG_CHOICE update=9333 message=224 record=0 choice=ok\n")
            (victory / "run.log").write_text(log)
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], victory_save)
            (victory / "run.log").write_text(log +
                "UI_CHOICE update=9792 mode=66 choice=proceed-victory\n")
            with self.assertRaisesRegex(RuntimeError, "UI choices"):
                recipe.validate_results(out, [exp])

    def test_zoom2_4437_notice_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_zoom2_4437", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "zoom2")
            events = json.loads(inputs.read_text())["events"]
            self.assertIn({"mode": 5, "updates": 4437, "stable_ms": 1000,
                           "click": [763, 738], "choice": "ok", "message": 224, "record": 0}, events)
            exp = {"name": "zoom2_n4437", "updates": 4437, "player": "test",
                   "original": "source.sav", "save": "n4437"}
            run = out / "exp_zoom2_n4437"
            save = run / "fs" / "save" / "test" / "n4437.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 4438, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\nMARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP zoom2_n4437 stop=reached 4437 city updates\n" +
                   "DIALOG_CHOICE update=816 message=224 record=0 choice=permit-emissary\n" +
                   "DIALOG_CHOICE update=816 message=225 record=0 choice=accept-cash-gift\n" +
                   "DIALOG_CHOICE update=1632 message=224 record=0 choice=ok\n")
            (run / "run.log").write_text(log)
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log +
                "DIALOG_CHOICE update=4437 message=224 record=0 choice=ok\n")
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

    def test_zoom3_annual_dialog_policy_and_validation(self):
        script = Path(__file__).with_name("scripts") / "reference.py"
        spec = importlib.util.spec_from_file_location("reference_recipe_zoom3_annual", script)
        recipe = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(recipe)
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            inputs = out / "inputs.json"
            inputs.write_text('{"events": []}')
            recipe.add_dialog_policy(inputs, "zoom3")
            events = json.loads(inputs.read_text())["events"]
            self.assertEqual([(x.get("updates"), x.get("choice")) for x in events if x.get("mode") == 5 and x.get("updates", 0) >= 4080],
                             [(4080, "ok"), (4896, "permit-emissary"), (4896, "accept-cash-gift"),
                              (6528, "ok"), (9333, "ok")])
            exp = {"name": "zoom3_n9000", "updates": 9000, "player": "test",
                   "original": "source.sav", "save": "n9000"}
            run = out / "exp_zoom3_n9000"
            save = run / "fs" / "save" / "test" / "n9000.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"save")
            numbers = [1, 2, 3] + list(range(10, 9001, 10))
            log = ("CreateFileA(save\\test\\source.sav) access=0x80000000\nMARKET_CLOCK_LOG complete=1\n" +
                   "".join("UPDATE %d wall=0 guest_ms=0\n" % n for n in numbers) +
                   "EXP zoom3_n9000 stop=reached 9000 city updates\n")
            choices = [(24, 224, "ok"), (816, 224, "ok"), (3086, 224, "ok"),
                       (4080, 224, "ok"), (4896, 224, "permit-emissary"),
                       (4896, 225, "accept-cash-gift"), (6528, 224, "ok")]
            recorded = ["DIALOG_CHOICE update=%d message=%d record=0 choice=%s\n" % x for x in choices]
            (run / "run.log").write_text(log + "".join(recorded[:-1]))
            with self.assertRaisesRegex(RuntimeError, "dialog choices"):
                recipe.validate_results(out, [exp])
            (run / "run.log").write_text(log + "".join(recorded))
            self.assertEqual(recipe.validate_results(out, [exp])[exp["name"]], save)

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
            (saves[0].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=1 guest_ms=42\nMARKET_CLOCK_LOG complete=1\nMARKET_CLOCK update=1 address=00546a45 value=100\n")
            (saves[1].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=2 guest_ms=42\nMARKET_CLOCK_LOG complete=1\nMARKET_CLOCK update=1 address=00546a45 value=101\n")
            with self.assertRaisesRegex(RuntimeError, "market-clock mismatch"):
                recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")
            (saves[0].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=1 guest_ms=42\nDIALOG_CHOICE update=1 message=12 record=3 choice=decline\n")
            (saves[1].parents[3] / "run.log").write_text(
                "UPDATE 1 wall=2 guest_ms=42\nDIALOG_CHOICE update=1 message=12 record=3 choice=accept\n")
            with self.assertRaisesRegex(RuntimeError, "dialog-choice mismatch"):
                recipe.compare_results({"x": saves[0]}, {"x": saves[1]}, "probe")
            clock = "FARM_CLOCK update=1 address=4c3b8c value=100\n"
            click = "INPUT click left at (763,738)\n"
            for first, second in ((clock + click, click + clock),
                                  (click, "INPUT click left at (764,738)\n")):
                (saves[0].parents[3] / "run.log").write_text(first)
                (saves[1].parents[3] / "run.log").write_text(second)
                with self.assertRaisesRegex(RuntimeError, "ordered-input mismatch"):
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

    def test_new_thread_floating_point_state_masks_exceptions(self):
        import struct
        from unicorn.x86_const import (UC_X86_REG_FPCW, UC_X86_REG_FPSW,
                                       UC_X86_REG_FPTAG, UC_X86_REG_MXCSR)
        m = machine.Machine.__new__(machine.Machine)
        m.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        m.uc.mem_map(0x1000, 0x1000)
        for reg, value in ((UC_X86_REG_FPCW, 0), (UC_X86_REG_FPSW, 0x3f),
                           (UC_X86_REG_FPTAG, 0), (UC_X86_REG_MXCSR, 0)):
            m.uc.reg_write(reg, value)
        m._reset_floating_point()
        # Guest FNSTCW, STMXCSR, FLD1, FSTP double; an inherited busy FPU
        # must not change the newly created thread's initial calculation.
        code = bytes.fromhex("d93d00110000 0fae1d04110000 d9e8 dd1d08110000 f4")
        m.uc.mem_write(0x1000, code)
        m.uc.emu_start(0x1000, 0x1000 + len(code))
        control, = struct.unpack("<H", m.uc.mem_read(0x1100, 2))
        mxcsr, = struct.unpack("<I", m.uc.mem_read(0x1104, 4))
        value, = struct.unpack("<d", m.uc.mem_read(0x1108, 8))
        self.assertEqual((control, mxcsr, value), (0x27f, 0x1f80, 1.0))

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

    def test_script_can_hold_a_button_without_changing_prior_click_duration(self):
        for key, hold, mask, down, up in (
                ("click", None, 1, scripted_input.WM_LBUTTONDOWN, scripted_input.WM_LBUTTONUP),
                ("click", 900, 1, scripted_input.WM_LBUTTONDOWN, scripted_input.WM_LBUTTONUP),
                ("rclick", 750, 2, scripted_input.WM_RBUTTONDOWN, scripted_input.WM_RBUTTONUP)):
            with self.subTest(key=key, hold=hold):
                spec = {"screen": 1, key: [40, 50]}
                if hold is not None:
                    spec["hold_ms"] = hold
                script = scripted_input.InputScript(events=[spec])
                messages = []
                m = SimpleNamespace(screen_updates=1, clock=100, read_u8=lambda _: 1,
                                    log=lambda _: None, now_ms=lambda: m.clock)
                with patch.object(script, "_post", side_effect=lambda _, w, f, p: messages.append((w, f, p))):
                    script.poll(m)
                    self.assertEqual([v[0] for v in messages], [scripted_input.WM_MOUSEMOVE, down])
                    self.assertEqual(script.mouse_buttons, mask)
                    m.clock += (hold or 150) - 1
                    script.poll(m)
                    self.assertEqual(len(messages), 2)
                    self.assertEqual(script.mouse_buttons, mask)
                    m.clock += 1
                    script.poll(m)
                    script.poll(m)
                    self.assertEqual(messages[-1], (up, 0, 40 | (50 << 16)))
                    self.assertEqual(len(messages), 3)
                    self.assertEqual(script.mouse_buttons, 0)

    def test_explicit_hold_reports_posting_poll_not_release_deadline(self):
        for key, button, hold in (("click", "left", 850), ("rclick", "right", 150),
                                  ("click", "left", None)):
            with self.subTest(key=key, hold=hold):
                spec = {"screen": 1, key: [861, 748]}
                if hold is not None:
                    spec["hold_ms"] = hold
                script = scripted_input.InputScript(events=[spec])
                logs = []
                m = SimpleNamespace(screen_updates=1, clock=100, update_count=1,
                                    read_u8=lambda _: 1, log=logs.append, now_ms=lambda: m.clock)
                with patch.object(script, "_post"):
                    script.poll(m)
                    due = 100 + (hold or 150)
                    m.clock = due - 1
                    script.poll(m)
                    self.assertNotEqual(script.mouse_buttons, 0)
                    m.clock, m.screen_updates, m.update_count = due + 321, 57, 3
                    script.poll(m)
                    script.poll(m)
                self.assertEqual(script.mouse_buttons, 0)
                self.assertEqual(logs.count("INPUT release %s at (861,748)" % button), 1)
                expected = [] if hold is None else [
                    "INPUT_HOLD %s down_guest_ms=100 release_due_guest_ms=%d" % (button, due),
                    "INPUT_HOLD_RELEASE %s at (861,748) down_guest_ms=100 "
                    "release_due_guest_ms=%d release_guest_ms=%d screen=57 update=3" %
                    (button, due, due + 321)]
                self.assertEqual([line for line in logs if line.startswith("INPUT_HOLD")], expected)

    def test_button_hold_refuses_invalid_or_ambiguous_events(self):
        for spec in ({"hold_ms": 200}, {"click": [1, 2], "hold_ms": True},
                     {"click": [1, 2], "hold_ms": 0}, {"rclick": [1, 2], "hold_ms": 5001},
                     {"click": [1, 2], "rclick": [1, 2], "hold_ms": 200}):
            with self.subTest(spec=spec), self.assertRaisesRegex(ValueError, "exactly one click"):
                scripted_input.InputScript(events=[spec])

    def test_victory_checkpoint_precedes_ui_choice(self):
        calls = []
        script = scripted_input.InputScript(events=[{"mode": 66, "updates": 9792,
                                                    "ui_choice": "proceed-victory"}])
        m = SimpleNamespace(update_count=9792, chain_checkpoints=[{"updates": 9792}],
                            chain_checkpoint=lambda: calls.append("checkpoint"),
                            now_ms=lambda: 100, read_u8=lambda _: 66,
                            log=lambda _: None)
        script.poll(m)
        self.assertEqual(calls, ["checkpoint"])
        self.assertFalse(script.events[0]["done"])

    def test_choice_requires_the_message_and_update_and_is_recorded(self):
        script = scripted_input.InputScript(events=[{"mode": 5, "updates": 102,
                                                    "message": 12, "choice": "decline"}])
        messages = []
        m = SimpleNamespace(screen_updates=100, update_count=101, message=12,
                            now_ms=lambda: 100, log=messages.append,
                            read_u8=lambda addr: 5)
        m.read_u32 = lambda addr: m.message if addr == 0x10BF504 else 3
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.update_count, m.message = 102, 13
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.message = 12
        script.poll(m)
        self.assertTrue(script.events[0]["done"])
        self.assertFalse(any(line.startswith("DIALOG_CHOICE ") for line in messages))
        m.message = 13
        script.poll(m)
        self.assertIn("DIALOG_CHOICE update=102 message=12 record=3 choice=decline", messages)

    def test_open_dialog_is_logged_once_without_a_choice(self):
        log = []
        m = SimpleNamespace(screen_updates=1, update_count=1631, message=12,
                            now_ms=lambda: 100, log=log.append, read_u8=lambda _: 5)
        m.read_u32 = lambda addr: m.message if addr == 0x10BF504 else 3
        script = scripted_input.InputScript(events=[])
        script.poll(m)
        script.poll(m)
        m.message = 13
        script.poll(m)
        self.assertEqual([line for line in log if line.startswith("UI_MODE ")],
                         ["UI_MODE update=1631 mode=5"])
        self.assertEqual([line for line in log if line.startswith("DIALOG_OPEN ")], [
            "DIALOG_OPEN update=1631 message=12 record=3",
            "DIALOG_OPEN update=1631 message=13 record=3"])

    def test_ui_choice_is_logged_after_its_mode_changes(self):
        log = []
        m = SimpleNamespace(screen_updates=1, update_count=4896, mode=66, clock=0,
                            now_ms=lambda: m.clock, log=log.append,
                            read_u8=lambda _: m.mode, read_u32=lambda _: 0)
        script = scripted_input.InputScript(events=[{"mode": 66, "updates": 4896,
            "stable_ms": 1000, "ui_choice": "proceed-victory"}])
        script.poll(m)
        m.clock = 1000
        script.poll(m)
        self.assertTrue(script.events[0]["done"])
        self.assertFalse(any(line.startswith("UI_CHOICE ") for line in log))
        m.mode = 1
        script.poll(m)
        self.assertIn("UI_CHOICE update=4896 mode=66 choice=proceed-victory", log)

    def test_unknown_dialog_waits_at_fixed_clock_for_appended_policy(self):
        log = []
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "input.json"
            path.write_text('{"events": []}')
            m = SimpleNamespace(screen_updates=1, update_count=4896, fixed_clock=True,
                                now_ms=lambda: 12345, log=log.append,
                                read_u8=lambda _: 5,
                                read_u32=lambda addr: 224 if addr == 0x10BF504 else 0)
            script = scripted_input.InputScript(str(path), wait_unknown_dialog=True)
            event = {"mode": 5, "updates": 4896, "message": 224, "record": 0,
                     "choice": "permit-emissary"}
            def publish_policy(_seconds):
                path.write_text(json.dumps({"events": [event]}))
            with patch.object(scripted_input.time, "sleep", side_effect=publish_policy):
                script.poll(m)
            self.assertTrue(script.events[0]["done"])
            self.assertIn("DIALOG_POLICY_WAIT update=4896 message=224 record=0", log)
            self.assertTrue(any(line.startswith(
                "DIALOG_POLICY_RESUME update=4896 message=224 record=0 policy_sha256=")
                for line in log))
            self.assertTrue(any("INPUT fire at t=12345ms" in line for line in log))

    def test_unknown_dialog_wait_requires_fixed_clock(self):
        script = scripted_input.InputScript(events=[], wait_unknown_dialog=True)
        m = SimpleNamespace(screen_updates=1, update_count=1, fixed_clock=False,
                            now_ms=lambda: 0, log=lambda _: None,
                            read_u8=lambda _: 5, read_u32=lambda _: 0)
        with self.assertRaisesRegex(ValueError, "fixed clock"):
            script.poll(m)

    def test_unknown_victory_panel_waits_for_appended_ui_choice(self):
        log = []
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "input.json"
            path.write_text('{"events": []}')
            m = SimpleNamespace(screen_updates=1, update_count=4896, fixed_clock=True,
                                now_ms=lambda: 12345, log=log.append,
                                read_u8=lambda _: 66, read_u32=lambda _: 0)
            script = scripted_input.InputScript(str(path), wait_unknown_dialog=True)
            event = {"mode": 66, "updates": 4896, "ui_choice": "proceed-victory"}
            def publish_policy(_seconds):
                path.write_text(json.dumps({"events": [event]}))
            with patch.object(scripted_input.time, "sleep", side_effect=publish_policy):
                script.poll(m)
            self.assertTrue(script.events[0]["done"])
            self.assertIn("UI_POLICY_WAIT update=4896 mode=66", log)
            self.assertTrue(any(line.startswith(
                "UI_POLICY_RESUME update=4896 mode=66 policy_sha256=") for line in log))

    def test_unknown_dialog_rejects_changes_to_existing_policy(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "input.json"
            path.write_text(json.dumps({"events": [{"mode": 5, "message": 1,
                                                     "choice": "ok"}]}))
            m = SimpleNamespace(screen_updates=1, update_count=1, fixed_clock=True,
                                now_ms=lambda: 0, log=lambda _: None,
                                read_u8=lambda _: 5, read_u32=lambda _: 2)
            script = scripted_input.InputScript(str(path), wait_unknown_dialog=True)
            def replace_policy(_seconds):
                path.write_text(json.dumps({"events": [{"mode": 5, "message": 2,
                                                         "choice": "ok"}]}))
            with patch.object(scripted_input.time, "sleep", side_effect=replace_policy):
                with self.assertRaisesRegex(ValueError, "append events"):
                    script.poll(m)

    def test_choice_waits_for_current_dialog_to_settle(self):
        script = scripted_input.InputScript(events=[{"mode": 5, "choice": "accept",
                                                    "stable_ms": 1000}])
        m = SimpleNamespace(screen_updates=1, update_count=102, message=12, clock=0,
                            now_ms=lambda: m.clock, log=lambda _: None,
                            read_u8=lambda _: 5)
        m.read_u32 = lambda addr: m.message if addr == 0x10BF504 else 3
        script.poll(m)
        m.clock = 999
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.clock, m.message = 1000, 13
        script.poll(m)
        m.clock = 1999
        script.poll(m)
        self.assertFalse(script.events[0]["done"])
        m.clock = 2000
        script.poll(m)
        self.assertTrue(script.events[0]["done"])

    def test_two_decisions_wait_for_distinct_active_dialogs(self):
        events = [{"mode": 5, "updates": 816, "stable_ms": 1000, "choice": label}
                  for label in ("permit-emissary", "accept-cash-gift")]
        script = scripted_input.InputScript(events=events)
        log = []
        m = SimpleNamespace(screen_updates=1, update_count=816, message=1, clock=0,
                            now_ms=lambda: m.clock, log=log.append, read_u8=lambda _: 5)
        m.read_u32 = lambda addr: m.message if addr == 0x10BF504 else 3
        script.poll(m)
        m.clock = 1000
        script.poll(m)
        self.assertTrue(script.events[0]["done"])
        self.assertFalse(script.events[1]["done"])
        m.message, m.clock = 2, 1100
        script.poll(m)
        self.assertFalse(script.events[1]["done"])
        m.clock = 2100
        script.poll(m)
        self.assertTrue(script.events[1]["done"])
        self.assertEqual(sum(line.startswith("DIALOG_CHOICE ") for line in log), 1)


if __name__ == "__main__":
    unittest.main()
