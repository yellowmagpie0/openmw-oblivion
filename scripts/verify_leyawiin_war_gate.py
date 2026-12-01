"""Verify the Blood Well switch and the walk across Leyawiin's inner bridge."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(outside, inside, log):
    gates = (form(0x4F66B), form(0x4F66C))
    verify_events(log, [f"result=teleport ref={form(door)}" for door in (0x531FB, 0x4BD13, 0x4B6C0)]
                  + [f"playgroup ref={form(0x4F672)} group=forward played=true",
                     f"result=teleport ref={form(0x4BD32)}",
                     f"activate-script ref={gates[0]} activator={form(0xCCE8)}",
                     f"activate-script ref={gates[1]} activator={gates[0]}",
                     "Bruma save requested LeyawiinRightWarGate", "Bruma save requested LeyawiinThroughWarGate",
                     f"Oblivion gate travel: ref={form(0x4BD3D)} marker={form(0x4CDC3)}"])
    for path, cell, position in ((outside, 0x4AEDF, (69658, 64680, 3621)), (inside, 0x4AAE8, (68228, 64624, 3621))):
        state = load_save(path)
        player = state["player"]
        require(player["cell"] == form(cell) and math.dist(player["position"][:3], position) < 150
                and player["actor_values"]["health.current"] > 0 and counters(state) == [4, 28, 0, 4],
                f"{path}: expected a living player on the bridge with Leyawiin's gate open")
        scripts = {row["context"]: row for row in state["script_instances"]
                   if row["unit"] == form(0xAA3E) + "@oblivion.esm/object/unit=0"}
        require(all([v["value"] for v in scripts[gate]["locals"][:2]] == [1, 1] for gate in gates),
                f"{path}: expected both halves of the war gate to be open")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("outside", "inside", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Blood Well switch, both war gates and the crossing into Gore Steeple.")
