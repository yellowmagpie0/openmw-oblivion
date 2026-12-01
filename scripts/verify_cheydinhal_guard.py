"""Verify Amminus Gregori's briefing and the informed entry into Cheydinhal's gate."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(baseline, started, briefing, inside, log):
    wayward = form(0x31B77)
    for path, stages, running in ((baseline, [], False), (started, [], True),
                                  (briefing, [13, 20, 30, 40], True), (inside, [13, 20, 30, 40, 45], True)):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == wayward)
        require(quest["running"] == running and quest["completed_stages"] == stages
                and [e["stage"] for e in quest.get("journal", [])] == stages,
                f"{path}: unexpected Wayward Knight progression")
        require(counters(state) == [5, 30, 0, 5], f"{path}: Cheydinhal's aid request changed")
    require(state["player"]["cell"] == form(0x39D7F), f"{inside}: missed the dedicated plane")
    verify_events(log, [f"acceptance-command actor={wayward} name=StartQuest",
                        f"setstage quest={wayward} stage=13", f"actor={form(0xA36A0)} info={form(0x30574)}",
                        f"setstage quest={wayward} stage=20", f"setstage quest={wayward} stage=30",
                        f"setstage quest={wayward} stage=40", f"result=teleport ref={form(0x26F12)}",
                        f"setstage quest={wayward} stage=45"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline", "started", "briefing", "inside", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Amminus Gregori's briefing and Wayward Knight stage 45 inside the gate.")
