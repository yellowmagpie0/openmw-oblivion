"""Verify the King's key, the pressure-plate shortcut and the return to the surface."""

import argparse
from math import dist
from pathlib import Path

from verify_miscarcand_stone import QUEST, STONE
from verify_noon_inscription import count, form, load_save, require, verify_events


KING, GATE, EXTERIOR_DOOR = map(form, (0x018138, 0x0C58BA, 0x02EED4))
KEY = 0x0C58B6


def check_escape(state, path, *, before, interior):
    refs = {r["key"]: r for r in state["references"]}
    player = state["player"]
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["stage"] == 30 and count(player, STONE) == 1
            and player["actor_values"]["health.current"] > 0, f"{path}: lost player or quest progress")
    require(count(player, KEY) == int(not before) and count(refs[KING], KEY) == int(before),
            f"{path}: incorrect key ownership")
    require(bool(refs[GATE]["custom_state"].get("locked")) == interior, f"{path}: wrong gate lock state")
    if interior:
        require(player["cell"] == form(0x0160A2), f"{path}: expected Morimath")
    else:
        require(dist(player["position"][:3], refs[EXTERIOR_DOOR]["position"][:3]) < 300,
                f"{path}: expected the player outside the ruins")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "looted", "escaped", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.before, args.looted, args.escaped, args.reloaded):
        state = load_save(path)
        check_escape(state, path, before=path == args.before, interior=path in (args.before, args.looted))
    verify_events(args.log, [f"actor={KING} killer=dynamic:player:0000000000000001",
                             f"result=animated ref={GATE}", f"result=teleport ref={form(0x0162FC)}",
                             f"activate-script ref={form(0x09382C)} activator={form(0x09386C)}",
                             f"activate-script ref={form(0x09382D)} activator={form(0x09382C)}",
                             f"result=teleport ref={form(0x016123)}"])
    print("Verified the King's key, unlocked gate, secret passage and exterior return through reload.")
