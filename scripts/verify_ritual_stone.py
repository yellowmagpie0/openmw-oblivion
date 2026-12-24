"""Check Martin places the ritual Welkynd Stone and the change survives a reload."""

import argparse
from pathlib import Path

from verify_miscarcand_stone import QUEST
from verify_noon_inscription import form, load_save, require


MARTIN, STONE, PACKAGE = map(form, (0x01E745, 0x067A33, 0x0685A8))
QUEST_SCRIPT = form(0x026EAB) + "@oblivion.esm/quest/unit=0"


def check_state(state, path, placed):
    stone = next(r for r in state["references"] if r["key"] == STONE)
    script = next(i for i in state["script_instances"] if i["context"] == QUEST and i["unit"] == QUEST_SCRIPT)
    require(not stone["deleted"] and stone["enabled"] == placed and script["locals"][4]["value"] == int(placed),
            f"{path}: the ritual stone and Martin's placement flag do not match the expected state")


def check(path, placed):
    check_state(load_save(path), path, placed)


def check_callback(log, expected):
    completion = f"Native AI package done: actor={MARTIN} package={PACKAGE}"
    require(log.read_text(errors="replace").count(completion) == expected, "Incorrect placement callback count")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "placed", "reloaded", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check(args.before, False)
    check(args.placed, True)
    check(args.reloaded, True)
    check_callback(args.log, 1)
    check_callback(args.reload_log, 0)
    print("Verified Martin's placement callback, visible ritual stone and quest flag through reload.")
