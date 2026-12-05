"""Check the planted Icestaff, S'krivva's reward, and the Lost Histories handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_turn_in import rank
from verify_thieves_guild_fair_deal_loot import MISDIRECTION
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_misdirection_heist import STAFF
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import infamy

CHEST = form(0x910F0)
QUARTERS = form(0x3AD18)
RESTORED_STAFF = form(0x71043)
LOST_HISTORIES = form(0x36333)


def verify_course(assigned, planted, finished, reloaded):
    require(quest(assigned, MISDIRECTION)["stage"] == 45
            and count(assigned["player"], STAFF) == 1 and rank(assigned) == 3,
            "Expected the final assignment with one Icestaff and Prowler rank")
    require(quest(planted, MISDIRECTION)["stage"] == 50 and planted["player"]["cell"] == QUARTERS
            and count(planted["player"], STAFF) == 0 and count(reference(planted, CHEST), STAFF) == 1
            and not reference(planted, RESTORED_STAFF)["enabled"],
            "Ontus's chest should take the staff and advance the quest while Bendu is still upstairs")

    for state in (finished, reloaded):
        misdirection = quest(state, MISDIRECTION)
        histories = quest(state, LOST_HISTORIES)
        require(misdirection["stage"] == 100 and not misdirection["running"]
                and {50, 60, 100}.issubset(misdirection["completed_stages"])
                and histories["running"] and histories["stage"] == 0,
                "S'krivva's report should finish Misdirection and start Lost Histories")
        require(count(state["player"], GOLD) == count(planted["player"], GOLD) + 300
                and rank(state) == 4 and infamy(state) == infamy(planted) + 2,
                "S'krivva should award 300 gold, Cat Burglar rank, and two Infamy exactly once")
        require(count(state["player"], STAFF) == 0 and count(reference(state, CHEST), STAFF) == 0
                and reference(state, RESTORED_STAFF)["enabled"],
                "The report should return the Icestaff to the Arcane University")

    for state in (assigned, planted, finished, reloaded):
        player = next(row for row in state["native_actor_values"] if row["actor"] == state["player"]["reference"])
        require(fenced(state) == 301 and not (player.get("bounty") or {}).get("normal", 0)
                and not state["native_crime"]["incidents"],
                "The burglary and report should preserve the fencing total and leave no reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("assigned", "planted", "finished", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the planted Icestaff, Cat Burglar promotion, and cold Lost Histories handoff.")
