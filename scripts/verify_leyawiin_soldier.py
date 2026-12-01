"""Verify Count Caro's pledge, the Leyawiin soldier and earlier allies after reload."""
import argparse
from pathlib import Path

from verify_bravil_captain import captain_rank
from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_skingrad_soldier import check_pledged_saves


def verify(before, log, pledged, reloaded):
    source = load_save(before)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    allies = tuple(map(form, (0x26F1D, 0x3E472)))
    refs = {r["key"]: r for r in source["references"]}
    require(counters(source) == [4, 44, 0, 5] and pending["journal"][-1]["stage"] == 44
            and all(not refs[key]["enabled"] for key in allies), f"{before}: expected Leyawiin's open report")
    verify_events(log, [f"result=teleport ref={form(0x887E)}", f"result=teleport ref={form(0x33E21)}",
                        f"setstage quest={QUEST} stage=29", f"actor={form(0x35333)} info={form(0x26EA3)} choices="])
    previous = tuple(map(form, (0x26F23, 0x3E473, 0x26EC2, 0x3E46C, 0x3E46B, 0x26EC1)))
    check_pledged_saves(source, pending, pledged, reloaded, stage=29, expected_counters=[5, 0, 0, 5],
                        troops=(*ALLIES, *previous, *allies), gate=form(0x26F13), hall=form(0x1C646))
    for path in (pledged, reloaded):
        require(captain_rank(load_save(path)) == 1, f"{path}: lost Bravil's captain")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "pledged", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Count Caro's pledge and all five cities' support through reload.")
