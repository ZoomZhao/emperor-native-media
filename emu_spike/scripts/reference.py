#!/usr/bin/env python3
"""Generate original-game fidelity references and optionally check reproducibility.

Example from the repository root (use the legally owned executable):
  .local/emu-venv/bin/python emu_spike/scripts/reference.py \\
    --exe /path/to/Emperor.exe --data-root ./GameData --out .local/refs/run --check

The check runs the same manifest twice normally, once with the no-op 0x469580
probe, and once under CPU load, then compares every output SAV byte for byte.
Each save uses one fork parent per pass, with up to six parents running in
parallel. With --chained, each parent follows one trajectory and forks a
serializer at every requested checkpoint. An unknown mode-5 dialog or mode-66
victory panel pauses the fixed-clock guest inside its input hook until a
committed policy event is appended to that save's generated script;
--no-dialog-policy disables this.
The executable must match the
documented DATA1024 SHA-256; the script records its hash and invocation under
--out. Outputs and generated input
scripts are placed only under --out. The find filter pins the corpus save list
and campaign entries; extend it deliberately if the supplied data differs.
"""

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "emu_spike" / "scripts"
EXPECTED_EXE_SHA256 = "0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658"
SAVES = (
    ("zoom1", 0, 0, "zoom", "历史战役自动保存_1.sav"),
    ("zoom2", 0, 1, "zoom", "历史战役自动存档_2.sav"),
    ("zoom3", 0, 2, "zoom", "载入旧存档自动保存.sav"),
    ("xiang1", 1, 0, "项羽", ".sav"),
    ("xiang2", 1, 1, "项羽", "历史战役自动保存_1.sav"),
    ("xiang3", 1, 2, "项羽", "历史战役自动存档_2.sav"),
)
# New bisection points can be added with --updates as scoring reveals them.
STAGES = json.loads((SCRIPTS / "reference_experiments.json").read_text(encoding="utf-8"))


