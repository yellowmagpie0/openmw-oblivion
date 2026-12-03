"""Check the original witness result and the single delivery in A Rat Problem."""
import argparse
from pathlib import Path

from verify_fighters_guild_quill_drop import inspect
from verify_noon_inscription import form, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("witnessed", type=Path)
    args = parser.parse_args()
    stage, carried, drops = inspect(args.witnessed)
    require(stage == 80 and carried == 4 and len(drops) == 1,
            "witnessing the drop must advance stage 80 with exactly one portion delivered")
    cell, _, count = next(iter(drops.values()))
    require(cell == form(0xABE7) and count == 1, "the drop must be at Quill-Weave's Anvil lookout")


if __name__ == "__main__":
    main()
