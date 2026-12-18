"""Verify the detected Bad Medicine route from Fort Sutch Abbey to Whodunit?."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, stage, next_contract=False):
    return inspect_state(load_save(path), stage, next_contract)


def inspect_state(state, stage, next_contract=False, *, escaped=False):
    player = state["player"]
    quests = {quest["quest"]: quest for quest in state["quests"]}
    medicine = quests[form(0x253BD)]
    stages = [value for value in (10, 12, 15, 35, 40, 100) if value <= stage]
    require(medicine["stage"] == stage and medicine["running"] == (stage < 100)
            and medicine["completed_stages"] == stages and [entry["stage"] for entry in medicine["journal"]] == stages,
            f"Unexpected Bad Medicine journal at stage {stage}")
    life = next(actor for actor in state["native_actor_life"] if actor["actor"] == form(0x314DD))
    require((life["phase"] != 0) == (stage >= 40)
            and life["killer"] == (player["reference"] if stage >= 40 else "null"),
            f"Unexpected Roderick death state at stage {stage}")
    if escaped:
        require(stage == 40 and player["cell"] == form(0xA81E), "Unexpected abbey exit")
    elif stage < 100:
        require(player["cell"] == form(0x30FCE), "Player is outside Fort Sutch")
    cabinet = next(ref for ref in state["references"] if ref["key"] == form(0x31014))
    require(count(player, 0x30FD6) == 1 and count(cabinet, 0x30FD7) == 1 and count(cabinet, 0x30FD6) == 0,
            "Unexpected medicine exchange on the detected route")
    require(count(player, 0x3489F) == 0, "Unexpected bonus finery")
    if stage == 100:
        require(quests[form(0x253BE)]["stage"] == (100 if next_contract else 10), "Missing Ocheeva handoff")
    if next_contract:
        require(quests[form(0x253BF)]["running"] and quests[form(0x253BF)]["stage"] == 10, "Missing Whodunit?")
    values = next(actor for actor in state["native_actor_values"] if actor["actor"] == player["reference"])
    return count(player, 0xF), values["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entered", "seen", "killed", "rewarded", "handoff", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    inspect(args.entered, 15)
    inspect(args.seen, 35)
    gold, infamy = inspect(args.killed, 40)
    for path, next_contract in ((args.rewarded, False), (args.handoff, True), (args.reloaded, True)):
        require(inspect(path, 100, next_contract) == (gold + 50, infamy + 1),
                f"Unexpected reward or infamy in {path.name}")
    print("Verified the abbey route, detection, Roderick’s death, regular reward and restored Whodunit? handoff.")
