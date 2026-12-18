"""Verify Faelian's skooma exchange, private kill, Shadowhunt and Bad Medicine handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, stage, private=False, next_contract=False):
    return inspect_state(load_save(path), stage, private, next_contract)


def inspect_state(state, stage, private=False, next_contract=False, *, direct=False):
    player = state["player"]
    quests = {row["quest"]: row for row in state["quests"]}
    quest = quests[form(0x253BB)]
    stages = [value for value in (10, 18, 19, 20, 25, 40, 100) if value <= stage and not (direct and value in (20, 25))]
    require(quest["stage"] == stage and quest["running"] == (stage < 100)
            and quest["completed_stages"] == stages and [j["stage"] for j in quest["journal"]] == stages,
            f"Incorrect private-kill journal at stage {stage}")
    require(count(player, 0x4E0A9) == int(stage == 20) and count(player, 0x17833) == int(not direct and stage >= 25),
            "Incorrect skooma or house key count")
    if private:
        actor = next(row for row in state["actor_ai"] if row["actor"] == form(0x2F877))
        require(actor["cell"] == player["cell"] == form(0x2C1C3) and 11 <= state["clock"]["hour"] < 17,
                "Faelian and the player did not meet inside Lorkmir’s during his visit")
    life = next(row for row in state["native_actor_life"] if row["actor"] == form(0x2F877))
    require((life["phase"] != 0) == (stage >= 40)
            and life["killer"] == (player["reference"] if stage >= 40 else "null"), "Incorrect death attribution")
    require(count(player, 0x34897) == int(stage == 100), "Incorrect Shadowhunt reward")
    if stage == 100:
        require(quests[form(0x253BC)]["stage"] == (100 if next_contract else 10), "Incorrect handoff journal")
    if next_contract:
        require(quests[form(0x253BD)]["stage"] == 10 and count(player, 0x30FD6) == 1, "Missing poison contract")
    reputation = next(row["reputation"] for row in state["native_actor_values"]
                      if row["actor"] == player["reference"])
    return count(player, 0xF), reputation["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("purchased", "exchanged", "in_house", "killed", "rewarded", "handoff", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy = inspect(args.purchased, 20)
    for path, stage, private in ((args.exchanged, 25, False), (args.in_house, 25, True), (args.killed, 40, True)):
        require(inspect(path, stage, private) == (gold, infamy), f"Unexpected gold or infamy in {path.name}")
    for path, next_contract in ((args.rewarded, False), (args.handoff, True), (args.reloaded, True)):
        require(inspect(path, 100, next_contract=next_contract) == (gold + 50, infamy + 1),
                f"Incorrect gold or infamy after Ocheeva's reward in {path.name}")
    print("Verified the skooma exchange, private kill, Ocheeva’s bonus and restored Bad Medicine contract.")
