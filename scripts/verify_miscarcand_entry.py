"""Verify the approach from Cloud Ruler Temple and Miscarcand's entrance journal."""

import argparse
from math import dist
from pathlib import Path

from verify_miscarcand_stone import QUEST, STONE
from verify_noon_inscription import count, form, load_save, require, verify_events


def check_entry(state, path, stage):
    player = state["player"]
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["stage"] == stage
            and quest["journal"][-1] == {"stage": stage, "entries": [0], "unresolved": False},
            f"{path}: wrong Miscarcand journal")
    require(count(player, STONE) == 0 and player["actor_values"]["health.current"] > 0,
            f"{path}: expected a living player still looking for the stone")
    if stage == 20:
        require(player["cell"] == form(0x0160A4), f"{path}: expected the ruin interior")
    else:
        door = next(r for r in state["references"] if r["key"] == form(0x02EED4))
        require(dist(player["position"][:3], door["position"][:3]) < 250,
                f"{path}: expected the exterior stone door")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("approach", "entered", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, stage in ((args.approach, 10), (args.entered, 20), (args.reloaded, 20)):
        state = load_save(path)
        check_entry(state, path, stage)
    verify_events(args.log, [f"result=teleport ref={form(0x000B77)}", "Fast travelled to Kvatch",
                             f"result=teleport ref={form(0x02EED4)}", f"setstage quest={QUEST} stage=20"])
    print("Verified the exterior approach, stone door, journal and cold reload at Miscarcand.")
