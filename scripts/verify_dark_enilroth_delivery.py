"""Check the Anvil pond delivery, its independent reload and the lighthouse lead."""

import argparse
import math
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


COURIER, BARREL, PACKAGE, QUEST, SCRIPT = map(form, (0x3630B, 0x262CE, 0x396C, 0x30060, 0x34B4))
ORDERS = 0x396B


def inspect(path, move, stage, *, at_barrel=False):
    return inspect_state(load_save(path), move, stage, at_barrel=at_barrel, label=path.name)


def inspect_state(state, move, stage, *, at_barrel=False, label="campaign"):
    refs = {r["key"]: r for r in state["references"]}
    courier, barrel = refs[COURIER], refs[BARREL]
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    script = next(s for s in state["script_instances"] if s["context"] == QUEST
                  and s["unit"].startswith(SCRIPT + "@"))
    supplied = move == 1
    expected = [10] if stage == 10 else [10, 20]
    require(quest["running"] and quest["stage"] == stage and quest["completed_stages"] == expected
            and [j["stage"] for j in quest["journal"]] == expected, f"Unexpected quest journal in {label}")
    require(script["locals"][1]["value"] == 1 and script["locals"][14]["value"] == move,
            f"Unexpected supply or package completion flag in {label}")
    require((count(courier, ORDERS), count(barrel, ORDERS), count(barrel, 15)) == (int(supplied), int(not supplied), 0),
            f"Incorrect courier or barrel inventory in {label}")
    if at_barrel:
        require(courier["cell"] == barrel["cell"]
                and math.dist(courier["position"][:2], barrel["position"][:2]) <= 64
                and abs(courier["position"][2] - barrel["position"][2]) <= 64,
                f"Courier outside delivery reach in {label}")
    if supplied and not at_barrel:
        ai = next(a for a in state["actor_ai"] if a["actor"] == COURIER)
        require(ai["package"] == PACKAGE and ai["interruption_reason"] == "target-unresolved"
                and math.dist(courier["position"][:3], barrel["position"][:3]) > 5000,
                f"Missing original delivery failure in {label}")
    if stage == 20:
        heard = state["spoken_dialogue_infos"]
        require(form(0x3630F) in heard and any(form(i) in heard for i in (0x5402E, 0x5402F, 0x54030))
                and refs[form(0x3969)]["enabled"], f"Missing Enilroth's testimony or diary in {label}")
        # The stock lighthouse marker already has FNAM 03. Only a changed reference needs a save entry.
        marker = refs.get(form(0x5402D))
        require(marker is None or (marker["enabled"] and not marker["deleted"]), f"Disabled lighthouse in {label}")
    # All other possessions and equipped slots should survive delivery and load.
    return sorted((s for s in courier["inventory"] if s["base"] != form(ORDERS)),
                  key=lambda stack: (stack["base"], stack["equipped_slots"]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stalled", "approached", "delivered", "reloaded", "testimony"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    possessions = inspect(args.stalled, 1, 10)
    require(sum(s["count"] for s in possessions if s["base"] == form(15)) == 502, "Unexpected starting campaign gold")
    for path, move, stage, at_barrel in ((args.approached, 1, 10, True), (args.delivered, 2, 10, True),
                                         (args.reloaded, 2, 10, False), (args.testimony, 0, 20, False)):
        require(inspect(path, move, stage, at_barrel=at_barrel) == possessions,
                f"Courier possessions changed in {path.name}")
        print(f"Verified {path.name}", flush=True)
