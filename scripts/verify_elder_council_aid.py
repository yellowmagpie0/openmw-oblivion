"""Check Chancellor Ocato's response to the request for Imperial soldiers."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame


def verify(source_path, log, answered, reloaded):
    source = load_save(source_path)
    original = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(original["stage"] == 42 and 25 in original["completed_stages"] and counters(source)[0] == 1,
            f"{source_path}: expected Chorrol's pledge before the audience")
    verify_events(log, [f"actor={form(0x1469A)} info={form(0xADC59)} choices=",
                        f"setstage quest={QUEST} stage=50", f"info={form(0xADD08)} files=5 responses=5 matched=1",
                        f"actor={form(0x1469A)} info={form(0xADD08)} choices="])
    for path in (answered, reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        require(quest["running"] and quest["stage"] == 50
                and quest["completed_stages"] == [*original["completed_stages"], 50]
                and quest["journal"] == [*original["journal"], {"stage": 50, "entries": [0], "unresolved": False}],
                f"{path}: incorrect Elder Council journal or quest state")
        require(counters(state) == counters(source) and fame(state) == fame(source),
                f"{path}: the declined request changed the ally count or rewards")
        refs = {ref["key"]: ref for ref in state["references"]}
        require(all(refs[key]["enabled"] and not refs[key]["deleted"] for key in ALLIES),
                f"{path}: lost Chorrol's reinforcements")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source_path", "log", "answered", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Elder Council response, stage 50 and the existing Chorrol pledge through reload.")
