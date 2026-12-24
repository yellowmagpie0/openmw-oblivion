"""Verify the player's arrival and Martin's reunion at the open Bruma gate."""

import argparse
import math
from pathlib import Path

from verify_bruma_council import CHAPEL, DEFENSE
from verify_noon_inscription import form, load_save, require, verify_events
from verify_ritual_stone import MARTIN, STONE


BATTLEFIELD = form(0x0044F0)


def check_arrival(state, path, *, interrupted=False):
    quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
    refs = {r["key"]: r for r in state["references"]}
    stage = 39 if interrupted else 40
    require(quest["running"] and quest["stage"] == stage and quest["journal"][-1]["stage"] == stage
            and state["player"]["cell"] == BATTLEFIELD, f"{path}: incorrect battlefield journal or player cell")
    if stage == 39:
        require(refs[MARTIN]["cell"] == CHAPEL and not refs[STONE]["enabled"],
                f"{path}: expected the interrupted chapel save")
    else:
        require(refs[MARTIN]["cell"] == BATTLEFIELD and refs[STONE]["enabled"]
                and math.dist(refs[MARTIN]["position"][:3], state["player"]["position"][:3]) < 2800,
                f"{path}: Martin did not rejoin the player after placing the stone")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("player_arrival", "reunion", "reloaded", "recovery_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.player_arrival, args.reunion, args.reloaded):
        state = load_save(path)
        check_arrival(state, path, interrupted=path == args.player_arrival)
    verify_events(args.recovery_log, [f"enable ref={STONE}", f"Native AI package done: actor={MARTIN}",
                                      f"setstage quest={DEFENSE} stage=40"])
    print("Verified both battlefield arrivals and Martin's reunion through a fresh reload.")
