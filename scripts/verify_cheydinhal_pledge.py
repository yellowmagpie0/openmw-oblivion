"""Verify the Count's public audience, Thornblade and six cities' support after reload."""
import argparse
import math
from pathlib import Path

from verify_bravil_captain import captain_rank
from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame
from verify_noon_inscription import count
from verify_skingrad_soldier import check_pledged_saves


def verify(before, log, rewarded, pledged, reload_log, reloaded):
    source = load_save(before)
    actor, hall, rescue = map(form, (0x1FB9E, 0x31B59, 0x31B77))
    refs = {ref["key"]: ref for ref in source["references"]}
    player = source["player"]
    require(refs[actor]["cell"] == player["cell"] == hall
            and math.dist(refs[actor]["position"][:3], player["position"][:3]) <= 150,
            f"{before}: expected the player beside Count Indarys in County Hall")
    initial = next(q for q in source["quests"] if q["quest"] == rescue)
    troops = tuple(map(form, (0x26F0B, 0x3E46D)))
    require(initial["stage"] == 90 and count(player, 0x6B676) == 1
            and all(not refs[key]["enabled"] for key in troops), f"{before}: expected Farwil's reward")
    verify_events(log, [f"actor={actor} info={form(0x2DF70)} choices=2",
                        f"list={form(0x6B666)} item={form(0x335AE)} count=1",
                        f"setstage quest={rescue} stage=100", f"actor={actor} info={form(0x31C96)}",
                        "Bruma save requested CheydinhalThornblade", f"setstage quest={QUEST} stage=31",
                        *(f"enable ref={ref}" for ref in troops),
                        f"setfactionrank ref={form(0x55F8)} faction={form(0x272BF)} rank=1",
                        f"actor={actor} info={form(0x26EA0)}"])
    verify_events(reload_log, ["Loading saved game 'CheydinhalPledge'",
                               "Bruma save requested CheydinhalPledgeReloaded"])
    reward = load_save(rewarded)
    pending = next(q for q in reward["quests"] if q["quest"] == QUEST)
    require(counters(source) == counters(reward) == [5, 45, 0, 6] and pending["journal"][-1]["stage"] == 45
            and fame(reward) == fame(source) + 2, f"{rewarded}: incorrect rescue reward or outstanding pledge")
    previous = tuple(map(form, (0x26F23, 0x3E473, 0x26EC2, 0x3E46C, 0x3E46B, 0x26EC1, 0x26F1D, 0x3E472)))
    check_pledged_saves(reward, pending, pledged, reloaded, stage=31, expected_counters=[6, 0, 0, 6],
                        troops=(*ALLIES, *previous, *troops), gate=form(0x26F12), hall=hall)
    for path in (rewarded, pledged, reloaded):
        state = reward if path == rewarded else load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == rescue)
        require(not quest["running"] and quest["stage"] == 100 and quest["journal"][:-1] == initial["journal"]
                and quest["journal"][-1]["stage"] == 100
                and count(state["player"], 0x335AE) == count(player, 0x335AE) + 1
                and count(state["player"], 0x6B676) == 1, f"{path}: lost rescue completion or rewards")
        if path != rewarded:
            ulrich = next(a for a in state["native_actor_bases"] if a["base"] == form(0x34CC))
            require(dict(ulrich["factions"]).get(form(0x272BF)) == 1 and captain_rank(state) == 1,
                    f"{path}: missing a captain's battle assignment")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "rewarded", "pledged", "reload_log", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the public audience, Thornblade and six cities' aid through reload.")
