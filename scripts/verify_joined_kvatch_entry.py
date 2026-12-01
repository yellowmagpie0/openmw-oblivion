"""Verify the joined Weynon-to-Kvatch course through cold reload inside the gate."""

import argparse
from math import dist
from pathlib import Path

from tes4_runtime_state import load_save
from verify_kvatch_gate_entry import LANDING, in_oblivion
from verify_noon_inscription import count, form, require, verify_events
from verify_weynon_amulet_handoff import AMULET, DELIVER, FIND_HEIR, matching_event


SIEGE, ENTRANCE, SAVLIAN, GATE = map(form, (0x0224D8, 0x01E895, 0x028A7A, 0x01E8A3))
GATE_POSITION = (-144798.6, -16498.9, 11381.2)


def read(path):
    state = load_save(path)
    quests = {q["quest"]: q for q in state["quests"]}
    player = state["player"]
    require(player["actor_values"]["health.current"] > 0, f"{path}: player died")
    require(quests[DELIVER]["stage"] == 100 and not quests[DELIVER]["running"]
            and count(player, AMULET) == 0, f"{path}: lost the Amulet delivery")
    return state, quests[FIND_HEIR], quests[SIEGE]


def verify(departed, barricade, approach, entered, reloaded, road_events, gate_events, cold_events,
           road_trace, baseline_trace, gate_trace):
    _, heir, siege = read(departed)
    require(heir["running"] and heir["stage"] == 10 and siege["stage"] == 0,
            "Expected Jauffre's lead at the start of the road")
    source = matching_event(road_events, "save-complete", departed)
    arrival = matching_event(road_events, "save-complete", barricade)
    require(source["pid"] == arrival["pid"] and source["sequence"] < arrival["sequence"],
            "The earned arrival must come from the Weynon road process")
    for path, inside in ((approach, False), (entered, True), (reloaded, True)):
        state, heir, siege = read(path)
        player = state["player"]
        require(heir["running"] and heir["stage"] == 40
                and {10, 40} <= set(heir["completed_stages"]),
                f"{path}: missing Savlian's briefing")
        require(siege["running"] and siege["stage"] == 10
                and {5, 8, 10} <= set(siege["completed_stages"]),
                f"{path}: missing the agreement to enter the gate")
        require(in_oblivion(state) == int(inside), f"{path}: incorrect MS48 plane state")
        if inside:
            require(player["cell"] == ENTRANCE and dist(player["position"][:3], LANDING) < 32,
                    f"{path}: not at the authored Oblivion landing")
        else:
            require(player["cell"] != ENTRANCE and dist(player["position"][:3], GATE_POSITION) < 350,
                    f"{path}: not at the exterior gate")
    replay = matching_event(gate_events, "load-complete", barricade)
    before = matching_event(gate_events, "save-complete", approach)
    after = matching_event(gate_events, "save-complete", entered)
    require(replay["pid"] == before["pid"] == after["pid"] != arrival["pid"]
            and replay["sequence"] < before["sequence"] < after["sequence"],
            "The gate crossing must continue the earned arrival")
    load = matching_event(cold_events, "load-complete", entered)
    save = matching_event(cold_events, "save-complete", reloaded)
    require(load["pid"] == save["pid"] != after["pid"] and load["sequence"] < save["sequence"],
            "Expected a fresh process to load and resave the gate entrance")
    greeting = f"actor={SAVLIAN} info={form(0x024853)} choices=2"
    interruption = f"actor={SAVLIAN} info={form(0x17C45E)} choices=0"
    decision = f"actor={SAVLIAN} info={form(0x098143)}"
    verify_events(road_trace, [f"result=teleport ref={form(0x0260E5)}", f"setstage quest={SIEGE} stage=0",
                               "Bruma save requested WeynonCourseAtKvatchBarricade"])
    verify_events(baseline_trace, [greeting, interruption])
    verify_events(gate_trace, [f"setstage quest={SIEGE} stage=5", greeting, decision,
                               f"setstage quest={FIND_HEIR} stage=40",
                               f"setstage quest={SIEGE} stage=8", f"setstage quest={SIEGE} stage=10",
                               f"actor={SAVLIAN} info={form(0x028030)}", f"result=teleport ref={GATE}"])
    require(interruption not in gate_trace.read_text(errors="replace").split(decision, 1)[0],
            "A second greeting replaced Savlian's choices")
    for trace in (road_trace, gate_trace):
        log = trace.read_text(errors="replace")
        require("acceptance-command " not in log and "Fast travelled " not in log,
                f"{trace}: expected ordinary player movement across the road and gate")



if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("departed", "barricade", "approach", "entered", "reloaded", "road_events", "gate_events",
                 "cold_events", "road_trace", "baseline_trace", "gate_trace"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Find the Heir, Savlian's briefing and the first gate through restart.")
