"""Verify Martin changes speech packages, delivers the five lines and finishes his address."""

import argparse
from pathlib import Path

from verify_bruma_council import DEFENSE
from verify_noon_inscription import form, load_save, require, verify_events
from verify_ritual_stone import MARTIN


def check_speech(state, path, stage):
    quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
    require(quest["running"] and quest["stage"] == stage and 41 in quest["completed_stages"],
            f"{path}: incorrect speech progress")


def check_lines(path, *, reload=False):
    topic = form(0x03D05E)
    changed = f"Native AI onpackagechange: actor={MARTIN} package={form(0x03D068)}"
    lines = [f"say topic={topic} info={form(info)}" for info in range(0x03D05F, 0x03D064)]
    if not reload:
        verify_events(path, [f"setstage quest={DEFENSE} stage=40", f"setstage quest={DEFENSE} stage=41",
                             changed, f"Native AI onpackagestart: actor={MARTIN} package={form(0x03D064)}",
                             *lines[:4], f"setstage quest={DEFENSE} stage=44", lines[4]])
    log = path.read_text(errors="replace")
    require(all(log.count(line) == (0 if reload else 1) for line in [changed, *lines]),
            "Speech missing or repeated during play or reload")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("speaking", "finished", "reloaded", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.speaking, args.finished, args.reloaded):
        state = load_save(path)
        check_speech(state, path, 41 if path == args.speaking else 44)
    check_lines(args.log)
    check_lines(args.reload_log, reload=True)
    print("Verified all five voiced speech lines, both package callbacks and the completed speech through reload.")
