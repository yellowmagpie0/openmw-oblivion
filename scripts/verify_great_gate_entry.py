"""Verify entry into the Great Gate, the siege timer and the first guard tower."""

import argparse
from pathlib import Path

from verify_bruma_gates import GREAT_GATE
from verify_noon_inscription import form, load_save, require, verify_events


def check_timer(state, path, cell):
    player = state["player"]
    require(player["cell"] == form(cell) and player["actor_values"]["health.current"] > 0,
            f"{path}: wrong cell or dead player")
    quest = next(q for q in state["quests"] if q["quest"] == GREAT_GATE)
    require(quest["running"] and quest["stage"] == 20 and quest["completed_stages"] == [10, 15, 20]
            and quest["journal"][-1]["stage"] == 20, f"{path}: missing siege engine sighting")
    script = next(s for s in state["script_instances"] if s["context"] == GREAT_GATE
                  and s["unit"].startswith(form(0x027D83) + "@"))
    values = [v["value"] for v in script["locals"]]
    require(values[0] == values[5] == 1 and values[2] == 15 and 0 < values[1] < 900,
            f"{path}: siege timer is inactive or expired")
    return values[1]


def elapsed(path, cell):
    return check_timer(load_save(path), path, cell)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entry", "reloaded", "tower", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    start = elapsed(args.entry, 0x045FA7)
    require(elapsed(args.reloaded, 0x045FA7) >= start, "Siege timer rolled back on reload")
    require(elapsed(args.tower, 0x0461F7) > start, "Siege timer stopped on approach to the tower")
    verify_events(args.log, [f"result=teleport ref={form(0x02756E)}", f"setstage quest={GREAT_GATE} stage=15",
                             f"setstage quest={GREAT_GATE} stage=20", f"result=teleport ref={form(0x09C258)}"])
    print("Verified Great Gate entry, the running siege timer through reload, and the first guard tower.")
