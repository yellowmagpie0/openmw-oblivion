"""Verify Hassildor's pledge, both cities' troops and the journal across a restart."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame


def verify(before, log, pledged, reloaded):
    source = load_save(before)
    pending = next(q for q in source["quests"] if q["quest"] == QUEST)
    allies = (form(0x26F23), form(0x3E473))
    refs = {r["key"]: r for r in source["references"]}
    require(counters(source) == [1, 41, 0, 2] and pending["journal"][-1]["stage"] == 41
            and all(not refs[key]["enabled"] for key in allies), f"{before}: expected Skingrad's open report")
    verify_events(log, [f"setstage quest={QUEST} stage=23",
                        f"actor={form(0x2EC35)} info={form(0x270EF)} choices="])
    check_pledged_saves(source, pending, pledged, reloaded, stage=23, expected_counters=[2, 0, 0, 2],
                        troops=(*ALLIES, *allies), gate=form(0x270F8), hall=form(0x27D59))


def check_pledged_saves(source, pending, pledged, reloaded, *, stage, expected_counters, troops, gate, hall):
    for path in (pledged, reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        refs = {r["key"]: r for r in state["references"]}
        require(quest["running"] and quest["stage"] == 50
                and quest["completed_stages"] == sorted([*pending["completed_stages"], stage])
                and quest["journal"] == [*pending["journal"], {"stage": stage, "entries": [0], "unresolved": False}],
                f"{path}: incorrect journal after the pledge")
        require(counters(state) == expected_counters and fame(state) == fame(source) + 1,
                f"{path}: incorrect ally count or pledge reward")
        require(all(refs[key]["enabled"] and not refs[key]["deleted"] for key in troops)
                and refs[gate]["custom_state"].get("obscript.destroyed"),
                f"{path}: incorrect troop or gate state")
        require(state["player"]["cell"] == hall, f"{path}: unexpected audience cell")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "pledged", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Skingrad's pledge and both cities' troops through reload.")
