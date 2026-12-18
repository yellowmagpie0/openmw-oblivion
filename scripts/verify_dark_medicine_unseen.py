"""Verify the undetected Bad Medicine exchange and its Sanctuary reward across a restart."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def locals_for(state, context, script):
    instance = next(row for row in state["script_instances"] if row["context"] == form(context)
                    and row["unit"].startswith(form(script) + "@"))
    return [local["value"] for local in instance["locals"]]


def inspect(path, stage, *, exchanged=False, inside=False, reported=False, next_contract=False):
    return inspect_state(load_save(path), stage, exchanged=exchanged, inside=inside,
                         reported=reported, next_contract=next_contract)


def inspect_state(state, stage, *, exchanged=False, inside=False, reported=False, next_contract=False):
    player = state["player"]
    quests = {row["quest"]: row for row in state["quests"]}
    quest = quests[form(0x253BD)]
    history = [s for s in (10, 12, 15, 30, 100) if s <= stage]
    require(quest["stage"] == stage and quest["running"] == (stage != 100)
            and quest["completed_stages"] == history and [e["stage"] for e in quest["journal"]] == history,
            f"Unexpected Bad Medicine journal at stage {stage}")
    if inside:
        expected_cells = (0x30FCE,)
    elif reported:
        expected_cells = (0x25031, 0x4B94F, 0x4CF47)
    else:
        expected_cells = (0xA7FE, 0xA81E)
    require(player["cell"] in map(form, expected_cells), f"Unexpected location at stage {stage}")
    require(locals_for(state, 0x253BD, 0x314E0)[:3] == [0, 0, 1],
            f"Roderick was killed or a mercenary saw Bendu at stage {stage}")
    require(locals_for(state, 0x2F29C, 0x26E66)[4:6] == [1, 8],
            f"Fort conversation did not finish at stage {stage}")
    cabinet = next(ref for ref in state["references"] if ref["key"] == form(0x31014))
    require(locals_for(state, 0x31014, 0x30FD3)[0] == int(exchanged)
            and count(player, 0x30FD6) == int(not exchanged) and count(cabinet, 0x30FD6) == int(exchanged)
            and count(player, 0x30FD7) == int(exchanged) and count(cabinet, 0x30FD7) == int(not exchanged),
            f"Unexpected cabinet contents or bottle transfer at stage {stage}")
    life = next(row for row in state["native_actor_life"] if row["actor"] == form(0x314DD))
    require(life["phase"] == 0 and life["killer"] == "null", f"Unexpected direct kill at stage {stage}")
    require(count(player, 0x3489F) == int(reported), f"Incorrect The Deceiver’s Finery count at stage {stage}")
    if reported:
        require(quests[form(0x253BE)]["stage"] == (100 if next_contract else 10),
                f"Missing report to Ocheeva at stage {stage}")
    if next_contract:
        require(quests[form(0x253BF)]["stage"] == 10 and quests[form(0x253BF)]["running"],
                "Missing Whodunit? handoff")
    owner = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    return count(player, 0xF), owner["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for label in ("before_exchange", "poisoned", "escaped", "rewarded", "handoff", "reloaded"):
        parser.add_argument(label, type=Path)
    args = parser.parse_args()
    gold, infamy = inspect(args.before_exchange, 15, inside=True)
    for path, inside in ((args.poisoned, True), (args.escaped, False)):
        require(inspect(path, 30, exchanged=True, inside=inside) == (gold, infamy),
                f"Unexpected payment before the Sanctuary report in {path.name}")
    for path, accepted in ((args.rewarded, False), (args.handoff, True), (args.reloaded, True)):
        require(inspect(path, 100, exchanged=True, reported=True, next_contract=accepted) == (gold + 50, infamy + 1),
                f"Unexpected payment or infamy in {path.name}")
    print("Verified the mercenary conversation, unseen exchange and escape, The Deceiver’s Finery, and restored handoff.")
