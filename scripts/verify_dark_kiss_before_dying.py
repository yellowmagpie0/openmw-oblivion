"""Verify Ungolim's ambush, Lucien's intervention and the handoff to Anvil."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


UNGOLIM, LUCIEN, KISS, FOLLOWING = map(form, (0x3630C, 0x34B0, 0x2FF26, 0x30060))
PLAZA = form(0x661C)


def inspect(path, stage):
    return inspect_state(load_save(path), stage, path.name)


def inspect_state(state, stage, label="campaign"):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    life = next(v for v in state["native_actor_life"] if v["actor"] == UNGOLIM)
    dead = stage >= 20
    finished = stage == 100
    require(player["cell"] == PLAZA and refs[UNGOLIM]["cell"] == PLAZA, f"Wrong encounter cell in {label}")
    require(life["phase"] == int(dead) and (not dead or life["killer"] == player["reference"]),
            f"Unexpected Ungolim death or killer in {label}")
    if dead:
        require(next(v["count"] for v in state["native_death_counts"] if v["base"] == form(0x301C4)) == 1
                and all(v["actor"] != UNGOLIM for v in state["pending_death_events"]),
                f"Unexpected Ungolim death count or pending callback in {label}")
    else:
        require(any({v["first"], v["second"]} == {UNGOLIM, player["reference"]}
                    for v in state["native_combat_engagements"]), f"Ungolim was not fighting the player in {label}")

    kiss, following = quests[KISS], quests[FOLLOWING]
    stages = [s for s in (10, 20, 100) if s <= stage]
    require(kiss["stage"] == stage and kiss["running"] != finished
            and kiss["completed_stages"] == stages
            and [entry["stage"] for entry in kiss["journal"]] == stages, f"Unexpected contract journal in {label}")
    require(following["stage"] == (10 if finished else 0) and following["running"] == finished,
            f"Unexpected Following a Lead handoff in {label}")
    lucien = refs[LUCIEN]
    require(lucien["enabled"] == dead, f"Unexpected Lucien enable state in {label}")
    if stage == 20:
        require(lucien["cell"] != player["cell"], f"Lucien already reached Bravil in {label}")
    if finished:
        require([entry["stage"] for entry in following["journal"]] == [10],
                f"Missing Anvil investigation journal entry in {label}")
        heard = set(state["spoken_dialogue_infos"])
        require(form(0x36305) in heard and any(form(i) in heard for i in range(0x262D5, 0x262D8))
                and any(form(i) in heard for i in range(0x262D8, 0x262DB)),
                f"Missing Lucien dialogue in {label}")
    stats = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return count(player, 15), stats["reputation"]["infamy"], stats["bounty"]["normal"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ambush", "defeat", "stalled", "handoff", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy, bounty = inspect(args.ambush, 10)
    print(f"Verified {args.ambush.name}", flush=True)
    for path, stage in ((args.defeat, 20), (args.stalled, 20), (args.handoff, 100), (args.reloaded, 100)):
        require(inspect(path, stage) == (gold, infamy + int(stage == 100), bounty),
                f"Unexpected gold, Infamy or bounty in {path.name}")
        print(f"Verified {path.name}", flush=True)
