"""Verify the joined Weynon Amulet delivery and its fresh-process reload."""

import argparse
import hashlib
import json
from pathlib import Path

from tes4_runtime_state import load_save
from verify_noon_inscription import count, form, require, verify_events


DELIVER, FIND_HEIR, HOUSE, JAUFFRE, PRIORY = map(form, (0x01E724, 0x01E725, 0x0260DF, 0x01CB98, 0x01E6ED))
AMULET = 0x0250A0


def matching_event(log, event, save):
    with save.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    matches = []
    for line in log.read_text().splitlines():
        record = json.loads(line)
        if record["event"] == event and record.get("save_sha256") == digest and record.get("result") == "committed":
            matches.append(record)
    require(len(matches) == 1, f"{log}: expected one {event} for {save}")
    return matches[0]


def verify_chain(stages):
    pids = set()
    for events, source, destination in stages:
        load = matching_event(events, "load-complete", source)
        save = matching_event(events, "save-complete", destination)
        require(load["pid"] == save["pid"] and load["pid"] not in pids and load["sequence"] < save["sequence"],
                f"{events}: expected a fresh process to load the preceding checkpoint and create the next save")
        pids.add(load["pid"])


def inspect(path, delivered):
    state = load_save(path)
    player = state["player"]
    quests = {q["quest"]: q for q in state["quests"]}
    refs = {ref["key"]: ref for ref in state["references"]}
    delivery, heir = quests[DELIVER], quests[FIND_HEIR]
    require(player["cell"] == HOUSE and player["actor_values"]["health.current"] > 0,
            f"{path}: expected a living player in Weynon House")
    require(count(player, AMULET) == int(not delivered), f"{path}: wrong Amulet count")
    require(delivery["stage"] == (100 if delivered else 40) and delivery["running"] != delivered
            and heir["stage"] == (10 if delivered else 0),
            f"{path}: wrong delivery or Find the Heir progress")
    if delivered:
        require({25, 40, 42, 50, 100} <= set(delivery["completed_stages"])
                and delivery["journal"][-1] == {"stage": 100, "entries": [0], "unresolved": False}
                and heir["running"] and heir["journal"][-1]["stage"] == 10,
                f"{path}: missing authored quest results")
    require(refs[PRIORY]["enabled"] and not refs[PRIORY]["deleted"], f"{path}: Weynon Priory marker is unavailable")
    return state


def verify(shore, before, delivered, reloaded, road_events, handoff_events, cold_events, road_log, handoff_log):
    verify_chain(((road_events, shore, before), (handoff_events, before, delivered),
                  (cold_events, delivered, reloaded)))
    inspect(before, delivered=False)
    original = inspect(delivered, delivered=True)
    cold = inspect(reloaded, delivered=True)
    for state in (original, cold):
        heard = set(state["spoken_dialogue_infos"])
        require(form(0x01E74A) in heard and {form(0x01E74D), form(0x01E74E)} & heard,
                "Missing Jauffre's Amulet acceptance or Martin's location")
    for quest in (DELIVER, FIND_HEIR):
        require(next(q for q in original["quests"] if q["quest"] == quest)
                == next(q for q in cold["quests"] if q["quest"] == quest),
                f"Quest progress changed during the restart: {quest}")
    verify_events(road_log, [f"setstage quest={DELIVER} stage=40", f"showmap ref={PRIORY} flags=3",
                             f"result=teleport ref={form(0x02461D)}", "Bruma save requested WeynonHouseBeforeAmulet"])
    verify_events(handoff_log, [f"setstage quest={DELIVER} stage=42",
                               f"removeitem owner={original['player']['reference']} item={form(AMULET)} count=1",
                               f"actor={JAUFFRE} info={form(0x01E74A)}",
                               f"setstage quest={DELIVER} stage=50", f"setstage quest={DELIVER} stage=100",
                               f"setstage quest={DELIVER} stage=25", f"setstage quest={FIND_HEIR} stage=10"])
    for log in (road_log, handoff_log):
        text = log.read_text(errors="replace")
        require("acceptance-command " not in text and "Fast travelled " not in text,
                f"{log}: found an injected gameplay command or a travel shortcut")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("shore", "before", "delivered", "reloaded", "road_events", "handoff_events", "cold_events",
                 "road_log", "handoff_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the earned Amulet's delivery, Jauffre's replies and Find the Heir through restart.")
