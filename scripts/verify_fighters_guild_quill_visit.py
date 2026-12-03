"""Check Quill-Weave's stage-70 schedule and the ordinary Chorrol escape."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def inspect(path):
    state = load_save(path)
    quest = next(row for row in state["quests"] if row["quest"] == form(0x35713))
    require(quest["running"] and quest["stage"] == 70
            and [row["stage"] for row in quest["journal"]] == [10, 20, 30, 40, 50, 55, 60, 65, 70],
            f"{path.name} does not contain the earned Quill-Weave lead")
    reference = form(0xBC69)
    quill = next(row for row in state["actor_ai"] if row["actor"] == reference)
    inventory = next(row["inventory"] for row in state["references"] if row["key"] == reference)
    require(sum(item["count"] for item in inventory if item["base"] == form(0x2229B)) == 5,
            f"{path.name} does not retain the five quest-provided Venison")
    print(path.name, "package", quill["package"], "phase", quill["phase"],
          "cell", quill["cell"], "game hour", state["clock"]["hour"])
    return state, quill


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stalled", type=Path)
    parser.add_argument("resumed", type=Path)
    parser.add_argument("unlocked", type=Path)
    args = parser.parse_args()
    _, stalled = inspect(args.stalled)
    require(stalled["package"] == form(0xC147) and stalled["phase"] == 5
            and stalled["cell"] == form(0x28993),
            "the baseline does not contain the expired Chorrol visit")
    _, resumed = inspect(args.resumed)
    require(resumed["package"] == form(0x36638) and resumed["destination_cell"] == form(0xABE7),
            "the nighttime investigation package did not supersede the expired visit")
    state, _ = inspect(args.unlocked)
    require(any(item["base"] == form(0x242B2) for item in state["player"]["inventory"]),
            "the player did not obtain the Chorrol Castle key")
    door = next(row for row in state["references"] if row["key"] == form(0x272C7))
    require(door["custom_state"].get("locked") is False, "the castle exit stayed locked")


if __name__ == "__main__":
    main()
