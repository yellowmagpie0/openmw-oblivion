"""Check Lex's Waterfront scene and the transfer of Raminus Polus's note."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fair_deal_loot import MISDIRECTION
from verify_thieves_guild_fencing import fenced
from verify_thieves_guild_recruitment import quest, reference

LEX = form(0x34879)
DREMORA = form(0x90662)
LETTER = 0xA23B


def notes(state):
    return [item for item in state["references"] if item["base"] == form(LETTER)]


def verify_course(before, blocked, dropped, recovered):
    require(quest(before, MISDIRECTION)["stage"] == 25 and not notes(before)
            and count(reference(before, LEX), LETTER) == 0,
            "Expected Methredhel's instructions before the Dremora arrived")
    require(quest(blocked, MISDIRECTION)["stage"] == 29 and not notes(blocked)
            and count(reference(blocked, LEX), LETTER) == 1 and not reference(blocked, DREMORA)["enabled"],
            "The blocked scene should end the Dremora visit with the letter still on Lex")
    require(all(quest(state, MISDIRECTION)["stage"] >= 30
            and {26, 29, 30}.issubset(quest(state, MISDIRECTION)["completed_stages"])
            and count(reference(state, LEX), LETTER) == 0 and not reference(state, DREMORA)["enabled"]
            for state in (dropped, recovered)), "Expected the completed scene and an empty letter slot on Lex")
    require(len(notes(dropped)) == 1, "Lex must drop exactly one placed note")
    letter = notes(dropped)[0]
    require(letter["key"].startswith("dynamic:") and letter["enabled"] and not letter["deleted"]
            and letter["dropper"] == LEX and letter["custom_state"]["count"] == 1
            and letter["key"] in reference(dropped, LEX)["dropped_items"]
            and count(dropped["player"], LETTER) == 0,
            "Expected one reachable note with Lex as its dropper")
    taken = reference(recovered, letter["key"])
    require(count(recovered["player"], LETTER) == 1 and taken["custom_state"]["taken"]
            and taken["custom_state"]["count"] == 0
            and letter["key"] not in (reference(recovered, LEX)["dropped_items"] or []),
            "Picking up the letter should consume its world reference and remove it from Lex's dropped list")
    for state in (before, blocked, dropped, recovered):
        player = next(row for row in state["native_actor_values"] if row["actor"].startswith("dynamic:player:"))
        require(fenced(state) == 301 and not (player.get("bounty") or {}).get("normal", 0)
                and not state["native_crime"]["incidents"], "Expected a clean observation and letter pickup")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "blocked", "dropped", "recovered"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the Waterfront scene, Lex's dropped letter, and Bendu's recovery of it.")
