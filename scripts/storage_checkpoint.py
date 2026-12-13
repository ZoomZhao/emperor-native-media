#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare AppKit mill Get or warehouse Empty transfers across fresh processes."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def run(binary, world, action, checkpoint, resource=None):
    env = dict(os.environ, EMPEROR_TEST_STORAGE=action,
               EMPEROR_TEST_STORAGE_FILE=str(checkpoint))
    env.pop("EMPEROR_TEST_EMPTY", None)
    env.pop("EMPEROR_TEST_WAREHOUSE", None)
    if resource:
        env["EMPEROR_TEST_WAREHOUSE"] = str(resource)
    prefix = "EMPTY " if resource else "GET "
    result = subprocess.run([str(binary), "--storage-world", str(world)],
                            env=env, stdout=subprocess.PIPE, text=True, timeout=300)
    lines = result.stdout.splitlines()
    print("\n".join(line for line in lines if not line.startswith(prefix)), flush=True)
    result.check_returncode()
    trace = [tuple(map(int, line.split()[1:])) for line in lines if line.startswith(prefix)]
    if not trace or trace[0][6:9] != (0, 100, 200 if resource else 0):
        raise RuntimeError(f"{action}: missing loaded cart")
    if any(len(row) != 13 or row[0] != trace[0][0] + i for i, row in enumerate(trace)):
        raise RuntimeError(f"{action}: malformed or non-contiguous trace")
    print(f"{action}: N={trace[0][0]}..{trace[-1][0]} cart={trace[0][5]} "
          f"source={trace[0][1]} destination={trace[0][2]}", flush=True)
    return trace


def compare(action, trace, expected):
    if trace != expected:
        mismatch = next((i for i, pair in enumerate(zip(trace, expected))
                         if pair[0] != pair[1]), min(len(trace), len(expected)))
        raise RuntimeError(f"{action}: offset {mismatch}: got {trace[mismatch:mismatch+1]}, "
                           f"expected {expected[mismatch:mismatch+1]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="playable_ui_window_tests executable")
    parser.add_argument("world", type=Path, help="disposable occupied --storage-world fixture")
    parser.add_argument("--warehouse", action="store_true",
                        help="compare warehouse Empty for hemp and ceramics instead of mill Get")
    args = parser.parse_args()
    if not os.environ.get("EMPEROR_GAMEDATA_ROOT"):
        parser.error("set EMPEROR_GAMEDATA_ROOT")
    with tempfile.TemporaryDirectory(prefix="get-checkpoint-") as tmp:
        checkpoint = Path(tmp) / "磨坊取货中.emworld"
        binary = args.binary.resolve(strict=True)
        world = args.world.resolve(strict=True)
        if args.warehouse:
            for resource in (19, 25):
                checkpoint = Path(tmp) / f"仓库清空中-{resource}.emworld"
                uninterrupted = run(binary, world, "warehouse-save", checkpoint, resource)
                if uninterrupted[-1][-1] != 32 or uninterrupted[-1][6:9] != (0, 0, 300):
                    raise RuntimeError(f"warehouse {resource}: transfer did not settle")
                resumed = run(binary, checkpoint, "warehouse-resume", checkpoint, resource)
                compare(f"warehouse {resource}", resumed, uninterrupted)
                print(f"PASS: warehouse {resource} matched {len(resumed)} updates through return + 32")
            return
        baseline = run(binary, world, "baseline", checkpoint)
        if baseline[-1][-1] != 32 or baseline[-1][6:9] != (0, 0, 100):
            raise RuntimeError("baseline: transfer did not settle")
        for action in ("cancel-paused", "cancel-running", "save", "resume"):
            trace = run(binary, checkpoint if action == "resume" else world, action, checkpoint)
            expected = baseline[:1] if action == "save" else baseline
            compare(action, trace, expected)
        print("PASS: all four branches match through 32 updates after delivery")


if __name__ == "__main__":
    main()
