"""Verify the walk from Castle Anvil and passage into the gate requested by Countess Umbranox."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_skingrad_gate_entry import check_gate_landings


def verify(request, approach, log, inside):
    gate = form(0x26EBF)
    source = load_save(request)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(pending["journal"][-1]["stage"] == 20 and source["player"]["cell"] == form(0x308CC),
            f"{request}: expected Umbranox's gate request in the Great Hall")
    check_gate_landings(gate, pending, [2, 20, 0, 2], (
        (approach, 0xABC5, (-202755, -22498, 2039), None),
        (inside, 0x9A054, (-683, 5058, 473), form(0x9BDE9)),
    ))
    verify_events(log, [f"result=teleport ref={form(0x38E6D)}", f"result=teleport ref={form(0x38D6B)}",
                        f"Oblivion gate travel: ref={gate} marker={form(0x9BDEA)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("request", "approach", "log", "inside"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the castle departure, Anvil gate and arrival in Oblivion.")
