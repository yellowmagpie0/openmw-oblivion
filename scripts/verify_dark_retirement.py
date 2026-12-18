"""Verify the Rose kill, Imperial Watch desk delivery, bonus and sealed orders in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, stage, *, orders=False):
    return inspect_state(load_save(path), stage, orders=orders)


def inspect_state(state, stage, *, orders=False):
    player = state["player"]
    refs = {row["key"]: row for row in state["references"]}
    quests = {row["quest"]: row for row in state["quests"]}
    contract = quests[form(0x253C1)]
    stages = [s for s in (10, 20, 30, 40, 100) if s <= stage]
    require(contract["stage"] == stage and contract["running"] == (stage < 100)
            and contract["completed_stages"] == stages and [row["stage"] for row in contract["journal"]] == stages,
            f"Unexpected Permanent Retirement journal at stage {stage}")
    phillida = form(0x15EB0)
    life = next(row for row in state["native_actor_life"] if row["actor"] == phillida)
    require(life["phase"] == int(stage >= 20) and count(player, 0x3266D) == int(stage == 10),
            f"Unexpected Rose or life state at stage {stage}")
    if stage == 10:
        actor = next(row for row in state["actor_ai"] if row["actor"] == phillida)
        require(actor["package"] == form(0x1778E6), "Phillida is outside his swim package")
        watch_armor = {form(i) for i in (0x18AE4B, 0x18AE4C, 0x18AE4D, 0x18AE4E, 0x18AE4F, 0x653F7)}
        armor = [row for row in refs[phillida]["inventory"] if row["base"] in watch_armor]
        require(len(armor) == 6 and all(row["equipped_slots"] == 0 for row in armor), "Unexpected swim armor")
    else:
        script = next(row for row in state["script_instances"] if row["context"] == phillida
                      and row["unit"].startswith(form(0x35E0A) + "@"))
        require(script["locals"][1]["value"] == 1, "The Rose hit script did not run")
    require(count(player, 0x1778DB) == int(stage == 30) and count(refs[phillida], 0x1778DB) == int(stage == 20),
            f"Unexpected finger owner at stage {stage}")
    if stage >= 30:
        require(count(player, 0x86967) == 1, "Missing Imperial Watch Office Key")
    if stage >= 40:
        desk = refs[form(0x8696E)]
        require(count(desk, 0x1778DB) == 1 and desk["custom_state"].get("unlocked_with_lockpick"),
                "The successor's desk did not retain the finger")
    if stage == 100:
        base = next(row for row in state["native_actor_bases"] if row["base"] == form(7))
        require(dict(base["factions"])[form(0x2F872)] == 3, "Missing Assassin promotion")
        handoff = quests[form(0x253C2)]
        require(handoff["stage"] == (30 if orders else 10) and count(player, 0x35E03) == int(orders),
                "Unexpected sealed orders or handoff stage")
    if orders:
        item = next(row for row in player["inventory"] if row["base"] == form(0x35E03))
        reader = next(row for row in state["script_instances"] if row["context"] == item["script_owner"]
                      and row["unit"].startswith(form(0x35A96) + "@"))
        require(reader["locals"][0]["value"] == 1 and refs[form(0x2FD77)]["enabled"]
                and refs[form(0x174F6)]["custom_state"].get("native.map_marker.reveal", 0) & 1,
                "The read orders did not reveal Fort Farragut and enable Lucien")
    values = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    return count(player, 0xF), values["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("swim", "hit", "office", "desk", "reward", "orders", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    baseline = inspect(args.swim, 10)
    for path, stage in ((args.hit, 20), (args.office, 30), (args.desk, 40)):
        require(inspect(path, stage) == baseline, f"Unexpected reward before Ocheeva in {path.name}")
    gold, infamy = baseline
    for path, orders in ((args.reward, False), (args.orders, True), (args.reloaded, True)):
        require(inspect(path, 100, orders=orders) == (gold + 550, infamy + 1), f"Unexpected reward in {path.name}")
    print("Verified Permanent Retirement and the sealed orders across seven campaign saves.")
