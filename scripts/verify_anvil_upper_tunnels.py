"""Verify the three linked Nether Tunnels sections and the upper landing in Anvil's gate."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(lower, middle, end, upper, log):
    links = {}
    events = []
    quest = None
    for path, door, partner, marker, cell, position in (
        (lower, 0x9BDDF, 0x9AFEC, 0x9AFED, 0x9A99B, (649, -796, 1649)),
        (middle, 0x9AFEB, 0xA4DC0, 0xA4DC1, 0xA4C5E, (-448, 1744, 1300)),
        (end, 0xA4DD8, 0xA995B, 0xA995C, 0xA9853, (2996, -300, 1009)),
        (upper, 0xA996C, 0x9BDDE, 0x9BF0E, 0x9A7EE, (-4040, -7840, 2544)),
    ):
        state = load_save(path)
        gate = next(ref["custom_state"] for ref in state["references"] if ref["key"] == form(0x26EBF))
        links["native.oblivion_gate.door." + form(door)] = form(partner)
        require({k: v for k, v in gate.items() if k.startswith("native.oblivion_gate.door.")} == links
                and gate.get("native.oblivion_gate.partner") == form(0x9BDE9),
                f"{path}: incorrect saved door pairings")
        player = state["player"]
        require(player["cell"] == form(cell) and math.dist(player["position"][:3], position) < 150
                and player["actor_values"]["health.current"] > 0, f"{path}: missed the expected landing")
        current = next(row for row in state["quests"] if row["quest"] == QUEST)
        if path == lower:
            quest = current
        else:
            events.append(f"Oblivion gate travel: ref={form(door)} marker={form(marker)}")
        require(current == quest and current["journal"][-1]["stage"] == 20 and counters(state) == [2, 20, 0, 2],
                f"{path}: city request changed during cave travel")
    verify_events(log, events)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("lower", "middle", "end", "upper", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified all three Anvil cave sections and the upper landing.")
