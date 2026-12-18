"""Verify the Summitmist Manor private route and Ocheeva's next contract in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


GUESTS = (0x28B77, 0x28B78, 0x28B75, 0x28B74, 0x28B76)
BLESSING_SKILLS = (14, 26, 31, 30, 28)
ROOMS = (0x28D99, 0x2A414, 0x2A414, 0x27D53, 0x28D99)


def inspect(path, dead, stage, *, alone=False, handoff=False):
    return inspect_state(load_save(path), dead, stage, alone=alone, handoff=handoff)


def inspect_state(state, dead, stage, *, alone=False, handoff=False):
    player = state["player"]
    quests = {row["quest"]: row for row in state["quests"]}
    contract = quests[form(0x253BF)]
    stages = [value for value in (10, 15, 20, 30, 50, 100) if value <= stage]
    require(contract["stage"] == stage and contract["running"] == (stage < 100)
            and contract["completed_stages"] == stages and [row["stage"] for row in contract["journal"]] == stages,
            f"Unexpected Whodunit? journal at stage {stage} with {dead} dead")
    life = {row["actor"]: row for row in state["native_actor_life"]}
    for index, guest in enumerate(GUESTS):
        actor = life[form(guest)]
        require(actor["phase"] == int(index < dead)
                and actor["killer"] == (player["reference"] if index < dead else "null"),
                f"Unexpected life state for {guest:06x} at stage {stage} with {dead} dead")
    if alone:
        actors = {row["actor"]: row for row in state["actor_ai"]}
        require(player["cell"] == form(ROOMS[dead]), f"Wrong room at stage {stage} with {dead} dead")
        present = [guest for guest in GUESTS[dead:] if actors[form(guest)]["cell"] == player["cell"]]
        require(present == [GUESTS[dead]], f"Unexpected living guests at stage {stage} with {dead} dead")
    require(count(player, 0x837D1) == 1, f"Missing Summitmist key at stage {stage} with {dead} dead")
    if stage == 100:
        require(quests[form(0x253C0)]["stage"] == (100 if handoff else 10), "Unexpected Ocheeva handoff")
    if handoff:
        require(quests[form(0x253C1)]["stage"] == 10 and count(player, 0x3266D) == 1,
                "Missing Permanent Retirement or Rose of Sithis")
    values = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    blessings = [row for row in values["passive_abilities"] if row["spell"] == form(0xCBD13)]
    require(len(blessings) == int(stage == 100), f"Unexpected Night Mother's Blessing at stage {stage} with {dead} dead")
    if blessings:
        effects = blessings[0]["effects"]
        require([(row[1], row[2], row[3]) for row in effects]
                == [(int.from_bytes(b"FOSK", "little"), skill, 2) for skill in BLESSING_SKILLS],
                f"Unexpected Fortify Skill effects at stage {stage} with {dead} dead")
    return count(player, 0xF), values["reputation"]["infamy"], tuple(values["values"][i][0] for i in BLESSING_SKILLS)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path, help="Directory containing the five manor encounters")
    for name in ("rewarded", "handoff", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for index, name in enumerate(("Matilde", "Dovesi", "Neville", "Primo", "Nels")):
        inspect(args.campaign / f"Dark{name}Alone.omwsave", index, 20, alone=True)
    gold, infamy, _ = inspect(args.campaign / "DarkNelsKilled.omwsave", 5, 30)
    require(inspect(args.campaign / "DarkManorReleased.omwsave", 5, 30)[:2] == (gold, infamy),
            "Reward changed before reporting to Ocheeva")
    _, _, skills = inspect(args.campaign / "DarkManorAtSanctuary.omwsave", 5, 30)
    rewarded_skills = tuple(value + 2 for value in skills)
    for path, handoff in ((args.rewarded, False), (args.handoff, True), (args.reloaded, True)):
        require(inspect(path, 5, 100, handoff=handoff) == (gold + 50, infamy + 1, rewarded_skills),
                f"Unexpected gold or infamy in {path.name}")
    print("Verified all five private encounters, manor release, reward and restored Permanent Retirement handoff.")
