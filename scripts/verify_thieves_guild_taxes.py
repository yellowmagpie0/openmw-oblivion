"""Check the earned Untaxing the Poor route through promotion to Footpad."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import GUILD, TAXES, quest, reference

DESK = form(0x5400B)
LEX = form(0x34879)
LEDGER = 0x34875
SOUTH_TOWER_KEY = 0x53FF2
ELVEN = form(0x34EA2)


def infamy(state):
    player = state["player"]["reference"]
    return next(row["reputation"]["infamy"] for row in state["native_actor_values"] if row["actor"] == player)


def verify_course(commission, entry, recovered, finished):
    require(quest(commission, TAXES)["stage"] == 10, "Expected Armand's accepted commission")
    stocked = reference(commission, DESK)
    require(count(stocked, LEDGER) == 1 and count(stocked, GOLD) == 53, "The commission did not fill Lex's desk")
    require(entry["player"]["cell"] == form(0x5397E) and count(entry["player"], SOUTH_TOWER_KEY) == 0
            and count(reference(entry, LEX), SOUTH_TOWER_KEY) == 1, "Expected the key in Lex's pocket")
    player = recovered["player"]
    require(count(player, SOUTH_TOWER_KEY) == 1 and count(reference(recovered, LEX), SOUTH_TOWER_KEY) == 0,
            "The pickpocketed key did not move to Bendu")
    require(count(player, LEDGER) == 1 and count(player, GOLD) == count(entry["player"], GOLD) + 53,
            "The ledger and taxes did not reach Bendu")
    emptied = reference(recovered, DESK)
    require(count(emptied, LEDGER) == 0 and count(emptied, GOLD) == 0 and not emptied["custom_state"]["locked"],
            "The desk did not retain the burglary's changes")
    require(quest(recovered, TAXES)["completed_stages"] == [10, 20], "The ledger did not advance the commission")

    done = quest(finished, TAXES)
    require(done["stage"] == 100 and not done["running"] and done["completed_stages"] == [10, 20, 30, 100],
            "Armand did not complete Untaxing the Poor")
    factions = dict(next(row["factions"] for row in finished["native_actor_bases"] if row["base"] == form(7)))
    require(factions.get(GUILD) == 1 and infamy(finished) == infamy(commission) + 2,
            "Expected the Footpad promotion and two Infamy")
    require(count(finished["player"], LEDGER) == 0 and count(finished["player"], GOLD) == count(player, GOLD),
            "Armand should take the ledger and let Bendu keep the taxes")
    require(quest(finished, ELVEN)["running"] and quest(finished, ELVEN)["stage"] == 0,
            "The Elven Maiden was not opened")
    require(fenced(finished) == fenced(commission), "The stolen tax gold changed the fenced sales total")
    for state in (entry, recovered, finished):
        require(not state["native_crime"]["incidents"], "A crime was reported during the watchtower route")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("commission", "entry", "recovered", "finished"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the watchtower burglary, tax records handoff, Footpad promotion, and next quest.")
