"""Verify the Black Door, Ocheeva's rewards and Vicente's first assignment in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, accepted):
    verify_state(load_save(path), accepted)


def verify_state(state, accepted):
    stages = {row["quest"]: (row["stage"], row["running"]) for row in state["quests"]}
    player = state["player"]
    require(stages[form(0x224EB)] == (100, False), "A Knife in the Dark is incomplete")
    require(stages[form(0x23DD6)] == ((100, False) if accepted else (10, True)),
            "Unexpected Welcome to the Family stage")
    require(stages[form(0x232CF)] == ((10, True) if accepted else (0, False)),
            "Unexpected A Watery Grave stage")
    for reward in (0x347F7, 0x347F4):
        require(count(player, reward) == 1, "Missing or duplicate Shrouded outfit piece")
    door = next(row for row in state["references"] if row["key"] == form(0x362CE))
    require(door["custom_state"]["locked"] is False, "The Black Door is still locked")
    require(door["custom_state"]["obscript.last_activator"] == player["reference"],
            "The Black Door lost its activating actor")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("welcomed", "accepted", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.welcomed, False)
    for checkpoint in (args.accepted, args.reloaded):
        verify(checkpoint, True)
    print("Verified the Black Door, sanctuary recruitment, rewards and reloaded pirate contract.")