def add_dialog_policy(script, save):
    """Add fixed inputs for the observed corpus dialogs.

    HYPOTHESIS(dialog-choice-policy): accept cash gifts and admit the visiting
    emissary to avoid the adverse response described by the game text; OK
    notices are acknowledged. Compare the choices with a Windows playthrough.
    The minimum update and active mode constrain these known corpus events;
    the run log also records the guest message index and message record.
    """
    data = json.loads(script.read_text(encoding="utf-8"))
    # The template's generic OK click can otherwise land on a choice dialog.
    data["events"] = [event for event in data["events"] if event.get("mode") != 5]
    def choice(update, label, x, message=None, record=None):
        event = {"mode": 5, "updates": update, "stable_ms": 1000,
                 "click": [x, 738], "choice": label}
        if message is not None:
            event["message"] = message
        if record is not None:
            event["record"] = record
        return event
    if save in ("xiang1", "zoom3"):
        data["events"].append({"screen": 80, "mode": 5, "stable_ms": 1000,
                               "click": [763, 738], "choice": "ok"})
    later = {
        # The staffed Qin construction reference opens a notice when house 63 ignites.
        "qinthreshold": [(1805, "ok", 763, 220, 0)],
        "qinfirereload": [(5, "ok", 763, 220, 0)],
        # HYPOTHESIS(dialog-choice-policy): acknowledge the late notice;
        # verify its callback effects on the restarted reference.
        "xiang1": [(638, "ok", 763), (2302, "ok", 763, 224, 0)],
        "xiang2": [(102, "accept-cash-gift", 140, 225, 1),
                   (108, "accept-cash-gift", 140, 225, 0)],
        # The original pauses at 963; the reloaded N=800 checkpoint encounters
        # message 220, slot 0 after 163 more updates.
        # HYPOTHESIS(dialog-choice-policy): acknowledge the later message-220
        # notice as well; verify the callback's game-state effects.
        "xiang3": [(960, "ok", 763, 220, 0), (1269, "ok", 763, 220, 0)],
        # HYPOTHESIS(dialog-choice-policy): the N=1632 message follows a
        # REQUEST update, like the observed zoom3 message-224 OK notice.
        "zoom2": [(816, "permit-emissary", 140), (816, "accept-cash-gift", 140, 225),
                  (1632, "ok", 763, 224, 0),
                  # HYPOTHESIS(dialog-choice-policy): CITY_STATUS_CHANGE
                  # immediately precedes this message; acknowledge as a notice.
                  (4437, "ok", 763, 224, 0)],
        # HYPOTHESIS(dialog-choice-policy): acknowledge the later message-224
        # notice like the earlier zoom3 notice; verify its callback effects.
        "zoom3": [(816, "ok", 763), (3086, "ok", 763, 224, 0),
                  # HYPOTHESIS(dialog-choice-policy): this REQUEST state
                  # matches the observed zoom2 acknowledgment notice.
                  (4080, "ok", 763, 224, 0),
                  # HYPOTHESIS(dialog-choice-policy): GIFT state 0/counter 9
                  # matches the zoom2 emissary and cash-gift sequence.
                  (4896, "permit-emissary", 140, 224, 0),
                  (4896, "accept-cash-gift", 140, 225, 0),
                  # HYPOTHESIS(dialog-choice-policy): REQUEST state 1/counter 1
                  # matches the observed zoom2 N=1632 acknowledgment.
                  (6528, "ok", 763, 224, 0),
                  # HYPOTHESIS(dialog-choice-policy): CITY_STATUS_CHANGE
                  # matches the observed zoom2 N=4437 acknowledgment.
                  (9333, "ok", 763, 224, 0)],
    }
    data["events"].extend(choice(*event) for event in later.get(save, ()))
    if save in ("zoom2", "zoom3"):
        # HYPOTHESIS(victory-proceed): the mode-66 victory panel offers Proceed;
        # verify its effect and subsequent city updates in the original.
        data["events"].append({"mode": 66, "updates": 4896 if save == "zoom2" else 9792, "stable_ms": 1000,
                               "click": [500, 640], "ui_choice": "proceed-victory"})
    if save == "zoom2":
        # HYPOTHESIS(dialog-choice-policy): proceed into the next campaign
        # city. A loaded N=4000 probe advanced city updates after this choice.
        data["events"].append({"mode": 53, "updates": 4896, "stable_ms": 5000,
                               "click": [716, 576], "ui_choice": "start-next-city"})
    script.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def validate_results(out, experiments, check_dialogs=True, require_mission_clock=False):
    sys.path.insert(0, str(ROOT / "emu_spike"))
    import hostfs
    outputs = {}
    for exp in experiments:
        folder = out / ("exp_" + exp["name"])
        if not folder.is_dir():
            folder = out / exp["name"].rsplit("_n", 1)[0] / ("exp_" + exp["name"])
        log = (folder / "run.log").read_text(encoding="utf-8", errors="replace")
        target = "stop=reached %d city updates" % exp["updates"]
        if target not in log:
            raise RuntimeError("%s did not reach its update target" % exp["name"])
        if log.splitlines().count("MARKET_CLOCK_LOG complete=1") != 1:
            raise RuntimeError("%s has an incomplete market-clock log" % exp["name"])
        mission_lines = [line for line in log.splitlines() if line.startswith("MISSION_CLOCK")]
        if mission_lines or require_mission_clock:
            if mission_lines[:1] != ["MISSION_CLOCK_LOG complete=1"]:
                raise RuntimeError("%s has an incomplete mission-clock log" % exp["name"])
            mission_updates = []
            for line in mission_lines[1:]:
                read = re.fullmatch(r"MISSION_CLOCK update=(\d+) address=00535547 value=(\d+)", line)
                if not read or int(read[2]) > 0xffffffff or not 1 <= int(read[1]) <= exp["updates"]:
                    raise RuntimeError("%s has an invalid mission-clock read" % exp["name"])
                mission_updates.append(int(read[1]))
            if check_dialogs:
                starts = re.findall(r"^UI_CHOICE update=(\d+) mode=53 choice=start-next-city$", log, re.M)
                if mission_updates != list(map(int, starts)):
                    raise RuntimeError("%s mission-clock reads do not match next-city choices" % exp["name"])
        clocks = re.findall(r"^UPDATE (\d+) wall=[\d.]+ guest_ms=(\d+)$", log, re.M)
        expected_clocks = [n for n in range(1, exp["updates"] + 1) if n <= 3 or n % 10 == 0]
        if [int(number) for number, _ in clocks] != expected_clocks:
            raise RuntimeError("%s has missing or out-of-order update clocks" % exp["name"])
        before_update = log.split("UPDATE 1 ", 1)[0]
        read_paths = []
        for match in re.finditer(r"CreateFileA\((.*?)\) access=0x80000000", before_update):
            name = hostfs.decode_win(match.group(1)).replace("\\", "/")
            if name.lower().endswith(".sav"):
                read_paths.append(name)
        expected = "save/%s/%s" % (exp["player"], exp["original"])
        if not read_paths or read_paths[-1].casefold() != expected.casefold():
            raise RuntimeError("%s loaded %r, expected %r" % (
                exp["name"], read_paths[-1] if read_paths else None, expected))
        path = folder / "fs" / "save" / exp["player"] / (exp["save"] + ".sav")
        if not path.is_file():
            raise RuntimeError("missing output SAV: %s" % path)
        save = exp["name"].rsplit("_n", 1)[0]
        if check_dialogs and (exp["updates"] >= 200 or save == "qinfirereload"):
            expected = {
                "qinthreshold": ["ok"] if exp["updates"] >= 1805 else [],
                "qinfirereload": ["ok"] if exp["updates"] >= 5 else [],
                "xiang1": (["ok"] + (["ok"] if exp["updates"] >= 638 else []) +
                           (["ok"] if exp["updates"] >= 2302 else [])),
                "xiang2": ["accept-cash-gift", "accept-cash-gift"],
                "xiang3": ((["ok"] if exp["updates"] >= 963 else []) +
                           (["ok"] if exp["updates"] >= 1269 else [])),
                "zoom2": ((["permit-emissary", "accept-cash-gift"]
                           if exp["updates"] >= 816 else []) +
                          (["ok"] if exp["updates"] >= 1632 else []) +
                          (["ok"] if exp["updates"] >= 4437 else [])),
                "zoom3": (["ok"] + (["ok"] if exp["updates"] >= 816 else []) +
                          (["ok"] if exp["updates"] >= 3086 else []) +
                          (["ok"] if exp["updates"] >= 4080 else []) +
                          (["permit-emissary", "accept-cash-gift"]
                           if exp["updates"] >= 4896 else []) +
                          (["ok"] if exp["updates"] >= 6528 else []) +
                          (["ok"] if exp["updates"] >= 9333 else [])),
            }.get(save, [])
            observed = re.findall(r"^DIALOG_CHOICE .* choice=(\S+)$", log, re.M)
            if observed != expected:
                raise RuntimeError("%s dialog choices %r, expected %r" % (
                    exp["name"], observed, expected))
            identities = re.findall(
                r"^DIALOG_CHOICE update=(\d+) message=(\d+) record=(\d+) choice=(\S+)$",
                log, re.M)
            signatures = {
                "qinthreshold": [("1805", "220", "0", "ok")] if exp["updates"] >= 1805 else [],
                "qinfirereload": [("5", "220", "0", "ok")] if exp["updates"] >= 5 else [],
                "xiang1": ([("77", "220", "0", "ok")] +
                           ([("638", "220", "1", "ok")]
                            if exp["updates"] >= 638 else []) +
                           ([("2302", "224", "0", "ok")]
                            if exp["updates"] >= 2302 else [])),
                "xiang2": [("102", "225", "1", "accept-cash-gift"),
                           ("108", "225", "0", "accept-cash-gift")],
                "xiang3": (([("963", "220", "0", "ok")]
                            if exp["updates"] >= 963 else []) +
                           ([("1269", "220", "0", "ok")]
                            if exp["updates"] >= 1269 else [])),
                "zoom2": (([("816", "224", "0", "permit-emissary"),
                            ("816", "225", "0", "accept-cash-gift")]
                           if exp["updates"] >= 816 else []) +
                          ([("1632", "224", "0", "ok")]
                           if exp["updates"] >= 1632 else []) +
                          ([("4437", "224", "0", "ok")]
                           if exp["updates"] >= 4437 else [])),
                "zoom3": ([("24", "224", "0", "ok")] +
                          ([("816", "224", "0", "ok")]
                           if exp["updates"] >= 816 else []) +
                          ([("3086", "224", "0", "ok")]
                           if exp["updates"] >= 3086 else []) +
                          ([("4080", "224", "0", "ok")]
                           if exp["updates"] >= 4080 else []) +
                          ([("4896", "224", "0", "permit-emissary"),
                            ("4896", "225", "0", "accept-cash-gift")]
                           if exp["updates"] >= 4896 else []) +
                          ([("6528", "224", "0", "ok")]
                           if exp["updates"] >= 6528 else []) +
                          ([("9333", "224", "0", "ok")]
                           if exp["updates"] >= 9333 else [])),
            }.get(save, [])
            if identities[:len(signatures)] != signatures:
                raise RuntimeError("%s unexpected dialog identity %r" % (exp["name"], identities))
            ui_choices = re.findall(r"^UI_CHOICE .+$", log, re.M)
            victory_update = {"zoom2": 4896, "zoom3": 9792}.get(save)
            # A checkpoint at the victory update is saved on the panel before
            # its choice; later checkpoints include the choice in their prefix.
            expected_ui = (["UI_CHOICE update=%d mode=66 choice=proceed-victory" % victory_update]
                           if victory_update and exp["updates"] > victory_update else [])
            if save == "zoom2" and exp["updates"] > 4896:
                expected_ui.append("UI_CHOICE update=4896 mode=53 choice=start-next-city")
            if ui_choices != expected_ui:
                raise RuntimeError("%s unexpected UI choices %r" % (exp["name"], ui_choices))
        outputs[exp["name"]] = path
    return outputs


