"""Verify Countess Valga's promise and both Chorrol soldiers across a restart."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_gate_crossing import GATE
from verify_martin_artifact import fame


def counters(state):
    script = next(i for i in state["script_instances"] if i["context"] == QUEST
                  and i["unit"] == form(0x1E742) + "@oblivion.esm/quest/unit=0")
    # MQ11Script declares alliesCount, stage, visitSkingrad, closedGates in this order.
    return [local["value"] for local in script["locals"]]


def verify(before, log, pledged, reloaded):
    source = load_save(before)
    require(counters(source) == [0, 42, 0, 1], f"{before}: expected one closed gate before the audience")
    verify_events(log, [f"result=teleport ref={form(0x90E)}", f"setstage quest={QUEST} stage=25",
                        f"info={form(0x270FB)} choices="])
    for path in (pledged, reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        require(quest["running"] and quest["stage"] == 42 and quest["completed_stages"] == [10, 24, 25, 42]
                and [j["stage"] for j in quest["journal"]] == [10, 24, 42, 25],
                f"{path}: incorrect journal sequence for Chorrol's pledge")
        require(counters(state) == [1, 0, 0, 1] and fame(state) == fame(source) + 1,
                f"{path}: wrong ally count, closed gate count or Fame")
        refs = {r["key"]: r for r in state["references"]}
        require(refs[GATE]["custom_state"].get("obscript.destroyed") and
                all(refs[k]["enabled"] and not refs[k]["deleted"] for k in ALLIES),
                f"{path}: Chorrol gate, marker or soldiers in the wrong state")
        require(state["player"]["cell"] == form(0x2898F), f"{path}: expected the audience in the Great Hall")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "pledged", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Chorrol's pledge, two enabled soldiers, journal and rewards through reload.")
