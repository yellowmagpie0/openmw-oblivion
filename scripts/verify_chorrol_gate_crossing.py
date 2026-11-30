"""Verify both sides of the Chorrol gate and a return trip from a cold save."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events


GATE = form(0x270F7)
RETURN_GATE = form(0x91CA1)


def check(path, paired, cell, landing, tolerance):
    state = load_save(path)
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["completed_stages"] == [10, 24], f"{path}: incorrect aid request")
    player = state["player"]
    require(player["cell"] == form(cell) and math.dist(player["position"][:3], landing) < tolerance,
            f"{path}: wrong gate landing")
    gate = next(r for r in state["references"] if r["key"] == GATE)
    require(gate["enabled"] and not gate["deleted"] and not gate["custom_state"].get("obscript.destroyed"),
            f"{path}: gate unavailable")
    require(gate["custom_state"].get("native.oblivion_gate.partner") == (RETURN_GATE if paired else None),
            f"{path}: incorrect saved gate pairing")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "inside", "returned", "entry_log", "return_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    # The source is within activation range. The landing markers may settle slightly onto the ground.
    check(args.source, False, 0xF329, (-62943, 84015, 14558), 160)
    check(args.inside, True, 0x3F575, (67383, 65061, 352), 100)
    check(args.returned, True, 0xF329, (-62944, 83993, 14563), 100)
    for log, gate, marker in ((args.entry_log, GATE, 0x48A41), (args.return_log, RETURN_GATE, 0x188770)):
        verify_events(log, [f"Oblivion gate travel: ref={gate} marker={form(marker)}"])
    print("Verified entry into the Wastes and return to the original Chorrol gate after restarting.")
