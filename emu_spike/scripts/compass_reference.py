#!/usr/bin/env python3
"""Prepare two fixed-clock zoom3 forks or audit their input chronology.

No executable is launched here. See docs/ORIGINAL_GAME_OPERATIONS.md for
the menu/corpus assumptions. Dispatch is not evidence that the city turned.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from .reference import ROOT, SCRIPTS, add_dialog_policy
else:
    from reference import ROOT, SCRIPTS, add_dialog_policy


def actions(paused):
    # Screen counter restarts after the 60-screen warmup fork. In this
    # capture the first admitted city frame was screen 50, not screen 1.
    if paused:
        yield dict(screen=50, mode=1, updates=1, key_down=80)
        yield dict(screen=51, mode=1, updates=1, key_up=80)
    # The zoom3 notice at N=24 changes mode and advances the screen
    # counter even when the capture gate does not emit a city frame.
    presses = (55, 63, 71, 79) if paused else (53, 59, 65)
    for screen, x in zip(presses, (861, 872, 885, 872)):
        yield dict(screen=screen - 2, mode=1, updates=1, move=[x, 748])
        yield dict(screen=screen, mode=1, updates=1, click=[x, 748], hold_ms=850)


def prepare(folder):
    folder = folder.resolve()
    if folder == ROOT or ROOT in folder.parents:
        raise ValueError("choose a fresh output directory outside the checkout")
    folder.mkdir()
    forks = []
    for name, paused in (("running", False), ("paused", True)):
        path = folder / (name + ".json")
        path.write_bytes(subprocess.check_output(
            [sys.executable, str(SCRIPTS / "load_save.py"), "0", "2"]))
        add_dialog_policy(path, "zoom3")
        events = json.loads(path.read_text(encoding="utf-8"))["events"]
        # Keep the short reference prefix only, never schedule later choices.
        events = [e for e in events if e.get("updates", 0) <= 3086]
        events.extend(actions(paused))
        path.write_text(json.dumps({"events": events}, indent=2), encoding="utf-8")
        forks.append(dict(name=name, script=str(path), seconds=1200,
                          frames=38 if paused else 22, diagnostic_capture_mode=1,
                          diagnostic_capture_after_ms=120, dump_every_ms=0,
                          wait_unknown_dialog=True))
    (folder / "experiments.json").write_text(json.dumps(forks, indent=2), encoding="utf-8")


def audit(lines, paused):
    """Validate separated presses, release polls and dispatches. No image inference."""
    expected = [a for a in actions(paused) if "click" in a]
    rows, screen, frame, up_frame = [], None, 0, None
    state = "idle"
    for line in lines:
        if line.startswith("FRAME_OBSERVATION "):
            fields = dict(pair.split("=") for pair in line.split()[1:])
            previous = frame
            screen, frame = int(fields["screen"]), int(fields["frame"])
            if int(fields["mode"]) != 1 or frame != previous + 1 or screen != frame + 49:
                raise ValueError("city capture has missing screens or a different origin")
            if int(fields["update"]) != (1 if paused else frame):
                raise ValueError("clock/update series differs from the controlled reference")
            continue
        if not frame:
            continue
        if line.startswith("INPUT_HOLD "):
            if state != "idle" or len(rows) >= len(expected) or screen != expected[len(rows)]["screen"]:
                raise ValueError("unexpected or overlapping hold")
            if up_frame is not None and frame < up_frame + 2:
                raise ValueError("insufficient post-release frames")
            x = expected[len(rows)]["click"][0]
            down = int(line.split("down_guest_ms=")[1].split()[0])
            state = "posted"
        elif line.startswith("INPUT_HOLD_RELEASE "):
            if state != "held" or not line.startswith(f"INPUT_HOLD_RELEASE left at ({x},748) "):
                raise ValueError("release does not match the dispatched down")
            fields = dict(pair.split("=") for pair in line.split()[4:])
            released = int(fields["release_guest_ms"])
            if (int(fields["down_guest_ms"]) != down or
                    int(fields["release_due_guest_ms"]) != down + 850 or
                    released < down + 850 or int(fields["screen"]) != screen or
                    int(fields["update"]) != (1 if paused else frame)):
                raise ValueError("invalid hold deadline or release poll")
            state = "released"
        elif "DISPATCH " in line and re.search(r"msg=0x20[12] ", line):
            if state not in ("posted", "released") or f"lp=0x{(748 << 16) | x:x} " not in line:
                raise ValueError("unexpected button dispatch")
            if state == "posted" and "msg=0x201 " in line:
                down_frame, state = frame, "held"
            elif state == "released" and "msg=0x202 " in line and frame > down_frame:
                up_frame, state = frame, "idle"
                rows.append((x, down_frame, down, up_frame, released))
            else:
                raise ValueError("missing held frame or wrong dispatch order")
    if (len(rows) != len(expected) or state != "idle" or
            frame != (38 if paused else 22) or frame < up_frame + 2):
        raise ValueError("incomplete press/release sequence")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("task", choices=("prepare", "audit"))
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    if args.task == "prepare":
        prepare(args.folder)
        return
    if args.folder.name not in ("exp_running", "exp_paused"):
        parser.error("audit one exp_running or exp_paused directory")
    summary = (args.folder.parent / "summary.txt").read_text(encoding="utf-8")
    if summary.splitlines()[:1] != ["stop: screen target 60"]:
        parser.error("the reference did not complete a 60-screen warmup")
    try:
        with (args.folder / "run.log").open(encoding="utf-8", errors="replace") as src:
            rows = audit(src, args.folder.name == "exp_paused")
    except (ValueError, IndexError, KeyError) as exc:
        parser.error(f"incomplete or invalid trace: {exc}")
    print("x down_after_frame down_guest_ms up_after_frame release_poll_guest_ms")
    for row in rows:
        print(*row)


if __name__ == "__main__":
    main()
