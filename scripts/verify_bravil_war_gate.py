"""Verify the linked war gates and the player's approach and passage into Bravil's inner Wastes."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(outside, inside, citadel, log):
    gates = tuple(map(form, (0x3E63D, 0x3E63F, 0x3E63C)))
    events = [f"result=teleport ref={form(0x3E84F)}"]
    activator = form(0xCCE3)
    for gate in gates:
        events.extend([f"playgroup ref={gate} group=forward played=true",
                       f"activate-script ref={gate} activator={activator}"])
        activator = gate
    verify_events(log, [*events, "Bruma save requested BravilEastWarGate", "Bruma save requested BravilInnerWastes",
                        f"Oblivion gate travel: ref={form(0x3E712)} marker={form(0x4CDC3)}"])
    state = load_save(citadel)
    player = state["player"]
    gate = next(row for row in state["references"] if row["key"] == form(0x26EBE))
    require(player["cell"] == form(0x4C9C0) and math.dist(player["position"][:3], (9, -1475, -154)) < 80
            and gate["custom_state"].get("native.oblivion_gate.door." + form(0x3E712)) == form(0x4CD9D),
            f"{citadel}: incorrect Gore Steeple entrance or door pairing")
    for path, position in ((outside, (72688, 69219, 96)), (inside, (71562, 69040, 298))):
        state = load_save(path)
        player = state["player"]
        require(player["cell"] == form(0x3E5A7) and math.dist(player["position"][:3], position) < 150
                and player["actor_values"]["health.current"] > 0,
                f"{path}: incorrect side of the eastern war gate")
        scripts = {row["context"]: row for row in state["script_instances"]
                   if row["unit"] == form(0x9C240) + "@oblivion.esm/object/unit=0"}
        # OblivionBridgeRuinGate01Script starts with the activated and open locals.
        require(all([v["value"] for v in scripts[gate]["locals"][:2]] == [1, 1] for gate in gates),
                f"{path}: a war gate was still closed")
        quest = next(row for row in state["quests"] if row["quest"] == QUEST)
        gate = next(row for row in state["references"] if row["key"] == form(0x26EBE))
        require(quest["running"] and quest["journal"][-1]["stage"] == 26 and counters(state) == [3, 26, 0, 3]
                and gate["custom_state"].get("native.oblivion_gate.partner") == form(0x3C9FA)
                and not gate["custom_state"].get("obscript.destroyed"), f"{path}: incorrect Bravil gate or request")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("outside", "inside", "citadel", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified all three linked war gates opened and the player reached the Gore Steeple.")
