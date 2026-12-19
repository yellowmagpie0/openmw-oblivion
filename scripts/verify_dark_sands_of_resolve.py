"""Verify that the stolen hourglass triggers Celedaen's scripted death once."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, succeeded):
    return inspect_state(load_save(path), succeeded)


def inspect_state(state, succeeded):
    refs = {ref["key"]: ref for ref in state["references"]}
    player = state["player"]
    celedaen = refs[form(0x36484)]
    require(count(player, 0x2FB3F) == 1 and count(celedaen, 0x2FB3F) == 0,
            "The Sands of Resolve did not transfer to the player")
    quest = next(q for q in state["quests"] if q["quest"] == form(0x7BF2))
    stages = [10, 20, 30] if succeeded else [10, 20]
    require(quest["running"] and quest["stage"] == stages[-1]
            and [entry["stage"] for entry in quest["journal"]] == stages, "Unexpected wizard contract stage")
    require(refs[form(0x31B44)]["enabled"] == succeeded, "Unexpected Chorrol dead drop state")
    instance = next(v for v in state["script_instances"] if v["context"] == quest["quest"]
                    and v["unit"].startswith(form(0xC489E) + "@"))
    require(instance["locals"][0]["value"] == 2, "The quest did not consume the hourglass transfer event")
    life = next(v for v in state["native_actor_life"] if v["actor"] == celedaen["key"])
    require(life["phase"] == int(succeeded) and life["killer"] != player["reference"],
            "Unexpected Celedaen death or player attribution")
    deaths = next((v["count"] for v in state["native_death_counts"] if v["base"] == celedaen["base"]), 0)
    require(deaths == int(succeeded), "Celedaen's death count did not match the contract")
    require(all(v["actor"] != celedaen["key"] for v in state["pending_death_events"]),
            "Celedaen's death event was not consumed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before_fix", "defeated", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, succeeded in ((args.before_fix, False), (args.defeated, True), (args.reloaded, True)):
        inspect(path, succeeded)
        print(f"Verified {path.name}", flush=True)
