"""Check Selena's death, the Brotherhood's recruitment trigger and its cold resave."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def verify(state, recruited):
    player = state["player"]
    values = player["actor_values"]
    knife = next(q for q in state["quests"] if q["quest"] == form(0x224EB))
    general = next(i for i in state["script_instances"] if i["context"] == form(0x23DD9))
    require(values.get("crime.murderer", 0) == int(recruited), "Incorrect player murderer flag")
    require(values.get("pc_misc_stat.32", 0) == int(recruited), "Incorrect murder count")
    require(knife["running"] == recruited and knife["stage"] == 0, "Incorrect Knife quest state")
    require(general["locals"][0]["value"] == int(recruited), "Recruitment script did not track the murder")
    life = next(a for a in state["native_actor_life"] if a["actor"] == form(0x3461))
    require(life["phase"] == int(recruited), "Unexpected Selena Orania lifecycle")
    if recruited:
        require(life["killer"] == player["reference"], "Incorrect death attribution")
        lucien = next(r for r in state["references"] if r["key"] == form(0x177D2))
        require(lucien["enabled"] and not lucien["deleted"], "Lucien is unavailable")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "recruited", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(load_save(args.source), False)
    for path in (args.recruited, args.reloaded):
        verify(load_save(path), True)
    print("Verified first murder credit, quest activation, Lucien and the reloaded state.")
