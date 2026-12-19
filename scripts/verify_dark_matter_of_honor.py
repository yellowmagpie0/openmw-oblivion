"""Verify Alval's crouched-strike regression and the Market District handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


ALVAL = form(0x359C4)


def inspect(path, stage, *, at_stump=False):
    return inspect_state(load_save(path), stage, at_stump=at_stump)


def inspect_state(state, stage, *, at_stump=False):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    quests = {quest["quest"]: quest for quest in state["quests"]}
    honor = quests[form(0x2FF22)]
    collected = stage == 100
    require(honor["stage"] == stage and honor["running"] != collected
            and [e["stage"] for e in honor["journal"]] == [s for s in (10, 20, 100) if s <= stage],
            "Unexpected A Matter of Honor journal")
    alval_life = next(v for v in state["native_actor_life"] if v["actor"] == ALVAL)
    if stage == 10:
        require(alval_life["phase"] == 0 and player["cell"] == form(0x302F4), "Expected a living Alval at the inn")
    else:
        require(alval_life["phase"] == 1 and alval_life["killer"] == player["reference"], "Missing Alval's defeat")
        kills = next(v["count"] for v in state["native_death_counts"] if v["base"] == form(0x30196))
        require(kills == 1, "Expected one Alval death result")
        require(all(v["actor"] != ALVAL for v in state["pending_death_events"]), "Alval's death callback remains pending")
    if at_stump or collected:
        stump = refs[form(0x1C5CF)]
        require(count(stump, 15) == (0 if collected else 500) and count(stump, 0x30195) == int(not collected),
                "Unexpected Market District dead drop contents")
        script = next(v for v in state["script_instances"] if v["context"] == stump["key"]
                      and v["unit"].startswith(form(0x3019B) + "@"))
        require([v["value"] for v in script["locals"]] == [1, int(collected)], "Wrong tree stump script flags")
    coldest = quests[form(0x2FF24)]
    require(coldest["stage"] == (10 if collected else 0) and coldest["running"] == collected,
            "Unexpected The Coldest Sleep journal")
    require(count(player, 0x30194) == 1 and count(player, 0x66200) == 1
            and count(player, 0x30195) == int(collected), "Unexpected carried dead drop orders or schedule")
    values = {v["actor"]: v for v in state["native_actor_values"]}
    health = sum(value or 0 for value in values[ALVAL]["values"][8]) if stage == 10 else None
    return count(player, 15), values[player["reference"]]["reputation"]["infamy"], health, player["position"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("meeting", "failed_crouch", "crouched_hit", "crouched_defeat", "standing_defeat",
                 "before_stump", "reward", "reloaded"):
        parser.add_argument(name, type=Path)

    parser.add_argument("--crouched-reloaded", type=Path)
    parser.add_argument("--unarmed-hit", type=Path)
    args = parser.parse_args()
    gold, infamy, initial_health, _ = inspect(args.meeting, 10)
    still_gold, still_infamy, still_health, failed_position = inspect(args.failed_crouch, 10)
    require((still_gold, still_infamy, still_health) == (gold, infamy, initial_health),
            "The pre-fix crouched swings should leave Alval unharmed")
    print(f"Verified {args.failed_crouch.name}", flush=True)
    for path in (args.crouched_hit, args.unarmed_hit):
        if path is None:
            continue
        hit_gold, hit_infamy, hit_health, hit_position = inspect(path, 10)
        require((hit_gold, hit_infamy) == (gold, infamy) and 0 < hit_health < still_health,
                f"The corrected crouched strike should damage a living Alval in {path.name}")
        require(hit_position[:3] == failed_position[:3], f"The crouched comparison moved the player in {path.name}")
        print(f"Verified {path.name} with health {still_health:.3g} -> {hit_health:.3g}", flush=True)
    for path, at_stump in ((args.crouched_defeat, False), (args.crouched_reloaded, False),
                          (args.standing_defeat, False), (args.before_stump, True)):
        if path is None:
            continue
        require(inspect(path, 20, at_stump=at_stump)[:2] == (gold, infamy),
                f"Unexpected gold or Infamy in {path.name}")
        print(f"Verified {path.name}", flush=True)
    for path in (args.reward, args.reloaded):
        require(inspect(path, 100)[:2] == (gold + 500, infamy + 1), f"Unexpected reward in {path.name}")
        print(f"Verified {path.name}", flush=True)
