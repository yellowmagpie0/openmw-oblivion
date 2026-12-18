"""Verify the stowaway route, captain's death and level-one Black Band across a restart."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, rewarded):
    verify_state(load_save(path), rewarded)


def verify_state(state, rewarded):
    player = state["player"]
    quests = {q["quest"]: q for q in state["quests"]}
    contract = quests[form(0x232CF)]
    stages = [10, 25, 26, 30] + ([100] if rewarded else [])
    require(contract["completed_stages"] == stages, "Unexpected pirate contract stages")
    require(contract["running"] != rewarded, "Incorrect pirate contract running state")
    require([entry["stage"] for entry in contract["journal"]] == stages, "Incomplete pirate journal")
    captain = next(actor for actor in state["native_actor_life"] if actor["actor"] == form(0x49356))
    require(captain["phase"] != 0 and captain["killer"] == player["reference"], "Captain death credit lost")
    require(count(player, 0x2FDDB) == int(rewarded), "Incorrect Black Band count")
    if rewarded:
        require(quests[form(0x232D0)]["stage"] == 10, "Blood of the Damned did not start")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before_report", "rewarded", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.before_report, False)
    for checkpoint in (args.rewarded, args.reloaded):
        verify(checkpoint, True)
    print("Verified A Watery Grave and the Black Band reward across a restart.")
