"""Verify Burd's debrief, Jauffre's report and both quest leads after a restart."""

import argparse
from pathlib import Path

from verify_bruma_gate_meeting import BRUMA_GATE, BURD, GATE
from verify_martin_artifact import HALL, fame, form, load_save, require, verify_events


JAUFFRE, ALLIES, DIVINES = map(form, (0x1CB98, 0x1E72D, 0x1E72B))
BURD_REPLY, REPORT, FOLLOW_UP = map(form, (0x26EEC, 0x26EA8, 0x2711B))
ALLY_TOPICS = tuple(map(form, (0x26E88, 0xADC44, 0x4A998)))


def verify_quest(state, path, key, stage, running, stages):
    quest = next(q for q in state["quests"] if q["quest"] == key)
    require(quest["stage"] == stage and quest["running"] == running
            and quest["completed_stages"][-len(stages):] == stages,
            f"{path}: incorrect quest progression for {key}")
    require(quest["journal"][-1] == {"stage": stage, "entries": [0], "unresolved": False},
            f"{path}: missing journal entry for {key}")


def verify(burd_save, reported, reloaded, burd_log, report_log):
    source = load_save(burd_save)
    verify_quest(source, burd_save, BRUMA_GATE, 55, True, [50, 55])
    require(BURD_REPLY in source["spoken_dialogue_infos"], f"{burd_save}: Burd did not report")

    for path in (reported, reloaded):
        state = load_save(path)
        check_report(state, path, fame(source))
    verify_events(burd_log, [
        f"setstage quest={BRUMA_GATE} stage=55",
        f"Native dialogue menu: actor={BURD} info={BURD_REPLY}",
    ])
    check_dialogue(report_log)


def check_report(state, path, expected_fame):
    player = state["player"]
    gate = next(ref for ref in state["references"] if ref["key"] == GATE)
    verify_quest(state, path, BRUMA_GATE, 100, False, [55, 60, 100])
    verify_quest(state, path, ALLIES, 10, True, [10])
    verify_quest(state, path, DIVINES, 5, True, [5])
    require({BURD_REPLY, REPORT, FOLLOW_UP} <= set(state["spoken_dialogue_infos"]),
            f"{path}: missing dialogue history")
    require(player["cell"] == HALL and player["actor_values"]["health.current"] > 0,
            f"{path}: expected the living player in the Great Hall")
    require(gate["custom_state"].get("obscript.destroyed") and fame(state) == expected_fame,
            f"{path}: gate collapse or Fame changed during the report")


def check_dialogue(report_log):
    verify_events(report_log, [
        f"setstage quest={BRUMA_GATE} stage=60", f"setstage quest={BRUMA_GATE} stage=100",
        f"setstage quest={ALLIES} stage=10", *(f"addtopic topic={topic}" for topic in ALLY_TOPICS),
        "_00026ea8_1.mp3", f"Native dialogue menu: actor={JAUFFRE} info={REPORT}",
        f"setstage quest={DIVINES} stage=5", "_0002711b_1.mp3",
        f"Native dialogue menu: actor={JAUFFRE} info={FOLLOW_UP}",
    ])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("burd_save", "reported", "reloaded", "burd_log", "report_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bruma Gate completion, both quest leads and their fresh-process reload.")