def update_clocks(save_path):
    log = (save_path.parents[3] / "run.log").read_text(encoding="utf-8", errors="replace")
    return re.findall(r"^UPDATE (\d+) wall=[\d.]+ guest_ms=(\d+)$", log, re.M)


def farmer_clocks(save_path):
    log = (save_path.parents[3] / "run.log").read_text(encoding="utf-8", errors="replace")
    return re.findall(r"^FARM_CLOCK update=\d+ address=[0-9a-f]+ value=\d+$", log, re.M)


def market_clocks(save_path):
    log = (save_path.parents[3] / "run.log").read_text(encoding="utf-8", errors="replace")
    return re.findall(r"^MARKET_CLOCK(?:_LOG complete=1| update=\d+ address=[0-9a-f]+ value=\d+)$", log, re.M)


def dialog_choices(save_path):
    log = (save_path.parents[3] / "run.log").read_text(encoding="utf-8", errors="replace")
    return re.findall(r"^DIALOG_CHOICE .+$", log, re.M)


def ui_choices(save_path):
    log = (save_path.parents[3] / "run.log").read_text(encoding="utf-8", errors="replace")
    return re.findall(r"^UI_CHOICE .+$", log, re.M)


def ordered_inputs(log_path):
    prefixes = ("INPUT fire ", "INPUT click ", "INPUT release ", "FARM_CLOCK ",
                "MARKET_CLOCK ", "MISSION_CLOCK ", "DIALOG_CHOICE ", "UI_CHOICE ")
    with log_path.open(encoding="utf-8", errors="replace") as log:
        return [line.rstrip("\n") for line in log if line.startswith(prefixes)]


