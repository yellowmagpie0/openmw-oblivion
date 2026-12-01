"""Verify Farwil's rescue dialogue and both Knights of the Thorn following the player."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(joined, road, log):
    quest_id = form(0x31B77)
    player = "dynamic:player:0000000000000001"
    farwil = form(0x31BC6)
    verify_events(log, [f"result=teleport ref={form(0x26C41)}", f"setstage quest={quest_id} stage=50",
                        f"actor={farwil} info={form(0x2E723)}", f"actor={farwil} info={form(0x3066E)} choices=1",
                        f"setstage quest={quest_id} stage=60", f"setfactionrank ref={player} faction={form(0x8FD00)} rank=0",
                        f"actor={farwil} info={form(0x31C87)}", "Bruma save requested CheydinhalKnightsJoined",
                        "Bruma save requested CheydinhalKnightsOnRoad"])
    starts = {}
    for path in (joined, road):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == quest_id)
        require(quest["running"] and [e["stage"] for e in quest["journal"]] == [13, 20, 30, 40, 45, 50, 60]
                and counters(state) == [5, 30, 0, 5], f"{path}: wrong quest progression")
        script = next(i for i in state["script_instances"] if i["context"] == quest_id
                      and i["unit"] == form(0x31BC4) + "@oblivion.esm/quest/unit=0")
        require(script["locals"][4]["value"] == 1, f"{path}: MS13.FollowPlayer is unset")
        player_base = next(b for b in state["native_actor_bases"] if b["base"] == form(7))
        require(dict(player_base["factions"]).get(form(0x8FD00)) == 0, f"{path}: missing rescue faction membership")
        for knight, package in ((farwil, form(0x32E08)), (form(0x31BC8), form(0x32E0E))):
            ref = next(r for r in state["references"] if r["key"] == knight)
            ai = next(a for a in state["actor_ai"] if a["actor"] == knight)
            life = next(a for a in state["native_actor_life"] if a["actor"] == knight)
            pos = ref["position"][:3]
            require(life["phase"] == 0 and ref["enabled"] and ai["package"] == package and ai["target"] == player
                    and ai["companion_group"] == player, f"{path}: {knight} missing from the living escort")
            if path == joined:
                starts[knight] = pos
            else:
                require(math.dist(starts[knight], pos) > 700 and math.dist(pos, state["player"]["position"][:3]) < 700,
                        f"{path}: {knight} failed to follow along the road")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("joined", "road", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Farwil's dialogue, both living followers and movement toward the citadel.")
