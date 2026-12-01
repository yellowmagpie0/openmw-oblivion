"""Verify the walk from Leyawiin's castle entrance to Count Caro after door activation."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(arrival, walk, audience, log, reload_log):
    hall = form(0x1C646)
    start = load_save(arrival)
    player = start["player"]
    x, y, z = player["position"][:3]
    # The return door's room-facing surface is at X 1222.55; the landing floor ends behind it.
    require(player["cell"] == hall and 1150 < x < 1222 and abs(y + 657) < 40 and abs(z + 511) < 10,
            f"{arrival}: expected a supported landing on the room side of the door")
    pending = next(row for row in start["quests"] if row["quest"] == QUEST)
    require(pending["journal"][-1]["stage"] == 27 and counters(start) == [4, 0, 0, 4],
            f"{arrival}: expected four pledges through Bravil")
    cold = load_save(walk)
    require(counters(cold) == counters(start), f"{walk}: quest counters changed during the cold walk")
    verify_events(reload_log, ["Reading save file LeyawiinClearArrival.omwsave",
                               "Bruma save requested LeyawiinColdForwardWalk"])
    walked = cold["player"]
    x, y, z = walked["position"][:3]
    require(walked["cell"] == hall and x < player["position"][0] - 150 and abs(y + 657) < 100
            and -610 < z < -530 and walked["actor_values"]["health.current"] > 0,
            f"{walk}: forward input did not take the player onto the hall floor")
    result = load_save(audience)
    quest = next(row for row in result["quests"] if row["quest"] == QUEST)
    count = next(row for row in result["actor_ai"] if row["actor"] == form(0x35333))
    require(result["player"]["cell"] == count["cell"] == hall and counters(result) == [4, 28, 0, 4]
            and quest["journal"] == [*pending["journal"], {"stage": 28, "entries": [0], "unresolved": False}],
            f"{audience}: missing Count Caro's request to close the Leyawiin gate")
    verify_events(log, [f"result=teleport ref={form(0x33E21)}", "Bruma save requested LeyawiinClearArrival",
                        "Bruma save requested LeyawiinInsideHall", f"setstage quest={QUEST} stage=28",
                        f"actor={form(0x35333)} info={form(0x26EA5)} choices="])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("arrival", "walk", "audience", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Leyawiin's return-door clearance, the forward walk and Count Caro's gate request.")
