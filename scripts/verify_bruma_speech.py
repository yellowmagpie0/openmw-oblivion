"""Verify Martin changes speech packages, delivers the five lines and finishes his address."""

import argparse
from pathlib import Path

from verify_bruma_council import DEFENSE
from verify_noon_inscription import form, load_save, require, verify_events
from verify_ritual_stone import MARTIN


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("speaking", "finished", "reloaded", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.speaking, args.finished, args.reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
        stage = 41 if path == args.speaking else 44
        require(quest["running"] and quest["stage"] == stage and 41 in quest["completed_stages"],
                f"{path}: incorrect speech progress")
    topic = form(0x03D05E)
    changed = f"Native AI onpackagechange: actor={MARTIN} package={form(0x03D068)}"
    lines = [f"say topic={topic} info={form(info)}" for info in range(0x03D05F, 0x03D064)]
    verify_events(args.log, [f"setstage quest={DEFENSE} stage=40", f"setstage quest={DEFENSE} stage=41",
                             changed, f"Native AI onpackagestart: actor={MARTIN} package={form(0x03D064)}",
                             *lines[:4], f"setstage quest={DEFENSE} stage=44", lines[4]])
    log = args.log.read_text(errors="replace")
    cold = args.reload_log.read_text(errors="replace")
    require(all(log.count(line) == 1 and line not in cold for line in [changed, *lines]),
            "Speech repeated during play or reload")
    print("Verified all five voiced speech lines, both package callbacks and the completed speech through reload.")
