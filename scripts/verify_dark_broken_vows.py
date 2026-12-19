"""Verify J'Ghasta's defeat, guard exemption and the Old Bridge handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, stage, *, missing_stock=False):
    return inspect_state(load_save(path), stage, missing_stock=missing_stock)


def inspect_state(state, stage, *, missing_stock=False):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    vows = quests[form(0x2FF1E)]
    collected = stage == 100
    expected = [step for step in (10, 20, 100) if step <= stage]
    require(vows["stage"] == stage and vows["running"] != collected
            and [v["stage"] for v in vows["journal"]] == expected, "Unexpected Broken Vows journal")
    player_base = next(v for v in state["native_actor_bases"] if v["base"] == form(7))
    require(dict(player_base["factions"]).get(form(0x64F47), -1) == (0 if stage == 10 else -1),
            "Unexpected Broken Vows guard exemption")
    if stage >= 20:
        actor = next(v for v in state["native_actor_life"] if v["actor"] == form(0x30149))
        require(actor["phase"] == 1 and actor["killer"] == player["reference"], "Missing J'Ghasta's defeat")
        marker = refs[form(0x51F87)]
        require(marker["custom_state"].get("native.map_marker.reveal", 0) & 1, "Old Bridge was not revealed")
    box = refs.get(form(0x191F4))
    require(bool(box and box["enabled"]) == (stage >= 20), "Unexpected Old Bridge box enable state")
    if stage >= 20:
        stocked = not collected and not missing_stock
        require(count(box, 0x30146) == int(stocked)
                and count(box, 15) == (500 if stocked else 0), "Unexpected Old Bridge contents")
    justice = quests[form(0x2FF20)]
    require(justice["stage"] == (10 if collected else 0) and justice["running"] == collected, "Wrong Final Justice stage")
    if collected:
        mine = refs[form(0x1752D)]
        require(mine["custom_state"].get("locked") is False, "The Flooded Mine remains locked")
        require(refs[form(0x1752E)]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                "The Flooded Mine was not revealed")
    require(count(player, 0x2FB3B) == 1 and count(player, 0x30146) == int(collected and not missing_stock),
            "Wrong dead drop orders")
    stats = next(v for v in state["native_actor_values"] if v["actor"] == player["reference"])
    return count(player, 15), stats["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("training", "defeat", "before_box", "reward", "reloaded"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--broken-arrival", type=Path, help="Original failure save at the Old Bridge")
    args = parser.parse_args()
    gold, infamy = inspect(args.training, 10)
    for path in (args.defeat, args.before_box):
        require(inspect(path, 20) == (gold, infamy), f"Unexpected gold or Infamy in {path.name}")
        print(f"Verified {path.name}", flush=True)
    for path in (args.reward, args.reloaded):
        require(inspect(path, 100) == (gold + 500, infamy + 1), f"Unexpected gold or Infamy in {path.name}")
        print(f"Verified {path.name}", flush=True)
    if args.broken_arrival:
        require(inspect(args.broken_arrival, 100, missing_stock=True) == (gold, infamy + 1),
                "Baseline did not advance at the empty box")
        print(f"Verified missing stock in {args.broken_arrival.name}", flush=True)
