"""Verify a single heirloom passes through Alessia's midnight and morning routines."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_turn_in import HEIRLOOM
from verify_thieves_guild_recruitment import quest, reference

COUNTESS = form(0x35334)
JEWELRY_BOX = form(0xA0EF)
RING = 0x35E95
DEPOSIT = form(0xA0F0)
RETRIEVE = form(0xA0F1)
SLEEP = form(0xACE05)


def alessia_ai(state):
    return next(actor for actor in state["actor_ai"] if actor["actor"] == COUNTESS)


def ring_locations(state):
    return (
        count(reference(state, COUNTESS), RING),
        count(reference(state, JEWELRY_BOX), RING),
        count(state["player"], RING),
    )


def verify_morning(state):
    require(7 <= state["clock"]["hour"] < 8 and alessia_ai(state)["package"] != RETRIEVE
            and ring_locations(state) == (1, 0, 0)
            and any(item["base"] == form(RING) and item["equipped_slots"]
                    for item in reference(state, COUNTESS)["inventory"]),
            "The Countess should wear the single ring again after 7 a.m.")


def verify_course(stalled, after_midnight, at_six, after_seven, missed, before_repeat, after_repeat, repeat_morning):
    old_ai = alessia_ai(stalled)
    require(stalled["clock"]["hour"] < 1 and old_ai["package"] == DEPOSIT
            and old_ai["schedule_window"]["duration_hours"] == 24
            and ring_locations(stalled) == (1, 0, 0),
            "The old save must show the Countess still holding the ring after midnight")
    require(after_midnight["clock"]["hour"] < 6 and alessia_ai(after_midnight)["package"] == SLEEP
            and ring_locations(after_midnight) == (0, 1, 0),
            "The Countess should leave exactly one ring in the box while sleeping")
    morning = alessia_ai(at_six)
    require(6 <= at_six["clock"]["hour"] < 7 and morning["package"] == RETRIEVE
            and morning["schedule_window"]["duration_hours"] == 1
            and ring_locations(at_six) == (0, 1, 0),
            "The morning visit should leave the ring in the box until the 6 a.m. window ends")
    verify_morning(after_seven)
    missed_ai = alessia_ai(missed)
    require(23 <= missed["clock"]["hour"] < 24 and missed_ai["tier"] == 1
            and missed_ai["package"] != DEPOSIT and ring_locations(missed) == (1, 0, 0),
            "The second-night baseline should skip the deposit despite the saved ring")
    before = alessia_ai(before_repeat)
    require(23 <= before_repeat["clock"]["hour"] < 24 and before["package"] == DEPOSIT
            and before["schedule_window"]["duration_hours"] == 1
            and ring_locations(before_repeat) == (1, 0, 0),
            "The reloaded Countess should retain one ring during the 11 p.m. package")
    require(after_repeat["clock"]["hour"] < 6 and alessia_ai(after_repeat)["package"] == SLEEP
            and ring_locations(after_repeat) == (0, 1, 0),
            "The second deposit should leave exactly one ring in the box")
    verify_morning(repeat_morning)
    for state in (after_midnight, at_six, after_seven, before_repeat, after_repeat, repeat_morning):
        require(quest(state, HEIRLOOM)["running"] and not state["native_crime"]["incidents"],
                "The schedule replay should preserve the active commission and leave no reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("stalled", "after_midnight", "at_six", "after_seven", "missed", "before_repeat", "after_repeat",
                       "repeat_morning"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified that Alessia deposits and retrieves a single ring across the two schedule boundaries.")
