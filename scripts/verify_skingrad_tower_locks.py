"""Check both tower switches and the player's passage between the Skingrad gate towers."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters

RIGHT, LEFT = form(0x4D606), form(0x4D3B2)


def check(path, cell, position, expected):
    state = load_save(path)
    player = state["player"]
    require(player["cell"] == form(cell) and math.dist(player["position"][:3], position) < 350
            and player["actor_values"]["health.current"] > 0, f"{path}: incorrect tower landing")
    for switch, value in zip((RIGHT, LEFT), expected):
        instance = next((i for i in state["script_instances"] if i["context"] == switch), None)
        # Each lever's fourth local is bridgeExtend. Unvisited switches can lack an instance.
        local = instance["locals"][3] if instance else None
        require((local["value"] if local else 0) == value, f"{path}: incorrect lock state for {switch}")
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["journal"][-1]["stage"] == 22 and counters(state) == [1, 22, 0, 1],
            f"{path}: unexpected city aid progress")


def verify(before, right, both, log):
    check(before, 0x4D5FD, (580, 1270, -100), (0, 0))
    check(right, 0x4D5FD, (580, 1270, -100), (1, 0))
    check(both, 0x4C448, (580, 1270, -99), (1, 1))
    verify_events(log, [f"playgroup ref={RIGHT} group=forward played=true",
                        f"result=teleport ref={form(0x4D603)}", f"result=teleport ref={form(0x32438)}",
                        f"playgroup ref={LEFT} group=forward played=true"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "right", "both", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified both bridge locks and the passage between towers.")
