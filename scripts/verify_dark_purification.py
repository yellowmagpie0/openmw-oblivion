"""Verify the seven Purification deaths and Lucien's reward in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


TARGETS = {form(i) for i in (0x25050, 0x250FE, 0x25744, 0x25746, 0x250FD, 0x250FC, 0x25745)}


def inspect(path, expected_dead, rewarded=False):
    return inspect_state(load_save(path), expected_dead, rewarded)


def inspect_state(state, expected_dead, rewarded=False):
    player = state["player"]
    lives = {v["actor"]: v for v in state["native_actor_life"] if v["actor"] in TARGETS}
    require(lives.keys() == TARGETS, "Missing a sanctuary actor")
    require({k for k, v in lives.items() if v["phase"] == 1} == expected_dead
            and all(lives[k]["killer"] == player["reference"] for k in expected_dead),
            f"Unexpected Purification deaths for {expected_dead}")
    quests = {v["quest"]: v for v in state["quests"]}
    contract = quests[form(0x2FF1C)]
    stages = [10] if len(expected_dead) < 7 else [10, 20]
    if rewarded:
        stages.append(100)
    require(contract["running"] != rewarded and contract["stage"] == stages[-1]
            and [v["stage"] for v in contract["journal"]] == stages,
            f"Unexpected Purification journal for {expected_dead}")
    script = next(v for v in state["script_instances"] if v["context"] == form(0x2FF1C)
                  and v["unit"].startswith(form(0xFC108) + "@"))
    require(script["locals"][0]["value"] == (8 if expected_dead == TARGETS else len(expected_dead)),
            "Unexpected Purification counter")
    refs = {v["key"]: v for v in state["references"]}
    require(refs[form(0x32BF5)]["enabled"] == rewarded, "Unexpected Shadowmere state")
    handoff = quests[form(0x30203)]
    require(handoff["stage"] == (10 if rewarded else 0) and handoff["running"] == rewarded,
            "Unexpected dead drop handoff")
    if rewarded:
        require(refs[form(0x51443)]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                "Hero Hill was not revealed")
    values = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return values["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("start", type=Path)
    parser.add_argument("kills", nargs=7, type=Path, help="DarkPurified<ref> campaign saves in play order")
    parser.add_argument("reward", type=Path)
    parser.add_argument("reloaded", type=Path)
    args = parser.parse_args()
    dead = set()
    infamy = inspect(args.start, dead)
    for path in args.kills:
        require(path.stem.startswith("DarkPurified"), f"Unrecognized kill save {path.name}")
        target = form(int(path.stem.removeprefix("DarkPurified"), 16))
        require(target in TARGETS - dead, "Duplicate or unknown quest target")
        dead.add(target)
        require(inspect(path, dead) == infamy, "Unexpected infamy before reporting")
    for path in (args.reward, args.reloaded):
        require(inspect(path, dead, True) == infamy + 1, "Missing reward infamy")
    print("Verified all seven Purification deaths, the report and the restored dead drop assignment.")
