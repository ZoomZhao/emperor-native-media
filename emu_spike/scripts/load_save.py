#!/usr/bin/env python3
"""Generate the reference UI input for a player and save-list row.

Rows are zero-based and follow the order displayed by the original game, not
filesystem enumeration order. Verify the opened path in the emulator log.
For the current corpus, player rows 0/1 are zoom/项羽. Save rows 0/1/2 are
历史战役自动保存_1/历史战役自动存档_2/载入旧存档自动保存 for zoom,
and .sav/历史战役自动保存_1/历史战役自动存档_2 for 项羽.
For example: python3 emu_spike/scripts/load_save.py 0 1 > /tmp/load.json
Use the resulting script in a fixed-clock fork experiment as in run.py.
"""

import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player_row", type=int, choices=range(2))
    parser.add_argument("save_row", type=int, choices=range(3))
    args = parser.parse_args()
    template = Path(__file__).with_name("load_first_save_ack.json")
    data = json.loads(template.read_text(encoding="utf-8"))
    for event in data["events"]:
        screen = event.get("screen")
        if screen in (12, 14):
            event.get("move", event.get("click"))[1] = 290 + 16 * args.player_row
        elif screen in (36, 38):
            event.get("move", event.get("click"))[1] = 330 + 16 * args.save_row
    print(json.dumps(data, indent=2))


if __name__ == "__main__":
    main()
