"""Check the Baenlin accident, Vicente's bonus and the prison handoff in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, rewarded, next_contract):
    return verify_state(load_save(path), rewarded, next_contract)


def verify_state(state, rewarded, next_contract):
    quests = {row["quest"]: row for row in state["quests"]}
    contract = quests[form(0x232D1)]
    stages = [10, 15, 20] + ([100] if rewarded else [])
    require(contract["completed_stages"] == stages and contract["running"] != rewarded,
            "Accidents Happen bonus route or completion state changed")
    require([row["stage"] for row in contract["journal"]] == stages, "Accident journal changed")
    life = {row["actor"]: row for row in state["native_actor_life"]}
    require(life[form(0x2D6DD)]["phase"] != 0 and life[form(0x2D6DD)]["killer"] == "null",
            "Missing scripted death of Baenlin")
    require(life[form(0x2D09F)]["phase"] == 0, "Gromm did not survive")
    player = state["player"]
    require(count(player, 0x347EB) == int(rewarded), "Unexpected level-one Sufferthorn count")
    paper = next(row for row in state["references"] if row["key"] == form(0x738E5))
    require(paper["enabled"] == rewarded, "Accident broadsheet visibility changed")
    if rewarded:
        base = next(row for row in state["native_actor_bases"] if row["base"] == form(7))
        require(dict(base["factions"]).get(form(0x2F872)) == 1, "Missing Slayer promotion")
    if next_contract:
        require(quests[form(0x232D4)]["stage"] == 100 and quests[form(0x239E1)]["stage"] == 10,
                "Prison contract handoff changed")
        require(count(player, 0x4F61A) == 1, "Missing Imperial City Sewers Key")
    return count(player, 0xF)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before_report", "rewarded", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    starting_gold = verify(args.before_report, False, False)
    for checkpoint, accepted in ((args.rewarded, False), (args.reloaded, True)):
        require(verify(checkpoint, True, accepted) == starting_gold + 50, "Incorrect gold reward")
    print("Verified Accidents Happen, contract bonus, promotion and prison handoff across restart.")
