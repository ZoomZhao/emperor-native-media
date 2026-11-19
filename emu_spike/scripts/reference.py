#!/usr/bin/env python3
"""Generate original-game fidelity references and optionally check reproducibility.

Example from the repository root (use the legally owned executable):
  .local/emu-venv/bin/python emu_spike/scripts/reference.py \\
    --exe /path/to/Emperor.exe --data-root ./GameData --out .local/refs/run --check

The normal run and the check use the same manifest. The check adds the no-op
0x469580 probe and a CPU-load process, then compares every output SAV byte for
byte. The executable must match the documented DATA1024 SHA-256; the script
records its hash and invocation under --out. Outputs and generated input
scripts are placed only under --out. The
find filter pins the corpus save list and campaign entries; extend it deliberately
if the legally supplied game data has a different campaign set.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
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


def validate_results(out, experiments):
    sys.path.insert(0, str(ROOT / "emu_spike"))
    import hostfs
    outputs = {}
    for exp in experiments:
        folder = out / ("exp_" + exp["name"])
        log = (folder / "run.log").read_text(encoding="utf-8", errors="replace")
        target = "stop=reached %d city updates" % exp["updates"]
        if target not in log:
            raise RuntimeError("%s did not reach its update target" % exp["name"])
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
        outputs[exp["name"]] = path
    return outputs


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
    parser.add_argument("--saves", default=",".join(save[0] for save in SAVES),
                        help="comma-separated corpus save IDs; useful for bisection")
    parser.add_argument("--check", action="store_true",
                        help="repeat with a probe and CPU load; compare all output SAVs")
    parser.add_argument("--seconds", type=int, default=3600,
                        help="wall-clock timeout per parent or child")
    args = parser.parse_args()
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
    find_filter = out / "find_filter.json"
    find_filter.write_bytes((SCRIPTS / "reference_find_filter.json").read_bytes())
    base = [sys.executable, str(ROOT / "emu_spike" / "run.py"), "--exe", str(exe),
            "--data-root", str(data), "--seconds", str(args.seconds), "--quiet", "--frames", "0",
            "--until-screen", "60", "--fixed-clock", "--find-filter",
            str(find_filter), "--fork-experiments", str(manifest)]
    outputs = []
    for name in (["reference", "probe-load"] if args.check else ["reference"]):
        destination = out / name
        command = base + ["--out", str(destination)]
        hog = None
        if name == "probe-load":
            command += ["--extra-probe", "0x469580"]
            hog = subprocess.Popen([sys.executable, "-c", "while True: pass"],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            print("Running %s (%d experiments)" % (name, len(experiments)), flush=True)
            with (out / (name + ".out")).open("w", encoding="utf-8") as log:
                subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        finally:
            if hog:
                hog.terminate()
                hog.wait()
        outputs.append(validate_results(destination, experiments))
    if args.check:
        for name, path in outputs[0].items():
            if path.read_bytes() != outputs[1][name].read_bytes():
                raise RuntimeError("SAV mismatch: %s" % name)
        print("Reproducible: %d SAVs identical with probe and CPU load" % len(outputs[0]))
    print("References: %s" % (out / "reference"))


if __name__ == "__main__":
    main()
