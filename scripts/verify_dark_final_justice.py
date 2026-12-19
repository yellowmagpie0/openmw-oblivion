"""Verify Shaleez's defeat and the scripted Fort Redman reward."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, stage, *, at_coffin=False):
    return inspect_state(load_save(path), stage, at_coffin=at_coffin)


def inspect_state(state, stage, *, at_coffin=False):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    justice = quests[form(0x2FF20)]
    collected = stage == 100
    require(justice["stage"] == stage and justice["running"] != collected
            and [e["stage"] for e in justice["journal"]] == [s for s in (10, 20, 100) if s <= stage],
            "Unexpected Final Justice journal")
    if stage == 10:
        require(player["cell"] == form(0x30059), "Expected Bendu inside the Flooded Mine")
    else:
        actor = next(v for v in state["native_actor_life"] if v["actor"] == form(0x3018F))
        require(actor["phase"] == 1 and actor["killer"] == player["reference"], "Missing Shaleez's defeat")
        require(refs[form(0x174FA)]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                "Fort Redman remains hidden")
    if at_coffin or collected:
        coffin = refs[form(0x1922A)]
        expected = ((15, 500), (0x30194, 1), (0x66200, 1))
        require(all(count(coffin, item) == (0 if collected else quantity) for item, quantity in expected),
                "Unexpected Fort Redman coffin contents")
        script = next(v for v in state["script_instances"] if v["context"] == coffin["key"]
                      and v["unit"].startswith(form(0x30193) + "@"))
        require([v["value"] for v in script["locals"]] == [1, int(collected)],
                "Unexpected Fort Redman stocking or pickup flag")
    honor = quests[form(0x2FF22)]
    require(honor["stage"] == (10 if collected else 0) and honor["running"] == collected,
            "Wrong A Matter of Honor stage")
    require(count(player, 0x30146) == 1
            and all(count(player, item) == int(collected) for item in (0x30194, 0x66200)),
            "Unexpected dead drop orders or schedule")
    if collected:
        require(refs[form(0x359C4)]["enabled"], "Alval Uvani remains disabled")
    stats = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return count(player, 15), stats["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entrance", "defeat", "before_coffin", "reward", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy = inspect(args.entrance, 10)
    for path, at_coffin in ((args.defeat, False), (args.before_coffin, True)):
        require(inspect(path, 20, at_coffin=at_coffin) == (gold, infamy),
                f"Unexpected gold or Infamy in {path.name}")
        print(f"Verified {path.name}", flush=True)
    for path in (args.reward, args.reloaded):
        require(inspect(path, 100) == (gold + 500, infamy + 1), f"Unexpected reward in {path.name}")
        print(f"Verified {path.name}", flush=True)
