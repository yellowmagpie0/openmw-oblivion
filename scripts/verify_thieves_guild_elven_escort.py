"""Verify the bust planting and Lex's recovered escort into Myvryna's house."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import ELVEN

HOUSE = form(0x35298)
LEX = form(0x34879)
ESCORT = form(0x92A4)
SEARCH = form(0x355DD)
CUPBOARD = form(0x92A3)
BUST = 0x8032


def lex_package(state):
    return next(row for row in state["actor_ai"] if row["actor"] == LEX)


def verify_course(planted, stalled, cold, followed):
    require(quest(planted, ELVEN)["stage"] == 60, "The cupboard did not accept the planted bust")
    require(quest(stalled, ELVEN)["stage"] == 70, "Lex did not accept Bendu's evidence")
    stalled_ai = lex_package(stalled)
    require(stalled_ai["package"] == ESCORT and stalled_ai["phase"] == 2
            and stalled_ai["cell"] == HOUSE and stalled["player"]["cell"] == HOUSE,
            "Expected the original escort to remain stuck inside the doorway")
    require(stalled_ai["destination_position"][2] - stalled_ai["last_valid_position"][2] > 64,
            "The original destination was not the elevated door origin")
    for state in (cold, followed):
        ai = lex_package(state)
        require(quest(state, ELVEN)["stage"] == 70 and state["player"]["cell"] == HOUSE
                and state["cell_public_flags"].get(HOUSE) is True,
                "The recovered escort did not preserve the investigation")
        require(ai["package"] == ai["script_package"] == SEARCH and ai["target"] == CUPBOARD and ai["cell"] == HOUSE,
                "Lex's original package-end result did not start the cupboard search")
    for state in (planted, stalled, cold, followed):
        require(count(reference(state, CUPBOARD), BUST) == 1 and count(state["player"], BUST) == 0,
                "The plant did not persist in Myvryna's cupboard")
        require(not state["native_crime"]["incidents"], "The burglary produced a reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("planted", "stalled", "cold", "followed"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the planted bust, the original doorway stall, and both recovered escorts.")
