"""Verify the middle-trail fights and the descent to the ledge in Cheydinhal's second cave."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(entrance, ledge, log):
    player = "dynamic:player:0000000000000001"
    trail_enemies = [form(v) for v in (0x37A33, 0x7B8C1, 0x26198)]
    cave_enemies = [form(v) for v in (0x9C3C2, 0x165C91)]
    verify_events(log, ["Loading saved game 'CheydinhalMiddleTrail'",
                        *(f"actor={actor} killer={player}" for actor in trail_enemies),
                        f"result=teleport ref={form(0x3AB05)}", "Bruma save requested CheydinhalSecondCave\n",
                        *(f"actor={actor} killer={player}" for actor in cave_enemies),
                        "Bruma save requested CheydinhalSecondCaveLedge"])
    for path, point, defeated in ((entrance, (688, -792, 1645), trail_enemies),
                                  (ledge, (-610, -1080, 1265), trail_enemies + cave_enemies)):
        state = load_save(path)
        life = {row["actor"]: row for row in state["native_actor_life"]}
        require(all(life[actor]["phase"] == 1 and life[actor]["killer"] == player for actor in defeated),
                f"{path}: missing credited kill")
        require(state["player"]["cell"] == form(0x3B59D) and state["player"]["actor_values"]["health.current"] > 0
                and math.dist(state["player"]["position"][:3], point) < 130, f"{path}: wrong cave landing")
        quest = next(q for q in state["quests"] if q["quest"] == form(0x31B77))
        require(quest["running"] and quest["completed_stages"] == [13, 20, 30, 40, 45]
                and counters(state) == [5, 30, 0, 5], f"{path}: unexpected rescue or aid progression")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entrance", "ledge", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified five credited kills and both landings in Cheydinhal's second cave.")
