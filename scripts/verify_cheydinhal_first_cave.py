"""Verify the Harrada hazard and the surviving passage to Cheydinhal's middle trail."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events


def verify(entrance, failed_log, passage, trail, log):
    vine = form(0x3B5DE)
    impact = f"TES4 trap impact: reference={vine} body=182 actor=dynamic:player:0000000000000001"
    verify_events(failed_log, ["Bruma save requested CheydinhalFirstCave\n", impact, impact,
                               "actor=dynamic:player:0000000000000001 killer=null handled=false"])
    verify_events(log, ["Loading saved game 'CheydinhalFirstCave'", "Bruma save requested CheydinhalHarradaPassage16",
                        "Bruma save requested CheydinhalHarradaPassage25", f"result=teleport ref={form(0x3B5FA)}",
                        "Bruma save requested CheydinhalMiddleTrail"])
    require(impact not in log.read_text(), f"{log}: the ceiling Harrada struck the player on the alternate path")
    source = load_save(entrance)
    required = {form(0x31B77), form(0x1E72D)}
    journals = [q for q in source["quests"] if q["quest"] in required]
    require(len(journals) == 2 and all(q["running"] for q in journals), f"{entrance}: expected both quests active")
    for path, cell, point in ((passage, form(0x3B59E), (80, -320, 1005)),
                              (trail, form(0x39D76), (-1872, -304, 2605))):
        state = load_save(path)
        player = state["player"]
        require(math.dist(player["position"][:3], point) < 130 and player["actor_values"]["health.current"] > 0
                and [q for q in state["quests"] if q["quest"] in required] == journals,
                f"{path}: unexpected landing, health or quest progression")
        require(player["cell"] == cell, f"{path}: incorrect side of the cave exit")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entrance", "failed_log", "passage", "trail", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Harrada hazard, the shaft descent and arrival on the middle trail.")
