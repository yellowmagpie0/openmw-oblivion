"""Verify the Kvatch Sigil Stone, the return from Oblivion and the saved siege state."""

import argparse
import math
import re
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame
from verify_noon_inscription import count


def verify(stone, log, returned, cold, reload_log):
    siege, sigil, gate, exit_door, ilend = map(form, (0x224D8, 0x32D44, 0x1E8A3, 0x1E8A5, 0x98138))
    source = load_save(stone)
    quests = {q["quest"]: q for q in source["quests"]}
    quest = quests[siege]
    player = source["player"]
    require(quest["stage"] == 40 and 25 in quest["completed_stages"]
            and count(player, 0x93EF5) == 1 and player["cell"] == form(0x1D4D5)
            and math.dist(player["position"][:3], (0, 30, 332)) < 220,
            f"{stone}: expected to stand at the stone with the earned key and Ilend's agreement")
    trace = log.read_text(errors="replace")
    awards = re.findall(r"additem owner=dynamic:player:0+1 list=content:oblivion.esm:05e1d9 "
                        r"item=(content:oblivion.esm:[0-9a-f]+) count=1", trace)
    require(len(awards) == 1, f"{log}: expected one leveled sigil stone")
    item_id = int(awards[0].rsplit(":", 1)[1], 16)
    closed = f"closed-oblivion-gate ref={gate} exit={exit_door}"
    stage = f"setstage quest={siege} stage=50"
    verify_events(log, [f"result=animated ref={form(0x85F69)}",
                        f"result=teleport ref={form(0x85FA4)}",
                        f"result=teleport ref={form(0xC529F)}",
                        f"result=teleport ref={form(0x1DAA4)}",
                        "Bruma save requested KvatchAtSigilStone",
                        f"moveto ref={ilend} marker={form(0x91229)}",
                        f"playgroup ref={sigil} group=unequip played=true",
                        f"item={awards[0]} count=1", closed,
                        f"gate-collapse ref={gate} played=true", stage,
                        "Bruma save requested KvatchGateClosedForAllies"])
    require(trace.count(closed) == trace.count(stage) == 1, f"{log}: repeated closure or siege stage")
    verify_events(reload_log, ["Loading saved game 'KvatchGateClosedForAllies'",
                               "Bruma save requested KvatchGateClosureReloaded"])
    restart_trace = reload_log.read_text(errors="replace")
    require(all(event not in restart_trace for event in (closed, stage, f"item={awards[0]} count=1")),
            f"{reload_log}: closure or reward replayed after reload")

    for path in (returned, cold):
        state = load_save(path)
        current = {q["quest"]: q for q in state["quests"]}
        updated = current[siege]
        refs = {ref["key"]: ref for ref in state["references"]}
        player = state["player"]
        require(updated["running"] and updated["stage"] == 50
                and updated["completed_stages"] == [*quest["completed_stages"], 50]
                and updated["journal"] == [*quest["journal"], {"stage": 50, "entries": [1], "unresolved": False}],
                f"{path}: missing siege journal directing the player to report to Savlian")
        require(current[QUEST] == quests[QUEST] and counters(state) == counters(source) == [6, 0, 0, 6],
                f"{path}: unexpected change to Allies for Bruma")
        anchor = next(instance for instance in state["script_instances"]
                      if instance["context"] == sigil and instance["unit"].startswith(form(0x1E899) + "@"))
        require(refs[gate]["custom_state"].get("obscript.destroyed")
                and anchor["locals"][0]["value"] == 0 and anchor["locals"][3]["value"] == 1,
                f"{path}: gate destruction or stone script completion was lost")
        require(player["cell"] == form(0xDB46) and player["actor_values"]["health.current"] > 0
                and math.dist(player["position"][:3], (-144786, -16707, 11400)) < 220,
                f"{path}: incorrect landing outside Kvatch")
        require(count(player, item_id) == count(source["player"], item_id) + 1
                and fame(state) == fame(source) + 1, f"{path}: incorrect sigil reward or Fame")
        life = next(a for a in state["native_actor_life"] if a["actor"] == ilend)
        require(life["phase"] == 0 and refs[ilend]["cell"] == player["cell"],
                f"{path}: Ilend did not return alive to the gate")
        require(state["quest_book_flags"].get(form(0x93EF5)) is False,
                f"{path}: siege key remains a quest item")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stone", "log", "returned", "cold", "reload_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Kvatch Sigil Stone, gate closure, stage 50 and the return through reload.")
