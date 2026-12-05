"""Verify the earned bribe, repaired jail corridor, and lockpick exchange."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_turn_in import HEIRLOOM
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import quest, reference

CORRIDOR_DOOR = form(0x2730D)
CELL_DOOR = form(0x256EE)
JAILOR = form(0x35F8A)
UNLOCK_PACKAGE = form(0x32662)
LOCKPICK = 0xA


def verify_course(briefed, stalled, recovered, informed):
    require(quest(briefed, HEIRLOOM)["stage"] == 15, "Expected Ahdarji's ring briefing")
    require(quest(stalled, HEIRLOOM)["stage"] == 20
            and count(stalled["player"], GOLD) == count(briefed["player"], GOLD) - 20,
            "The jailor should receive one bribe and advance the investigation")
    ai = next(row for row in stalled["actor_ai"] if row["actor"] == JAILOR)
    require(ai["phase"] == 8 and ai["package"] == UNLOCK_PACKAGE and ai["target"] == CORRIDOR_DOOR,
            "Expected the original guard to stall at his door-opening action")
    require(reference(stalled, CORRIDOR_DOOR)["custom_state"]["locked"]
            and reference(stalled, CELL_DOOR)["custom_state"]["locked"],
            "The stalled guard should leave both locks closed")
    corridor = reference(recovered, CORRIDOR_DOOR)["custom_state"]
    require(not corridor["locked"]
            and corridor.get("obscript.last_activator") == JAILOR
            and corridor.get("obscript.animation_group") == "open"
            and corridor.get("obscript.animation_progress") == 1
            and reference(recovered, CELL_DOOR)["custom_state"]["locked"]
            and count(recovered["player"], GOLD) == count(stalled["player"], GOLD),
            "The guard should unlock the corridor without unlocking the cell or charging again")
    require(quest(informed, HEIRLOOM)["stage"] == 40 and 30 in quest(informed, HEIRLOOM)["completed_stages"]
            and count(informed["player"], LOCKPICK) == count(recovered["player"], LOCKPICK) - 1,
            "Amusei should reveal the ring's owner in exchange for one lockpick")
    for state in (stalled, recovered, informed):
        require(fenced(state) == fenced(briefed) and not state["native_crime"]["incidents"],
                "The dungeon investigation should preserve fenced credit and leave no reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("briefed", "stalled", "recovered", "informed"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the bribe, recovered corridor door, and Amusei's lockpick exchange.")
