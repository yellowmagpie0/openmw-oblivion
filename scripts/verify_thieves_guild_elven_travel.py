"""Check the saved Elven Maiden stall and retirement of Methredhel's travel order."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import ELVEN

METHREDHEL = form(0x35642)
AMANTIUS_HOUSE = form(0x2C18B)
OLD_TRAVEL = form(0x550D)
FIND_PLAYER = form(0x9187)
BUST = 0x8032


def behavior(state):
    return next(row for row in state["actor_ai"] if row["actor"] == METHREDHEL)


def verify_course(initial, stalled, recovered):
    start = reference(initial, METHREDHEL)
    for state in (initial, stalled):
        ai = behavior(state)
        require(quest(state, ELVEN)["stage"] == 30, "The baseline did not reach Lex's Waterfront search")
        require(ai["phase"] == 7 and ai["package"] == OLD_TRAVEL and ai["script_package"] == OLD_TRAVEL,
                "The baseline did not retain the completed diary-contest package")
        actor = reference(state, METHREDHEL)
        require(actor["cell"] == AMANTIUS_HOUSE and actor["position"] == start["position"],
                "The old package did not keep Methredhel at Amantius's house")
    ai = behavior(recovered)
    require(quest(recovered, ELVEN)["stage"] == 30 and ai["script_package"] == "null"
            and ai["package"] == FIND_PLAYER,
            "The restored actor did not discard the travel override and select her Find package")
    require(count(recovered["player"], BUST) == 1 and not recovered["native_crime"]["incidents"],
            "The save replay changed the bust inventory or reported a crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("initial", "stalled", "recovered"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the stale travel order and the recovered Find package.")
