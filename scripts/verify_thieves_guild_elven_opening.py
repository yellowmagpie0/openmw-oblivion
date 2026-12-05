"""Verify the earned baseline and repaired opening of The Elven Maiden."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import fenced
from verify_thieves_guild_recruitment import TAXES, quest, reference
from verify_thieves_guild_taxes import ELVEN

BUST = 0x8032
BUST_REFERENCE = form(0x3362A)
TOMB = form(0xA06A)
GUARD = form(0x92A9)
PROTECTED = (form(0x3486E), form(0x3529A))


def verify_course(before, blocked, empty, fixed, stolen, reloaded):
    require(quest(before, ELVEN)["stage"] == 0 and fenced(before) >= 100,
            "Expected the eligible save from before the commission")
    for state in (blocked, empty):
        require(quest(state, ELVEN)["stage"] == 10 and reference(state, GUARD)["enabled"],
                "The baseline should stop after placing the guard")
        require(not reference(state, BUST_REFERENCE)["enabled"] and not reference(state, TOMB)["enabled"],
                "Expected the baseline to leave Llathasa's recess empty")
        require(not any(state["quest_book_flags"].get(key) for key in PROTECTED),
                "The baseline unexpectedly finished the stage result")
    require(empty["player"]["cell"] == form(0x35030), "The baseline did not reach the undercroft")

    require(quest(fixed, ELVEN)["stage"] == 10
            and all(reference(fixed, key)["enabled"] for key in (GUARD, BUST_REFERENCE, TOMB)),
            "Stage 10 did not enable the guard, bust, and tomb")
    for state in (fixed, stolen, reloaded):
        taxes = quest(state, TAXES)
        previous = quest(before, TAXES)
        require(taxes.get("completed") is True and
                {key: value for key, value in taxes.items() if key != "completed"} == previous,
                "CompleteQuest changed prior quest progress or lost the completion flag")
        require(all(state["quest_book_flags"].get(key) is True for key in PROTECTED),
                "Lex and Myvryna should be protected by the stage result")
        require(fenced(state) == fenced(before), "Opening the quest changed the fenced total")
    for state in (stolen, reloaded):
        elven = quest(state, ELVEN)
        require(elven["stage"] in (20, 30) and 20 in elven["completed_stages"]
                and count(state["player"], BUST) == 1 and reference(state, BUST_REFERENCE)["deleted"],
                "The bust theft did not advance The Elven Maiden or persist after reload")
        require(not state["native_crime"]["incidents"], "The chapel burglary produced a reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "blocked", "empty", "fixed", "stolen", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the baseline empty recess, repaired stage result, bust theft, and cold reload.")
