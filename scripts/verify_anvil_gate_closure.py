"""Verify Anvil's sigil reward, Tamriel landing and saved gate closure."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_skingrad_gate_closure import verify_closure


def verify(before, log, returned, reloaded):
    source = load_save(before)
    player = source["player"]
    quest = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(quest["journal"][-1]["stage"] == 20 and counters(source) == [2, 20, 0, 2]
            and player["cell"] == form(0x4E4DF) and math.dist(player["position"][:3], (9, -490, 218)) < 100,
            f"{before}: expected the approach to the sigil stone with Anvil's request open")
    doors = (0x4E56F, 0x4E5BA, 0x4E574, 0x4E5DD, 0x4E570, 0x4E611, 0x4E575)
    ascent = [f"result=teleport ref={form(door)}" for door in doors]
    ascent.append(f"playgroup ref={form(0xC4782)} group=unequip played=true")
    verify_events(log, ascent)
    verify_closure(source, log, returned, reloaded, gate=form(0x26EBF), partner=form(0x9BDE9), sigil=form(0xC4782),
                   report_counters=[2, 40, 0, 3], troops=(0x26EC2, 0x3E46C, 0x3E46B),
                   return_cell=0xABC5, position=(-202763, -22503, 2093))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "returned", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Anvil sigil stone, gate closure and return.")
