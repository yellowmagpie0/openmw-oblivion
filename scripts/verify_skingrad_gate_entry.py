"""Verify the walk from Castle Skingrad and passage into the gate requested by Hassildor."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def check_gate_landings(gate, pending, expected_counters, landings):
    for path, cell, position, partner in landings:
        state = load_save(path)
        player = state["player"]
        require(player["cell"] == form(cell) and math.dist(player["position"][:3], position) < 180
                and player["actor_values"]["health.current"] > 0, f"{path}: incorrect player landing")
        ref = next(r for r in state["references"] if r["key"] == gate)
        require(ref["enabled"] and not ref["deleted"] and not ref["custom_state"].get("obscript.destroyed")
                and ref["custom_state"].get("native.oblivion_gate.partner") == partner, f"{path}: wrong gate state")
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        require(quest == pending and counters(state) == expected_counters, f"{path}: city aid state changed")


def verify(request, approach, log, inside):
    gate = form(0x270F8)
    source = load_save(request)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(pending["journal"][-1]["stage"] == 22 and source["player"]["cell"] == form(0x27D59),
            f"{request}: expected Hassildor's gate request in County Hall")
    check_gate_landings(gate, pending, [1, 22, 0, 1], (
        (approach, 0x807A, (-50863, 2395, 7920), None),
        (inside, 0x2DE1D, (67068, 68800, 154), form(0x91CA2)),
    ))
    verify_events(log, [f"result=teleport ref={form(0x288F6)}", f"result=teleport ref={form(0x1C83F)}",
                        f"Oblivion gate travel: ref={gate} marker={form(0x32433)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("request", "approach", "log", "inside"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the castle departure, Skingrad gate and arrival in Oblivion.")
