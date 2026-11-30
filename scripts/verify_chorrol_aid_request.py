"""Verify Jauffre's request, the Chorrol audience and the walk to the city gate site."""
import argparse
import math
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


QUEST = form(0x1E72D)
ALLIES = tuple(map(form, (0x26F27, 0x3E470, 0x3E46F)))


def check(path, stages):
    state = load_save(path)
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["completed_stages"] == stages and quest["stage"] == stages[-1],
            f"{path}: unexpected Allies for Bruma stages")
    require([entry["stage"] for entry in quest["journal"]] == stages, f"{path}: missing journal entry")
    refs = {r["key"]: r for r in state["references"]}
    require(all(not refs[key]["enabled"] for key in ALLIES), f"{path}: Chorrol has already sent aid")
    return state["player"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("briefing", "audience", "approach", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check(args.briefing, [10])
    player = check(args.audience, [10, 24])
    require(player["cell"] == form(0x2898F), "Expected Chorrol Castle Great Hall")
    player = check(args.approach, [10, 24])
    require(math.dist(player["position"][:3], (-62943, 84015, 14558)) < 1100,
            "Expected the player on the approach to the Chorrol Oblivion Gate")
    verify_events(args.log, ["Fast travelled to Castle Chorrol", f"result=teleport ref={form(0x90E)}",
                             f"setstage quest={QUEST} stage=24", f"info={form(0x270ED)} choices=",
                             f"result=teleport ref={form(0x2A908)}", f"result=teleport ref={form(0x2D89)}"])
    print("Verified the audience, Chorrol's outstanding request and the approach to its Oblivion Gate.")
