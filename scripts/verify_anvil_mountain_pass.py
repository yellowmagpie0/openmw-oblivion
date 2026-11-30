"""Verify the passage from Anvil's upper Nether Tunnels through the mountain to the sigil citadel."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_skingrad_gate_entry import check_gate_landings


def verify(upper, passage, wastes, citadel, log):
    state = load_save(upper)
    pending = next(q for q in state["quests"] if q["quest"] == QUEST)
    city, partner = form(0x26EBF), form(0x9BDE9)
    require(pending["journal"][-1]["stage"] == 20, f"{upper}: expected Anvil's gate request")
    landed = load_save(citadel)
    gate = next(ref for ref in landed["references"] if ref["key"] == city)
    field = "native.oblivion_gate.door." + form(0x9BDDC)
    require(gate["custom_state"].get(field) == form(0x4E577), f"{citadel}: missing citadel door pairing")
    verify_events(log, [f"result=teleport ref={form(0x9BDE0)}", f"result=teleport ref={form(0x9BEFD)}",
                        f"Oblivion gate travel: ref={form(0x9BDDC)} marker={form(0x53200)}"])
    check_gate_landings(city, pending, [2, 20, 0, 2], (
        (passage, 0x99D8F, (-2048, -528, 755), partner),
        (wastes, 0x9A056, (-4392, -440, 4776), partner),
        (citadel, 0x4E4E0, (1, -1455, -159), partner),
    ))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("upper", "passage", "wastes", "citadel", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Anvil's mountain passage and citadel arrival.")
