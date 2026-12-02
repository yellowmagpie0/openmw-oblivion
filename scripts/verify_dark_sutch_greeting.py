"""Check the Fort Sutch guards' interrupted packages before and after loading a blocked save."""

import argparse
from math import dist
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def positions(path, blocked):
    state = load_save(path)
    player = state["player"]["reference"]
    quest = next(row for row in state["quests"] if row["quest"] == form(0x253BD))
    require(quest["stage"] == 15, f"Player was detected in {path.name}")
    actors = {row["actor"]: row for row in state["actor_ai"]}
    observers = {row["observer"]: row for row in state["detection_vectors"] if row["target"] == player}
    positions = []
    for ref, package in ((0x314DC, 0x32669), (0x314DE, 0x3266A)):
        actor = actors[form(ref)]
        detection = observers[form(ref)]
        require(actor["package"] == form(package) and actor["has_destination"]
                and actor["cell"] == form(0x30FCE), f"Missing mercenary assignment in {path.name}")
        require(not detection["detected"], f"Detected by {form(ref)} in {path.name}")
        if blocked:
            require(detection["line_of_sight"] and actor["target"] == player and actor["phase"] == 9,
                    f"Missing original greeting block in {path.name}")
        else:
            require(actor["target"] != player and actor["phase"] != 9,
                    f"Mercenary is still greeting the player in {path.name}")
        positions.append(actor["last_valid_position"][:3])
    return positions


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("blocked", type=Path)
    parser.add_argument("resumed", type=Path)
    args = parser.parse_args()
    before = positions(args.blocked, True)
    after = positions(args.resumed, False)
    for start, end in zip(before, after):
        require(dist(start, end) > 128, "Mercenary stayed in the blocked passage")
    print("Both undetected mercenaries resumed their assigned routes from the blocked save.")
