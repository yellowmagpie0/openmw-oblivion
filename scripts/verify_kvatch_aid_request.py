"""Verify the six-city player's request at Kvatch and re-entry into its siege gate."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_noon_inscription import count


def verify(before, log, request, inside, reload_log, moved):
    savlian, gate, siege, keeper = map(form, (0x28A7A, 0x1E8A3, 0x224D8, 0x878D5))
    source = load_save(before)
    aid = next(q for q in source["quests"] if q["quest"] == QUEST)
    verify_events(log, ["Loading saved game 'SixAlliesAtSavlian'",
                        f"setstage quest={QUEST} stage=32", f"actor={savlian} info={form(0x26EA6)}",
                        "Bruma save requested KvatchRequestsSiege", f"result=teleport ref={gate}",
                        "Bruma save requested SixAlliesInsideKvatchGate"])
    for path in (request, inside):
        state = load_save(path)
        quests = {q["quest"]: q for q in state["quests"]}
        entries = quests[QUEST]["journal"]
        require(quests[QUEST]["running"] and entries == [*aid["journal"],
                {"stage": 32, "entries": [0], "unresolved": False}] and counters(state) == counters(source) == [6, 0, 0, 6],
                f"{path}: expected six allies and Savlian's outstanding request")
        refs = {r["key"]: r for r in state["references"]}
        require(quests[siege]["stage"] == 30 and not refs[gate]["custom_state"].get("obscript.destroyed")
                and count(refs[keeper], 0x93EF5) == 1 and count(state["player"], 0x93EF5) == 0,
                f"{path}: expected an open gate and the key still on its keeper")
        require(all(not refs[form(key)]["enabled"] for key in (0x26F1A, 0x3E471)),
                f"{path}: Kvatch already sent aid")
        if path == request:
            player, captain = state["player"], refs[savlian]
            require(player["cell"] == captain["cell"]
                    and math.dist(player["position"][:3], captain["position"][:3]) < 160,
                    f"{path}: expected the player beside Savlian after the audience")
        else:
            exit_door = refs[form(0x1E8A5)]
            player = state["player"]
            require(player["cell"] == exit_door["cell"]
                    and math.dist(player["position"][:3], exit_door["position"][:3]) < 650,
                    f"{path}: expected arrival near the return gate")

    verify_events(reload_log, ["Loading saved game 'SixAlliesInsideKvatchGate'",
                               "Bruma save requested KvatchGateMovementReloaded"])
    cold = load_save(moved)
    player = cold["player"]
    require(player["cell"] == exit_door["cell"]
            and math.dist(player["position"][:3], state["player"]["position"][:3]) > 450,
            f"{moved}: expected player movement after loading inside the gate")
    corpses = {form(0x927A9), form(0x927AF)}
    poses = {a["actor"]: a for a in source["native_actor_ragdolls"] if a["actor"] in corpses}
    require(poses.keys() == corpses and all(a["asset_hash"] == "68fa1720885ee9505caee976cda99556"
            for a in poses.values()), f"{before}: expected original Oblivion skeleton snapshots")
    for path, saved in ((inside, state), (moved, cold)):
        life = {a["actor"]: a["phase"] for a in saved["native_actor_life"]}
        require(poses == {a["actor"]: a for a in saved["native_actor_ragdolls"] if a["actor"] in corpses}
                and all(life[key] == 1 for key in corpses), f"{path}: lost corpse pose or life state")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "request", "inside", "reload_log", "moved"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Savlian's outstanding request and physical return to the Kvatch gate world.")
