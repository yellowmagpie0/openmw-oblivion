"""Check the player's round trip in the Forbidden Grotto cage."""

import argparse
import re
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events
from verify_paradise_bands import PARADISE


def check_descent(log):
    stages = (62, 65, 66, 67)
    event = f"setstage quest={PARADISE} stage="
    verify_events(log, [event + str(stage) for stage in stages])
    trace = log.read_text(errors="replace")
    positions = re.compile(r"(?:Bruma|Course) player ParadiseGrotto02 \(([^,]+), ([^,]+), ([^)]+)\)")
    descent = [float(z) for _, _, z in positions.findall(trace.split(event + "62", 1)[1].split(event + "65", 1)[0])]
    require(descent and min(descent) < -450, "The occupied cage must reach the lava")


def verify(path, log):
    check_descent(log)
    verify_raised_cage(path)


def verify_raised_cage(path):
    check_raised(load_save(path))


def check_raised(state):
    stages = (62, 65, 66, 67)
    quest = next(q for q in state["quests"] if q["quest"] == PARADISE)
    require(quest["stage"] == 67 and all(s in quest["completed_stages"] for s in stages),
            "Eldamil's next meeting must be in the journal")
    player = state["player"]
    x, y, z = player["position"][:3]
    require(player["cell"] == form(0x3AF13) and abs(x - 160) < 85 and abs(y - 944) < 85 and 55 < z < 95,
            f"The player must return inside the raised cage, found {x:g}, {y:g}, {z:g}")
    movement = next(a for a in state["native_movement"]["actors"] if a["actor"] == player["reference"])
    require(movement["on_ground"] and movement["standing_on"] == form(0x92B15),
            "The raised cage must physically support the player")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("log", type=Path)
    parser.add_argument("--reloaded", type=Path)
    args = parser.parse_args()
    verify(args.save, args.log)
    if args.reloaded:
        verify_raised_cage(args.reloaded)
    print("Verified descent, ascent and the player's final contact with the cage floor.")
