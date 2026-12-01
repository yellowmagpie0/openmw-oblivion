"""Verify Count Indarys's request and the fixed gate outside Cheydinhal."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(before, audience, approach, inside, log):
    baseline = load_save(before)
    old = next(row for row in baseline["quests"] if row["quest"] == QUEST)
    require(old["journal"][-1]["stage"] == 29 and counters(baseline) == [5, 0, 0, 5],
            f"{before}: expected Leyawiin's pledge")
    journal = [*old["journal"], {"stage": 30, "entries": [0], "unresolved": False}]
    for path, cell, target in ((audience, 0x31B59, None), (approach, 0x5DEF, (107696, 96064, 7840)),
                               (inside, 0x39D7F, (-5240, -2410, 6943))):
        state = load_save(path)
        quest = next(row for row in state["quests"] if row["quest"] == QUEST)
        player = state["player"]
        refs = {row["key"]: row for row in state["references"]}
        require(quest["running"] and quest["journal"] == journal and counters(state) == [5, 30, 0, 5]
                and not refs[form(0x26F0B)]["enabled"] and not refs[form(0x3E46D)]["enabled"],
                f"{path}: incorrect aid request or troop state")
        require(player["cell"] == form(cell) and player["actor_values"]["health.current"] > 0,
                f"{path}: incorrect player cell or health")
        if target:
            require(math.dist(player["position"][:3], target) < 250 and refs[form(0x26F12)]["enabled"]
                    and not refs[form(0x26F12)]["custom_state"].get("obscript.destroyed"),
                    f"{path}: missed the gate approach or arrival")
    verify_events(log, ["Fast travelled to Castle Cheydinhal", f"result=teleport ref={form(0x31EFA)}",
                        f"setstage quest={QUEST} stage=30", f"actor={form(0x1FB9E)} info={form(0x26EA2)} choices=",
                        f"result=teleport ref={form(0x31E76)}", f"result=teleport ref={form(0x7A6A)}",
                        f"result=teleport ref={form(0x26F12)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "audience", "approach", "inside", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Count Indarys's request, the west road and Cheydinhal's gate crossing.")
