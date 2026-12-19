"""Verify the Draconis gift list, five death results and Skingrad handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


FAMILY = [form(v) for v in (0x34B6, 0x31000, 0x31002, 0x31025, 0x4F130)]


def inspect(path, defeated, collected=False, at_well=False):
    return inspect_state(load_save(path), defeated, collected, at_well)


def inspect_state(state, defeated, collected=False, at_well=False):
    player = state["player"]
    refs = {v["key"]: v for v in state["references"]}
    quests = {v["quest"]: v for v in state["quests"]}
    kin = quests[form(0x3005F)]
    stages = [10, 15]
    if defeated == len(FAMILY):
        stages.append(30)
    if collected:
        stages.append(100)
    require(kin["running"] != collected and kin["stage"] == stages[-1]
            and [entry["stage"] for entry in kin["journal"]] == stages, "Wrong Next of Kin journal")
    dead = {v["actor"] for v in state["native_actor_life"] if v["actor"] in FAMILY and v["phase"] == 1
            and v["killer"] == player["reference"]}
    require(dead == set(FAMILY[:defeated]), "Unexpected credited deaths")
    script = next(v for v in state["script_instances"] if v["context"] == kin["quest"]
                  and v["unit"].startswith(form(0x2DA9) + "@"))
    require(script["locals"][3]["value"] == 1
            and script["locals"][2]["value"] == (6 if defeated == 5 else defeated), "Unexpected family quest counter")
    require(count(player, 0x2DAB) == 1 and count(player, 0x31B2A) == 1
            and count(player, 0x2FB3B) == int(collected), "Unexpected gift list or orders")
    handoff = quests[form(0x2FF1E)]
    require(handoff["stage"] == (10 if collected else 0) and handoff["running"] == collected,
            "Unexpected handoff to the next assignment")
    if collected or at_well:
        well = refs[form(0x31001)]
        require(count(well, 0x2FB3B) == int(not collected) and count(well, 15) == (0 if collected else 500),
                "Unexpected Skingrad well contents")
    if collected:
        jghasta = refs[form(0x30149)]
        require(jghasta["enabled"] and jghasta["cell"] == form(0x661C9), "J'Ghasta is missing from the training room")
        require(refs[form(0x661CB)]["custom_state"].get("locked") is False, "The training room remains locked")
        player_base = next(v for v in state["native_actor_bases"] if v["base"] == form(7))
        require(dict(player_base["factions"]).get(form(0x64F47)) == 0, "Missing Broken Vows guard faction")
    av = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return count(player, 15), av["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("gift_list", "perennia", "matthias", "sibylla", "andreas", "caelia", "before_well", "well", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for defeated, path in enumerate((args.gift_list, args.perennia, args.matthias, args.sibylla, args.andreas, args.caelia)):
        gold, infamy = inspect(path, defeated)
        print(f"Verified {path.name}", flush=True)
    require(inspect(args.before_well, len(FAMILY), at_well=True) == (gold, infamy),
            "Skingrad arrival changed the reward totals")
    print(f"Verified {args.before_well.name}", flush=True)
    for path in (args.well, args.reloaded):
        require(inspect(path, len(FAMILY), True) == (gold + 500, infamy + 1), "Unexpected well reward")
        print(f"Verified {path.name}", flush=True)
