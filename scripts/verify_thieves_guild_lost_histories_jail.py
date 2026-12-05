"""Check the Skingrad tip, dungeon key pickpocket, and Larthjar's lead."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_misdirection_turn_in import LOST_HISTORIES
from verify_thieves_guild_recruitment import quest, reference

DUNGEON = form(0x2A0D0)
JAILOR = form(0x2C0B8)
KEY, LOCKPICK = 0x35F8D, 0xA
CELLBLOCK_DOOR, LARTHJAR_DOOR = form(0x20095), form(0x937E7)
QUEST_SCRIPT = form(0xBF8B)
LARTHJAR_ESCAPE_SLOT = 8


def locked(state, door):
    return reference(state, door)["custom_state"]["locked"]


def larthjar_escape(state):
    script = next(row for row in state["script_instances"] if row["unit"].startswith(QUEST_SCRIPT + "@"))
    return script["locals"][LARTHJAR_ESCAPE_SLOT]["value"]


def verify_course(commission, before, pickpocketed, cellblock, lead, unlocked):
    require(quest(commission, LOST_HISTORIES)["stage"] == 10, "Expected S'krivva's commission")
    for state in (before, pickpocketed, cellblock, lead, unlocked):
        player = state["player"]
        actor = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
        require(player["cell"] == DUNGEON and fenced(state) == fenced(commission)
                and count(player, GOLD) == count(commission["player"], GOLD) - 20
                and count(player, LOCKPICK) == count(commission["player"], LOCKPICK)
                and not (actor.get("bounty") or {}).get("normal", 0) and not state["native_crime"]["incidents"],
                "The tip should cost 20 gold and the jail visit should use no picks and raise no bounty")
    require(count(before["player"], KEY) == 0 and count(reference(before, JAILOR), KEY) == 1,
            "The dungeon key should start in the jailor's pocket")
    for state in (pickpocketed, cellblock, lead, unlocked):
        require(count(state["player"], KEY) == 1 and count(reference(state, JAILOR), KEY) == 0,
                "The pickpocket should transfer one key from the jailor to Bendu")
    require(all(quest(state, LOST_HISTORIES)["stage"] == 15 for state in (before, pickpocketed, cellblock))
            and locked(before, CELLBLOCK_DOOR) and locked(pickpocketed, CELLBLOCK_DOOR)
            and not locked(cellblock, CELLBLOCK_DOOR), "The stolen key should unlock the cell block")
    for state in (lead, unlocked):
        mission = quest(state, LOST_HISTORIES)
        require(mission["stage"] == 40 and {5, 15, 40}.issubset(mission["completed_stages"]),
                "Larthjar's dialogue should preserve the rescue promise and identify the blood trail")
    require(locked(lead, LARTHJAR_DOOR) and not locked(unlocked, LARTHJAR_DOOR)
            and larthjar_escape(lead) == 0 and larthjar_escape(unlocked) == 1,
            "Unlocking Larthjar's cell should record the optional escape")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("commission", "before", "pickpocketed", "cellblock", "lead", "unlocked"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the Skingrad tip, clean pickpocket, keyed entry, and prisoner's blood-trail lead.")
