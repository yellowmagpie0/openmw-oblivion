"""Check the earned Icestaff pickup and the note planted during Misdirection."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_turn_in import rank
from verify_thieves_guild_fair_deal_loot import MISDIRECTION
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import quest, reference

STAFF = 0x2DDF
STAFF_REF = form(0x71042)
NOTE = 0xA1B1
NIGHTSTAND = form(0x8533A)


def verify_course(before, baseline, taken, planted):
    for state in (before, baseline, taken, planted):
        player = next(row for row in state["native_actor_values"] if row["actor"].startswith("dynamic:player:"))
        require(not (player.get("bounty") or {}).get("normal", 0) and not state["native_crime"]["incidents"]
                and fenced(state) == 301 and rank(state) == 3 and count(state["player"], GOLD) == 734,
                "Expected the earned fencing threshold, 15-gold tip, and burglary without a bounty")
    require(quest(before, MISDIRECTION)["stage"] == 15 and count(before["player"], STAFF) == 0
            and reference(before, STAFF_REF)["enabled"] and not reference(before, STAFF_REF)["custom_state"].get("taken"),
            "Expected Methredhel's assignment with the staff still in the quarters")
    for state in (baseline, taken, planted):
        require(count(state["player"], STAFF) == 1 and reference(state, STAFF_REF)["custom_state"]["taken"],
                "Expected one staff in Bendu's pack and the placed staff taken")
    require(quest(baseline, MISDIRECTION)["stage"] == 15 and quest(taken, MISDIRECTION)["stage"] == 19,
            "The authored staff pickup must record stage 19")
    for state in (before, baseline, taken):
        require(count(state["player"], NOTE) == 1 and count(reference(state, NIGHTSTAND), NOTE) == 0,
                "Expected the note to stay with Bendu until he reaches the nightstand")
    mission = quest(planted, MISDIRECTION)
    require(mission["stage"] == 20 and 19 in mission["completed_stages"]
            and count(planted["player"], NOTE) == 0 and count(reference(planted, NIGHTSTAND), NOTE) == 1
            and reference(planted, NIGHTSTAND)["lock_level"] == 100,
            "Expected stage 20 and one note planted in the locked nightstand")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "baseline", "taken", "planted"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the Icestaff's journal update and the Gray Fox's note in the nightstand.")
