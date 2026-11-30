"""Check Martin places the ritual Welkynd Stone and the change survives a reload."""

import argparse
from pathlib import Path

from verify_miscarcand_stone import QUEST
from verify_noon_inscription import form, load_save, require


MARTIN, STONE, PACKAGE = map(form, (0x01E745, 0x067A33, 0x0685A8))
QUEST_SCRIPT = form(0x026EAB) + "@oblivion.esm/quest/unit=0"


def check(path, placed):
    state = load_save(path)
    stone = next(r for r in state["references"] if r["key"] == STONE)
    script = next(i for i in state["script_instances"] if i["context"] == QUEST and i["unit"] == QUEST_SCRIPT)
    require(not stone["deleted"] and stone["enabled"] == placed and script["locals"][4]["value"] == int(placed),
            f"{path}: the ritual stone and Martin's placement flag do not match the expected state")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "placed", "reloaded", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check(args.before, False)
    check(args.placed, True)
    check(args.reloaded, True)
    completion = f"Native AI package done: actor={MARTIN} package={PACKAGE}"
    require(args.log.read_text(errors="replace").count(completion) == 1
            and completion not in args.reload_log.read_text(errors="replace"), "Incorrect placement callback count")
    print("Verified Martin's placement callback, visible ritual stone and quest flag through reload.")
