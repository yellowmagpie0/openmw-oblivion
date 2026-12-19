"""Check Havilstein's defeat, the Nornal dead drop and the independent resave."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


HAVILSTEIN, CHEST, NORNAL, MARKER = map(form, (0x188F44, 0x1755B, 0x1664D, 0x175A9))
COLDEST_SLEEP, KISS_BEFORE_DYING = map(form, (0x2FF24, 0x2FF26))
ORDERS = 0x301AD


def inspect(path, phase):
    return inspect_state(load_save(path), phase, path.name)


def inspect_state(state, phase, label="campaign"):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    stage = (10, 20, 20, 100, 100)[phase]
    defeated = stage >= 20
    collected = stage == 100

    quest = quests[COLDEST_SLEEP]
    require(quest["stage"] == stage and quest["running"] != collected
            and [entry["stage"] for entry in quest["journal"]] == [s for s in (10, 20, 100) if s <= stage],
            f"Unexpected Coldest Sleep journal in {label}")
    next_quest = quests[KISS_BEFORE_DYING]
    require(next_quest["stage"] == (10 if collected else 0) and next_quest["running"] == collected,
            f"Unexpected A Kiss Before Dying handoff in {label}")
    require(refs[HAVILSTEIN]["enabled"] and refs[form(0x66A0E)]["enabled"], "Missing summit actors")
    life = next(v for v in state["native_actor_life"] if v["actor"] == HAVILSTEIN)
    require(life["phase"] == int(defeated) and (not defeated or life["killer"] == player["reference"]),
            f"Unexpected Havilstein life or death credit in {label}")
    if defeated:
        deaths = next(v["count"] for v in state["native_death_counts"] if v["base"] == form(0x301AC))
        require(deaths == 1 and all(v["actor"] != HAVILSTEIN for v in state["pending_death_events"]),
                f"Unexpected Havilstein death callback count in {label}")
        require(refs[MARKER]["enabled"] and refs[MARKER]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                f"Nornal marker is missing in {label}")

    # An unloaded, disabled reference need not have a serialized override yet.
    chest = refs.get(CHEST)
    if defeated or chest is not None:
        require(chest is not None and chest["enabled"] == defeated and chest["cell"] == NORNAL
                and count(chest, ORDERS) == int(not collected) and count(chest, 15) == (0 if collected else 500),
                f"Unexpected Nornal chest contents in {label}")
    require((player["cell"] == NORNAL) == (phase >= 2), f"Unexpected player cell in {label}")
    require(count(player, ORDERS) == int(collected), f"Unexpected carried dead drop orders in {label}")
    stats = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return count(player, 15), stats["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("approach", "defeat", "before_chest", "reward", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy = inspect(args.approach, 0)
    print(f"Verified {args.approach.name}", flush=True)
    for phase, path in enumerate((args.defeat, args.before_chest, args.reward, args.reloaded), 1):
        expected = (gold + 500, infamy + 1) if phase >= 3 else (gold, infamy)
        require(inspect(path, phase) == expected, f"Unexpected gold or Infamy in {path.name}")
        print(f"Verified {path.name}", flush=True)
