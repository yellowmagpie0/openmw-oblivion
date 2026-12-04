"""Verify the native Open spell, cold lock state and manual acquisition."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events


DESK = form(0xA4AB7)
MANUAL = 0x6DDA1
QUEST = form(0x2CBC8)


def inspect(path, locked, stage, acquired):
    state = load_save(path)
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    desk = next(ref for ref in state["references"] if ref["key"] == DESK)
    require(quest["running"] and quest["stage"] == stage, f"{path}: wrong Bruma stage")
    require(desk["custom_state"]["locked"] is locked, f"{path}: wrong desk lock state")
    require(count(desk, MANUAL) == 1 - acquired, f"{path}: wrong number of manuals in the desk")
    require(count(state["player"], MANUAL) == acquired, f"{path}: wrong number of carried manuals")
    return state["native_crime"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("source", "opened", "reloaded", "looted", "trace"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    crime = inspect(args.source, True, 20, 0)
    require(inspect(args.opened, False, 20, 0) == crime, "Open spell changed crime")
    require(inspect(args.reloaded, False, 20, 0) == crime, "Cold load changed crime")
    require(inspect(args.looted, False, 30, 1) == crime, "The Chameleon-assisted pickup changed crime")
    verify_events(args.trace, [
        "M16 native cast release: spell=content:oblivion.esm:01ceed applied=1",
        f"TES4 Open spell impact: target={DESK} level=0 magnitude=",
        "M16 Chameleon applied:",
        f"setstage quest={QUEST} stage=30",
    ])
    with args.trace.open(errors="replace") as trace:
        require(any(f"TES4 Open spell impact: target={DESK}" in line and "opened=1" in line for line in trace),
                "No successful Open impact")
    print("Verified the Open spell, cold lock state, Chameleon and Manual of Spellcraft acquisition.")
