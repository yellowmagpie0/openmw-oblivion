"""Verify the Skingrad summons, Hassildor's arrival and his request to close the gate."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters

HALL, COUNT, STEWARD, AUDIENCE = map(form, (0x27D59, 0x2EC35, 0x3564A, 0x56E6D))


def verify(source_path, steward_log, summoned, audience_log, request_path):
    source = load_save(source_path)
    called = load_save(summoned)
    answer = load_save(request_path)
    require(source["player"]["cell"] == HALL and counters(source) == [1, 0, 0, 1],
            f"{source_path}: expected the player at Skingrad after Chorrol and the Elder Council")
    refs = {r["key"]: r for r in called["references"]}
    require(counters(called) == [1, 0, 1, 1] and refs[STEWARD]["cell"] == HALL and refs[COUNT]["cell"] != HALL,
            f"{summoned}: expected a pending summons from the steward in the hall")
    verify_events(steward_log, [f"evp actor={COUNT} evaluated=true",
                                f"addscriptpackage actor={STEWARD} package={form(0x56E6E)}",
                                f"actor={STEWARD} info={form(0x56E6A)} choices="])
    verify_events(audience_log, [
        f"actor={COUNT} package={AUDIENCE} phase=0->1 reason=package-selected",
        f"actor={COUNT} package={AUDIENCE} phase=3->2 reason=door-transition-complete-continue-route",
        f"Native dialogue menu: actor={COUNT} info={form(0x38AAE)}",
        f"setstage quest={QUEST} stage=22",
        f"Native dialogue menu: actor={COUNT} info={form(0x270F1)}",
    ])
    quest = next(q for q in answer["quests"] if q["quest"] == QUEST)
    count = next(r for r in answer["references"] if r["key"] == COUNT)
    require(answer["player"]["cell"] == count["cell"] == HALL and count["enabled"] and not count["deleted"],
            f"{request_path}: expected Hassildor and the player in the County Hall")
    require(quest["stage"] == 50 and quest["running"] and quest["journal"][-1]["stage"] == 22
            and 22 in quest["completed_stages"] and counters(answer) == [1, 22, 0, 1],
            f"{request_path}: incorrect Skingrad request or prior ally count")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source_path", "steward_log", "summoned", "audience_log", "request_path"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Mercator's summons, Hassildor's arrival and the Skingrad gate request.")
