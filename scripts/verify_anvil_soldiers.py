"""Verify Umbranox's pledge, all three cities' troops and the journal across a restart."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_skingrad_soldier import check_pledged_saves


def verify(before, log, pledged, reloaded):
    source = load_save(before)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    allies = tuple(map(form, (0x26EC2, 0x3E46C, 0x3E46B)))
    refs = {r["key"]: r for r in source["references"]}
    require(counters(source) == [2, 40, 0, 3] and pending["journal"][-1]["stage"] == 40
            and all(not refs[key]["enabled"] for key in allies), f"{before}: expected Anvil's open report")
    verify_events(log, [f"setstage quest={QUEST} stage=21",
                        f"actor={form(0xBE4A)} info={form(0x26E9C)} choices="])
    check_pledged_saves(source, pending, pledged, reloaded, stage=21, expected_counters=[3, 0, 0, 3],
                        troops=(*ALLIES, form(0x26F23), form(0x3E473), *allies),
                        gate=form(0x26EBF), hall=form(0x308CC))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "pledged", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Anvil's pledge and all three cities' troops through reload.")
