"""Check the cupboard stall, its recovered scene, and the escorted replay."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, load_save, require
from verify_thieves_guild_elven_escort import BUST, CUPBOARD, HOUSE, SEARCH, lex_package
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import ELVEN

CUPBOARD_SCRIPT = "content:oblivion.esm:12f6d8@oblivion.esm/object/unit=0"


def scene_control_flag(state):
    script = next(row for row in state["script_instances"]
                  if row["unit"] == CUPBOARD_SCRIPT and row["context"] == CUPBOARD)
    return script["locals"][0]["value"]


def verify_course(stalled, recovered, followed):
    ai = lex_package(stalled)
    require(quest(stalled, ELVEN)["stage"] == 70 and ai["phase"] == 2
            and ai["package"] == SEARCH and ai["target"] == CUPBOARD,
            "Expected the original cupboard search to stay in its approach phase")
    require(count(reference(stalled, CUPBOARD), BUST) == 1 and scene_control_flag(stalled) == 1,
            "The stalled scene should retain the planted bust and suspend controls")
    for state in (recovered, followed):
        require(quest(state, ELVEN)["stage"] == 75 and 75 in quest(state, ELVEN)["completed_stages"],
                "Lex did not find the planted bust and advance the investigation")
        require(state["cell_public_flags"].get(HOUSE) is False and scene_control_flag(state) == 0,
                "The scene did not restore the house's privacy and clear its control lock")
        require(count(reference(state, CUPBOARD), BUST) == 0 and count(state["player"], BUST) == 0,
                "Lex's result did not remove the planted bust from the cupboard")
        require(not state["native_crime"]["incidents"], "The investigation produced a reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("stalled", "recovered", "followed"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the cupboard stall, both recovered investigations, and the released control lock.")