def compare_results(baseline, current, variant):
    if baseline.keys() != current.keys():
        raise RuntimeError("experiment set mismatch in %s" % variant)
    for experiment, path in baseline.items():
        if path.read_bytes() != current[experiment].read_bytes():
            raise RuntimeError("SAV mismatch in %s: %s" % (variant, experiment))
        if update_clocks(path) != update_clocks(current[experiment]):
            raise RuntimeError("update-clock mismatch in %s: %s" % (variant, experiment))
        if farmer_clocks(path) != farmer_clocks(current[experiment]):
            raise RuntimeError("farmer-clock mismatch in %s: %s" % (variant, experiment))
        if market_clocks(path) != market_clocks(current[experiment]):
            raise RuntimeError("market-clock mismatch in %s: %s" % (variant, experiment))
        if dialog_choices(path) != dialog_choices(current[experiment]):
            raise RuntimeError("dialog-choice mismatch in %s: %s" % (variant, experiment))
        if ui_choices(path) != ui_choices(current[experiment]):
            raise RuntimeError("UI-choice mismatch in %s: %s" % (variant, experiment))
        if ordered_inputs(path.parents[3] / "run.log") != ordered_inputs(current[experiment].parents[3] / "run.log"):
            raise RuntimeError("ordered-input mismatch in %s: %s" % (variant, experiment))


