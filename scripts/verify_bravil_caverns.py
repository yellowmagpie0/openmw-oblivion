"""Verify the western climb and the passage through Bravil's Oblivion caverns."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(west, middle, north, defeated, approach_log, cavern_log, fight_log):
    verify_events(approach_log, [f"Oblivion gate travel: ref={form(0x26EBE)} marker={form(0x91CA3)}",
                                 "Bruma save requested InsideBravilGate", "Bruma save requested BravilWesternCaveDoor"])
    verify_events(cavern_log, [f"result=teleport ref={form(0x3E735)}", "Bruma save requested BravilMiddleCaveDoor",
                               f"result=teleport ref={form(0x3E876)}", "Bruma save requested BravilNorthernWastes"])
    player_key = "dynamic:player:0000000000000001"
    scamp = form(0x3E8BC)
    verify_events(approach_log, [f"actor={player_key} killer={scamp}"])
    verify_events(fight_log, [f"actor={scamp} killer={player_key}", "Bruma save requested BravilCaveScampDefeated"])
    fight = load_save(defeated)
    life = next(row for row in fight["native_actor_life"] if row["actor"] == scamp)
    require(life["base"] == form(0x3E9CB) and life["phase"] == 1 and life["killer"] == player_key
            and fight["player"]["cell"] == form(0x3E50B) and fight["player"]["actor_values"]["health.current"] > 0,
            f"{defeated}: expected the player to have survived the original cave encounter")
    journal = None
    for path, cell, landing, tolerance in (
        (west, 0x3E58C, (55672, 68104, 1696), 240),
        (middle, 0x3E50B, (1217, 2691, 1561), 260),
        (north, 0x3E5A3, (58440, 72794, 752), 100),
    ):
        state = load_save(path)
        player = state["player"]
        require(player["cell"] == form(cell) and math.dist(player["position"][:3], landing) < tolerance
                and player["actor_values"]["health.current"] > 0, f"{path}: incorrect cavern route")
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        if journal is None:
            journal = quest["journal"]
        gate = next(ref for ref in state["references"] if ref["key"] == form(0x26EBE))
        require(quest["running"] and quest["journal"] == journal and journal[-1]["stage"] == 26
                and counters(state) == [3, 26, 0, 3] and gate["enabled"]
                and not gate["custom_state"].get("obscript.destroyed")
                and gate["custom_state"].get("native.oblivion_gate.partner") == form(0x3C9FA),
                f"{path}: Bravil's request or gate pairing changed during travel")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("west", "middle", "north", "defeated", "approach_log", "cavern_log", "fight_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the cavern route, northern Wastes landing and the separate scamp rematch.")
