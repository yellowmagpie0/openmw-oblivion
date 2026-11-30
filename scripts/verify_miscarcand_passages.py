"""Verify both wall switches and arrival through the unlocked passages to Morimath."""

import argparse
from pathlib import Path

from verify_miscarcand_stone import QUEST, STONE
from verify_noon_inscription import count, form, load_save, require, verify_events


def verify_arrival(path, cell, switches):
    state = load_save(path)
    player = state["player"]
    require(player["cell"] == form(cell) and player["actor_values"]["health.current"] > 0
            and count(player, STONE) == 0, f"{path}: incorrect arrival")
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["stage"] == 20, f"{path}: unexpected quest progress")
    scripts = {s["context"]: s["locals"] for s in state["script_instances"]}
    for switch, gate in switches:
        locals_ = scripts[form(switch)]
        require(scripts[form(gate)][1] == {"type": "number", "value": 1}
                and {"type": "reference", "value": form(gate)} in locals_,
                f"{path}: switch {switch:06x} did not operate gate {gate:06x}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("sel_vanua", "morimath", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    first, second = (0x014F84, 0x014F7B), (0x014F6D, 0x014F69)
    verify_arrival(args.sel_vanua, 0x0160A3, [first])
    verify_arrival(args.morimath, 0x0160A2, [first, second])
    verify_events(args.log, [f"activate-script ref={form(first[1])} activator={form(first[0])}",
                             f"activate-script ref={form(0x018276)} activator={form(0x094FE9)}",
                             f"result=teleport ref={form(0x0162FF)}",
                             f"activate-script ref={form(second[1])} activator={form(second[0])}",
                             f"result=teleport ref={form(0x016300)}"])
    print("Verified the switches, the pressure plate and the passages into Sel Vanua and Morimath.")
