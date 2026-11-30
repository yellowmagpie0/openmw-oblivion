"""Verify the Gore Steeple's sigil stone, return to Bravil and saved gate closure."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_skingrad_gate_closure import verify_closure


def verify(before, ascent_log, log, returned, reloaded):
    source = load_save(before)
    player = source["player"]
    quest = next(row for row in source["quests"] if row["quest"] == QUEST)
    require(quest["journal"][-1]["stage"] == 26 and counters(source) == [3, 26, 0, 3]
            and player["cell"] == form(0x4C9BF) and math.dist(player["position"][:3], (9, -490, 218)) < 100,
            f"{before}: expected the final approach to Bravil's sigil stone")
    doors = (0x4CD9E, 0x5D90A, 0xC52AB, 0xC52A7, 0xC52AD)
    verify_events(ascent_log, [f"result=teleport ref={form(door)}" for door in doors])
    verify_events(log, [f"result=teleport ref={form(0x4CDC1)}"])
    verify_closure(source, log, returned, reloaded, gate=form(0x26EBE), partner=form(0x3C9FA), sigil=form(0xC47A2),
                   report_counters=[3, 43, 0, 4], troops=(0x26EC1,), return_cell=0x65E0,
                   position=(71035, -26079, 1469))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "ascent_log", "log", "returned", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bravil's sigil reward, gate closure and journal through a restart.")
