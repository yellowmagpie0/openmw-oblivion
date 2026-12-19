"""Check Celedaen's direct defeat and the Great Oak dead drop across a restart."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, collected):
    return inspect_state(load_save(path), collected, 666, False)


def inspect_state(state, collected, initial_gold, stolen):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    wizard = quests[form(0x7BF2)]
    stages = [10, 20, 30] + ([100] if collected else [])
    require(wizard["running"] != collected and wizard["stage"] == stages[-1]
            and [entry["stage"] for entry in wizard["journal"]] == stages, "Unexpected wizard journal")
    life = next(v for v in state["native_actor_life"] if v["actor"] == form(0x36484))
    require(life["phase"] == 1 and life["killer"] == (life["actor"] if stolen else player["reference"]), "Wrong Celedaen death")
    sack = refs[form(0x31B44)]
    require(sack["enabled"] and count(sack, 0x31B2A) == int(not collected)
            and count(sack, 15) == (0 if collected else 500), "Unexpected contents of Chorrol sack")
    require(count(player, 15) == (initial_gold + 500 * int(collected)) and count(player, 0x31B2A) == int(collected)
            and count(player, 0x2FB3E) == 1 and count(player, 0x2FB3F) == int(stolen), "Unexpected reward or orders")
    kin = quests[form(0x3005F)]
    require(kin["stage"] == (10 if collected else 0) and kin["running"] == collected,
            "Unexpected Next of Kin handoff")
    if collected:
        mother = refs[form(0x34B6)]
        require(count(mother, 0x2DAB) == 1 and count(mother, 15) == 100, "Missing delivery list or gift money")
        require(refs[form(0x177A3)]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                "Missing Applewatch map reveal")
    values = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return values["reputation"]["infamy"], values["values"][39][2]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before_drop", "reward", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    raw_infamy, modifier = inspect(args.before_drop, False)
    for path in (args.reward, args.reloaded):
        require(inspect(path, True) == (raw_infamy, modifier + 1),
                "Expected the stage result to add one Infamy actor-value modifier")
        print(f"Verified {path.name} against {args.before_drop.name}", flush=True)
