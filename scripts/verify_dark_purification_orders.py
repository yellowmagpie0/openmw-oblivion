"""Verify the Fort Farragut gates and Lucien's Purification orders across a restart."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, accepted):
    return inspect_state(load_save(path), accepted)


def inspect_state(state, accepted):
    player = state["player"]
    refs = {r["key"]: r for r in state["references"]}
    quests = {q["quest"]: q for q in state["quests"]}
    bases = {b["base"]: b for b in state["native_actor_bases"]}
    require(player["cell"] == form(0x2FB2C), "Expected Bendu in Fort Farragut")
    for lever, gate in ((0x6BDDD, 0x6BC55), (0x17C7A, 0x2405)):
        require(refs[form(gate)]["custom_state"].get("obscript.last_activator") == form(lever),
                f"Gate {gate:06X} did not retain its lever activation")

    orders, purification = quests[form(0x253C2)], quests[form(0x2FF1C)]
    expected = [10, 20, 30, 100] if accepted else [10, 20, 30]
    require(orders["stage"] == expected[-1] and [e["stage"] for e in orders["journal"]] == expected,
            "Unexpected Of Secret and Shadow journal")
    require(purification["running"] == accepted and purification["stage"] == (10 if accepted else 0),
            "Unexpected Purification stage")
    require(dict(bases[form(7)]["factions"])[form(0x2F872)] == (5 if accepted else 3),
            "Unexpected Brotherhood rank")
    for gift in (0x918F0, 0x9190F):
        require(count(player, gift) == int(accepted), "Unexpected count of Lucien's gifts")
    if accepted:
        for actor in (0x25050, 0x250FE, 0x25744, 0x25746, 0x250FD, 0x250FC, 0x25745):
            base = bases[refs[form(actor)]["base"]]
            require(dict(base["factions"]).get(form(0x7096B)) == 0, f"Missing faction on {actor:06X}")
            if actor in (0x25050, 0x250FE, 0x250FD):
                require(base["essential"] is False, f"Essential flag persisted on {actor:06X}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("gate", "accepted", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, accepted in ((args.gate, False), (args.accepted, True), (args.reloaded, True)):
        inspect(path, accepted)
        print(f"Verified {path.name}", flush=True)
