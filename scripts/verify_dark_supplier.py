"""Verify the sanctuary ingredient sale and lockpick purchases in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, traded):
    state = load_save(path)
    player = state["player"]
    chest = next(row for row in state["references"] if row["key"] == form(0x18434))
    expected_player = (0, 2, 4) if traded else (1, 3, 0)
    require(tuple(count(player, item) for item in (0x1EBE8, 0xF, 0xA)) == expected_player,
            "Unexpected Glow Dust, gold or lockpick count")
    require(count(chest, 0xA) == (26 if traded else 30), "Incorrect merchant lockpick stock")
    require(count(chest, 0x1EBE8) == int(traded), "Incorrect merchant Glow Dust stock")
    if traded:
        dust = next(item for item in chest["inventory"] if item["base"] == form(0x1EBE8))
        require(dust["owner"] == form(0x23E35), "Sold Glow Dust did not pass to M’raaj-Dar")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "purchased", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.before, False)
    for checkpoint in (args.purchased, args.reloaded):
        verify(checkpoint, True)
    print("Verified sanctuary ingredient sale, purse and lockpick stock across restart.")
