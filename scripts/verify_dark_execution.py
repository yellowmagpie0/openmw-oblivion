"""Verify the prison contract, Scales bonus, inventory callbacks and next contract in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, rewarded, carried, next_contract=False):
    return verify_state(load_save(path), rewarded, carried, next_contract)


def verify_state(state, rewarded, carried, next_contract=False):
    player = state["player"]
    quests = {row["quest"]: row for row in state["quests"]}
    contract = quests[form(0x239E1)]
    stages = [10, 20, 40] + ([100] if rewarded else [])
    require(contract["completed_stages"] == stages and contract["running"] != rewarded
            and [row["stage"] for row in contract["journal"]] == stages, "Prison contract journal changed")
    script = next(row for row in state["script_instances"] if row["context"] == contract["quest"]
                  and row["unit"].startswith(form(0x2E5DD) + "@"))
    require(script["locals"][0]["value"] == 0, "A prison guard death was counted")
    life = {row["actor"]: row for row in state["native_actor_life"]}
    require(life[form(0x2DF7B)]["phase"] != 0 and life[form(0x2DF7B)]["killer"] == player["reference"],
            "Valen Dreth was not killed by the player")
    for guard in (0x45F80, 0x4F61E, 0x950CE, 0x950D1, 0x950D3, 0x950D4, 0x95333):
        if form(guard) in life:
            require(life[form(guard)]["phase"] == 0, "A prison guard died")
    require(count(player, 0x918FD) == int(carried), "Incorrect Scales inventory count")
    require((form(0xC5988) in state.get("player_scripted_abilities", [])) == carried,
            "Scales ability does not match the carried item")
    if rewarded:
        item_script = [s for s in state["script_instances"] if s["unit"].startswith(form(0x177A33) + "@")]
        if carried:
            owner = next(i["script_owner"] for i in player["inventory"] if i["base"] == form(0x918FD))
            require(owner and owner.startswith("dynamic:inventory-script:"), "Missing Scales inventory owner")
        else:
            loose = [r for r in state["references"] if r["base"] == form(0x918FD) and not r["deleted"]
                     and r["dropper"] == player["reference"]]
            require(len(loose) == 1, "Missing dropped Scales")
            owner = loose[0]["key"]
        require(len(item_script) == 1 and item_script[0]["context"] == owner
                and item_script[0]["locals"][0]["value"] == int(carried), "Scales script identity or locals changed")
    if next_contract:
        require(quests[form(0x23DD7)]["stage"] == 100 and quests[form(0x253B9)]["stage"] == 10
                and all(count(player, item) == 1 for item in (0x28277, 0x28276)),
                "The Assassinated Man handoff is incomplete")
    stats = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    return (count(player, 0xF), stats["reputation"]["infamy"], [stats["values"][i][2] for i in (0, 1, 3, 6)])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before_report", "rewarded", "dropped", "recovered", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy, modifiers = verify(args.before_report, False, False)
    for path, carried in ((args.rewarded, True), (args.dropped, False), (args.recovered, True), (args.reloaded, True)):
        actual = verify(path, True, carried, path == args.reloaded)
        require(actual == (gold + 50, infamy + 1, [v + d * carried for v, d in zip(modifiers, (2, 2, 2, -2))]),
                f"Prison reward or Scales attribute changes differ in {path.name}")
    print("Verified Valen's death, guard bonus, Scales drop and recovery, and the Chorrol handoff across restart.")
