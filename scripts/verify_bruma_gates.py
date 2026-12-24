"""Verify the three lesser gates and the Great Gate open while Martin survives."""

import argparse
from pathlib import Path

from verify_bruma_council import DEFENSE
from verify_noon_inscription import form, load_save, require, verify_events
from verify_ritual_stone import MARTIN


GREAT_GATE = form(0x01E730)


def check_gate(state, path, stage):
    quests = {q["quest"]: q for q in state["quests"]}
    require(quests[DEFENSE]["stage"] == stage and stage in quests[DEFENSE]["completed_stages"],
            f"{path}: wrong siege stage")
    require(state["player"]["actor_values"]["health.current"] > 0, f"{path}: player did not survive")
    require(any(life["actor"] == MARTIN and life["phase"] == 0 for life in state["native_actor_life"]),
            f"{path}: Martin did not survive")
    if stage == 100:
        require(quests[GREAT_GATE]["running"] and quests[GREAT_GATE]["stage"] == 10
                and quests[GREAT_GATE]["journal"][-1]["stage"] == 10, f"{path}: missing Great Gate assignment")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("first", "second", "third", "great", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, stage in zip((args.first, args.second, args.third, args.great), (45, 46, 47, 100)):
        state = load_save(path)
        check_gate(state, path, stage)
    verify_events(args.log, [*(f"setstage quest={DEFENSE} stage={s}" for s in (45, 46, 47, 100)),
                             f"setstage quest={GREAT_GATE} stage=10"])
    print("Verified the three waves, Martin's survival and the Great Gate assignment.")
