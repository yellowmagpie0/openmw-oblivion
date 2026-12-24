"""Verify Martin receives the stone and sends the player to the Countess of Bruma."""

import argparse
from pathlib import Path

from verify_miscarcand_stone import QUEST, SCRIPT, STONE
from verify_noon_inscription import count, form, load_save, require, verify_events


DEFENSE = form(0x01E72F)


def fame(state):
    return next(a["reputation"]["fame"] for a in state["native_actor_values"]
                if a["actor"] == state["player"]["reference"])


def check_assignment(state, path, original_fame):
    quests = {q["quest"]: q for q in state["quests"]}
    completed, defense = quests[QUEST], quests[DEFENSE]
    require(not completed["running"] and completed["stage"] == 100
            and {25, 26, 27, 30, 40, 100}.issubset(completed["completed_stages"]),
            f"{path}: missing the Great Hall conversation or delivery")
    require(defense["running"] and defense["stage"] == 10
            and defense["journal"][-1] == {"stage": 10, "entries": [0, 1], "unresolved": False},
            f"{path}: missing Martin's assignment to inform the Countess")
    require(count(state["player"], STONE) == 0 and not any(s["unit"] == SCRIPT for s in state["script_instances"])
            and (original_fame is None or fame(state) == original_fame + 2), f"{path}: incorrect delivery or fame")
    require({form(0x0270FF), form(0x027103)} <= set(state["spoken_dialogue_infos"]),
            f"{path}: missing Martin's dialogue")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "assigned", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = load_save(args.before)
    require(count(before["player"], STONE) == 1 and before["player"]["cell"] == form(0x0313AE),
            "Expected the player to carry the stone into the Great Hall")
    original_fame = fame(before)
    for path in (args.assigned, args.reloaded):
        state = load_save(path)
        check_assignment(state, path, original_fame)
    verify_events(args.log, ["Fast travelled to Cloud Ruler Temple", f"result=teleport ref={form(0x031494)}",
                             *(f"setstage quest={QUEST} stage={stage}" for stage in (25, 26, 27, 40)),
                             f"removeitem owner={before['player']['reference']} item={form(STONE)} count=1",
                             f"setstage quest={QUEST} stage=100", f"setstage quest={DEFENSE} stage=10"])
    print("Verified the Great Welkynd Stone delivery, fame and Defense of Bruma assignment through reload.")
