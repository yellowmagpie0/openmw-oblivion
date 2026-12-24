"""Verify the Bands of the Chosen open the Forbidden Grotto in one play session."""

import argparse
import json
from pathlib import Path

from verify_paradise_bands import BANDS, PARADISE, check, form, load_save, require, verify_events


def check_admission(state, owner):
    quest = next(q for q in state["quests"] if q["quest"] == PARADISE)
    player = state["player"]
    bands, = [item for item in player["inventory"] if item["base"] == form(BANDS)]
    require(bands["count"] == 1 and bands["equipped_slots"] and bands["script_owner"] == owner,
            "The original bands must still be equipped")
    require(player["cell"] == form(0x3AF13) and quest["running"] and quest["stage"] == 50,
            "Expected Paradise stage 50 inside the Forbidden Grotto")
    require(quest["journal"][-1] == {"stage": 50, "entries": [0], "unresolved": False},
            "Missing Forbidden Grotto journal entry")


def verify(before, admitted, run):
    owner = check(before, 45, False)
    state = load_save(admitted)
    check_admission(state, owner)
    player = state["player"]
    events = [json.loads(line)["event"] for line in (run / "events.jsonl").read_text().splitlines()]
    require([e for e in events if e in ("load-complete", "save-complete")] == ["load-complete", "save-complete"],
            "The trip must run continuously from pickup to admission")
    verify_events(run / "console.log", [
        f"Loading saved game '{before.stem}'",
        "messagebox text=The Bands glow red briefly", "Loading cell ParadiseGrotto01",
        f"getequipped owner={player['reference']} item={form(BANDS)} equipped=true",
        "messagebox text=The bands emit a red glow and the door opens.",
        f"setstage quest={PARADISE} stage=50",
        f"Bruma save requested {admitted.stem}",
    ])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("before", "admitted", "run"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    verify(args.before, args.admitted, args.run)
    print("Verified continuous passage with the original equipped bands and the stage 50 journal entry.")
