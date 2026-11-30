"""Verify Bravil's pledge and Viera Lerus's battle faction rank across a restart."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_skingrad_soldier import check_pledged_saves


def captain_rank(state):
    for actor in state["native_actor_bases"]:
        if actor["base"] == form(0xA25C):
            return dict(actor["factions"] or []).get(form(0x272BF))
    return None


def verify(before, log, pledged, reloaded):
    source = load_save(before)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    marker = form(0x26EC1)
    refs = {r["key"]: r for r in source["references"]}
    require(counters(source) == [3, 43, 0, 4] and pending["journal"][-1]["stage"] == 43
            and not refs[marker]["enabled"] and captain_rank(source) != 1,
            f"{before}: expected Bravil's open report before the captain's assignment")
    verify_events(log, [f"result=teleport ref={form(0x5605)}", f"result=teleport ref={form(0x3189B)}",
                        f"setstage quest={QUEST} stage=27", f"enable ref={marker}",
                        f"setfactionrank ref={form(0xA25D)} faction={form(0x272BF)} rank=1",
                        f"actor={form(0xA121)} info={form(0x26E96)} choices="])
    previous = tuple(map(form, (0x26F23, 0x3E473, 0x26EC2, 0x3E46C, 0x3E46B)))
    check_pledged_saves(source, pending, pledged, reloaded, stage=27, expected_counters=[4, 0, 0, 4],
                        troops=(*ALLIES, *previous, marker), gate=form(0x26EBE), hall=form(0x2FF50))
    for path in (pledged, reloaded):
        require(captain_rank(load_save(path)) == 1, f"{path}: Viera Lerus lost her battle faction rank")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "pledged", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bravil's pledge, Viera Lerus's rank and four cities' support through reload.")
