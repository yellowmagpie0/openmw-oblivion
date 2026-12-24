"""Verify that the authored Escort transfers Quill-Weave's venison to the world."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require

ACTOR = form(0xBC69)
VENISON = form(0x2229B)
LOOKOUT_CELL = form(0xABE7)


def inspect(path):
    return cargo(load_save(path), path.name)


def cargo(state, label="Quill-Weave"):
    quest = next(row for row in state["quests"] if row["quest"] == form(0x35713))
    source = next(row for row in state["references"] if row["key"] == ACTOR)
    carried = sum(item["count"] for item in source["inventory"] if item["base"] == VENISON)
    placed = {
        row["key"]: (row["cell"], row["position"], row["custom_state"].get("count", 1))
        for row in state["references"]
        if row["key"].startswith("dynamic:native-reference:") and row["base"] == VENISON and not row["deleted"]
    }
    print(label, "stage", quest["stage"], "carried", carried, "dropped", placed)
    return quest["stage"], carried, placed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "baseline", "after", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    require(inspect(args.before) == (70, 5, {}), "unexpected cargo in the starting save")
    require(inspect(args.baseline) == (70, 5, {}), "the baseline did not reproduce the empty drop")
    stage, carried, drops = inspect(args.after)
    require(stage >= 70 and 0 <= carried < 5 and len(drops) == 5 - carried,
            "ingredient debits and individual drops must agree")
    require(all(cell == LOOKOUT_CELL and count == 1 for cell, _, count in drops.values()),
            "the authored Escort drops one portion per action at the Anvil marker")
    require(all(abs(position[0] + 192833.9) < 1 and abs(position[1] + 28288.2) < 1
                for _, position, _ in drops.values()), "venison is away from the package marker")
    restored_stage, restored_carried, restored_drops = inspect(args.reloaded)
    require(restored_stage == stage and restored_carried == carried and restored_drops == drops,
            "reload must retain each completed drop and its inventory debit")


if __name__ == "__main__":
    main()
