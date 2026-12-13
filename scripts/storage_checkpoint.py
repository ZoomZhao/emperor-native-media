#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare live AppKit mill transfers across cancellation and a fresh process."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def run(binary, world, action, checkpoint):
    env = dict(os.environ, EMPEROR_TEST_STORAGE=action,
               EMPEROR_TEST_STORAGE_FILE=str(checkpoint))
    result = subprocess.run([str(binary), "--storage-world", str(world)],
                            env=env, stdout=subprocess.PIPE, text=True, timeout=300)
    lines = result.stdout.splitlines()
    print("\n".join(line for line in lines if not line.startswith("GET ")), flush=True)
    result.check_returncode()
    trace = [tuple(map(int, line.split()[1:])) for line in lines if line.startswith("GET ")]
    if not trace or trace[0][6:9] != (0, 100, 0):
        raise RuntimeError(f"{action}: missing loaded cart")
    print(f"{action}: N={trace[0][0]}..{trace[-1][0]} cart={trace[0][5]} "
          f"source={trace[0][1]} home={trace[0][2]}", flush=True)
    return trace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="playable_ui_window_tests executable")
    parser.add_argument("world", type=Path, help="disposable occupied --storage-world fixture")
    args = parser.parse_args()
    if not os.environ.get("EMPEROR_GAMEDATA_ROOT"):
        parser.error("set EMPEROR_GAMEDATA_ROOT")
    with tempfile.TemporaryDirectory(prefix="get-checkpoint-") as tmp:
        checkpoint = Path(tmp) / "磨坊取货中.emworld"
        binary = args.binary.resolve(strict=True)
        world = args.world.resolve(strict=True)
        baseline = run(binary, world, "baseline", checkpoint)
        if baseline[-1][-1] != 32 or baseline[-1][6:9] != (0, 0, 100):
            raise RuntimeError("baseline: transfer did not settle")
        for action in ("cancel-paused", "cancel-running", "save", "resume"):
            trace = run(binary, checkpoint if action == "resume" else world, action, checkpoint)
            expected = baseline[:1] if action == "save" else baseline
            if trace != expected:
                mismatch = next((i for i, pair in enumerate(zip(trace, expected))
                                 if pair[0] != pair[1]), min(len(trace), len(expected)))
                raise RuntimeError(f"{action}: offset {mismatch}: got {trace[mismatch:mismatch+1]}, "
                                   f"expected {expected[mismatch:mismatch+1]}")
        print("PASS: all four branches match through 32 updates after delivery")


if __name__ == "__main__":
    main()