def current_validation_recipe():
    """Use the committed policy current at completion after an in-run pause."""
    spec = importlib.util.spec_from_file_location("reference_validation_current", __file__)
    recipe = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(recipe)
    return recipe


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--data-root", required=True)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--stage", choices=("all", "stage1", "stage2"), default="all",
                        help="manifest stage to generate (default: both)")
    parser.add_argument("--updates", default=None,
                        help="override the manifest with comma-separated update counts")
    parser.add_argument("--chained", action="store_true",
                        help="continue one trajectory and fork a serializer at each checkpoint")
    parser.add_argument("--saves", default=",".join(save[0] for save in SAVES),
                        help="comma-separated corpus save IDs; useful for bisection")
    parser.add_argument("--check", action="store_true",
                        help="repeat normally, with a probe, and under load; compare all SAVs")
    parser.add_argument("--jobs", type=int, default=min(6, os.cpu_count() or 1),
                        help="maximum concurrent per-save parents (default: up to 6)")
    parser.add_argument("--strict-find-filter", action="store_true",
                        help="refuse wildcard searches not listed in the pinned filter")
    parser.add_argument("--no-dialog-policy", action="store_true",
                        help="leave in-game dialogs open instead of choosing")
    parser.add_argument("--seconds", type=int, default=3600,
                        help="wall-clock timeout per parent or child")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    updates = None
    if args.updates is not None:
        try:
            updates = sorted({int(n) for n in args.updates.split(",")})
        except ValueError:
            parser.error("--updates must be comma-separated positive integers")
        if not updates or updates[0] < 1:
            parser.error("--updates must be positive")
    selected = set(args.saves.split(","))
    if not selected or selected - {save[0] for save in SAVES}:
        parser.error("--saves must contain corpus save IDs")
    saves = [save for save in SAVES if save[0] in selected]
    exe, data, out = Path(args.exe).resolve(), Path(args.data_root).resolve(), args.out.resolve()
    if not exe.is_file() or not data.is_dir():
        parser.error("--exe must be a file and --data-root a directory")
    exe_sha256 = hashlib.sha256(exe.read_bytes()).hexdigest()
    if exe_sha256 != EXPECTED_EXE_SHA256:
        parser.error("--exe SHA-256 mismatch: expected %s, got %s" %
                     (EXPECTED_EXE_SHA256, exe_sha256))
    if out == data or data in out.parents:
        parser.error("--out must be outside the read-only data root")
    for _, _, _, player, save in saves:
        if not (data / "Save" / player / save).is_file():
            parser.error("missing corpus input: Save/%s/%s" % (player, save))
    out.mkdir(parents=True, exist_ok=False)
    import unicorn
    revision = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                              text=True, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, check=False).stdout.strip()
    worktree = subprocess.run(["git", "status", "--short", "--", "emu_spike"], cwd=ROOT,
                              text=True, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, check=False).stdout.splitlines()
    provenance = {"exe": str(exe), "exe_sha256": exe_sha256,
                  "data_root": str(data), "arguments": sys.argv[1:],
                  "unicorn_version": unicorn.__version__, "git_head": revision,
                  "emu_spike_worktree_status": worktree}
    (out / "provenance.json").write_text(
        json.dumps(provenance, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    script_dir = out / "scripts"
    script_dir.mkdir()
    experiments = []
    for name, player_row, save_row, player, original in saves:
        script = script_dir / (name + ".json")
        with script.open("w", encoding="utf-8") as f:
            subprocess.run([sys.executable, str(SCRIPTS / "load_save.py"),
                            str(player_row), str(save_row)], stdout=f, check=True)
        if args.no_dialog_policy:
            data_script = json.loads(script.read_text(encoding="utf-8"))
            data_script["events"] = [e for e in data_script["events"] if e.get("mode") != 5]
            script.write_text(json.dumps(data_script, ensure_ascii=False, indent=2) + "\n",
                              encoding="utf-8")
        else:
            add_dialog_policy(script, name)
        points = set(updates or ())
        if updates is None:
            if args.stage in ("all", "stage1"):
                points.update(STAGES["stage1"])
            if args.stage in ("all", "stage2"):
                points.update(STAGES["stage2"])
                points.update(STAGES["bisection"].get(name, ()))
        for count in sorted(points):
            experiments.append({"name": "%s_n%d" % (name, count), "script": str(script),
                                "seconds": args.seconds, "frames": 0, "updates": count,
                                "save": "n%d" % count, "player": player, "original": original})
    manifest = out / "experiments.json"
    manifest.write_text(json.dumps(experiments, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    manifest_dir = out / "manifests"
    manifest_dir.mkdir()
    groups = {}
    for name, *_ in saves:
        group = [e for e in experiments if e["name"].rsplit("_n", 1)[0] == name]
        if args.chained:
            group = [dict(group[0], name=name + "_chain", updates=0,
                          save=None, chain=group,
                          wait_unknown_dialog=not args.no_dialog_policy)]
        path = manifest_dir / (name + ".json")
        path.write_text(json.dumps(group, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        groups[name] = path
    find_filter = out / "find_filter.json"
    find_filter.write_bytes((SCRIPTS / "reference_find_filter.json").read_bytes())
    base = [sys.executable, str(ROOT / "emu_spike" / "run.py"), "--exe", str(exe),
            "--data-root", str(data), "--seconds", str(args.seconds), "--quiet", "--frames", "0",
            "--until-screen", "60", "--fixed-clock", "--find-filter",
            str(find_filter)]
    if args.strict_find_filter:
        base.append("--strict-find-filter")
    outputs = []
    for name in (["reference", "repeat", "probe", "load"] if args.check else ["reference"]):
        destination = out / name
        hog = None
        extra = ["--extra-probe", "0x469580"] if name == "probe" else []
        if name == "load":
            hog = subprocess.Popen([sys.executable, "-c", "while True: pass"],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            print("Running %s (%d experiments, up to %d parents)" %
                  (name, len(experiments), args.jobs), flush=True)
            pending = []
            try:
                for save, group_manifest in groups.items():
                    log = (out / (name + "_" + save + ".out")).open("w", encoding="utf-8")
                    command = base + ["--fork-experiments", str(group_manifest),
                                      "--out", str(destination / save)] + extra
                    try:
                        proc = subprocess.Popen(command, cwd=ROOT, stdout=log,
                                                stderr=subprocess.STDOUT,
                                                start_new_session=True)
                    except BaseException:
                        log.close()
                        raise
                    pending.append((proc, log, command))
                    if len(pending) >= args.jobs:
                        proc, log, command = pending[0]
                        code = proc.wait()
                        pending.pop(0)
                        log.close()
                        if code:
                            raise subprocess.CalledProcessError(code, command)
                while pending:
                    proc, log, command = pending[0]
                    code = proc.wait()
                    pending.pop(0)
                    log.close()
                    if code:
                        raise subprocess.CalledProcessError(code, command)
            finally:
                for proc, log, _ in pending:
                    if proc.poll() is None:
                        try:
                            os.killpg(proc.pid, signal.SIGTERM)
                        except ProcessLookupError:
                            pass
                    proc.wait()
                    log.close()
        finally:
            if hog:
                hog.terminate()
                hog.wait()
        validation = current_validation_recipe() if args.chained else sys.modules[__name__]
        current = validation.validate_results(destination, experiments, not args.no_dialog_policy,
                                              require_mission_clock=True)
        if outputs:
            validation.compare_results(outputs[0], current, name)
        outputs.append(current)
    if args.check:
        print("Reproducible: %d SAVs, clocks and dialog choices identical across two normal runs, probe, and load" %
              len(outputs[0]))
    print("References: %s" % (out / "reference"))


if __name__ == "__main__":
    main()
