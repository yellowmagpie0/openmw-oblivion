"""Check the authored sigil reward, Chorrol gate collapse and return after restarting."""
import argparse
import math
import re
from pathlib import Path

from verify_chorrol_aid_request import ALLIES, QUEST, form, load_save, require, verify_events
from verify_chorrol_gate_crossing import GATE, RETURN_GATE
from verify_martin_artifact import fame
from verify_noon_inscription import count


def verify(before, log, returned, reloaded):
    source = load_save(before)
    quest = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(quest["completed_stages"] == [10, 24] and source["player"]["cell"] == form(0x47753)
            and math.dist(source["player"]["position"][:3], (1, 32, 339)) < 350,
            f"{before}: expected the player by the sigil stone with Chorrol's request open")
    events = log.read_text(encoding="utf-8", errors="replace")
    awards = re.findall(r"additem owner=dynamic:player:0+1 list=content:oblivion.esm:05e1d9 "
                        r"item=(content:oblivion.esm:[0-9a-f]+) count=1", events)
    require(len(awards) == 1, f"{log}: expected one leveled sigil stone award")
    stone = awards[0]
    stone_id = int(stone.rsplit(":", 1)[1], 16)
    verify_events(log, [f"playgroup ref={form(0xC4742)} group=unequip played=true",
                        f"item={stone} count=1", f"closed-oblivion-gate ref={GATE} exit={RETURN_GATE}",
                        f"gate-collapse ref={GATE} played=true", f"setstage quest={QUEST} stage=42"])
    for path in (returned, reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        refs = {ref["key"]: ref for ref in state["references"]}
        player = state["player"]
        require(quest["running"] and quest["stage"] == 42 and quest["completed_stages"] == [10, 24, 42]
                and quest["journal"][-1] == {"stage": 42, "entries": [0], "unresolved": False},
                f"{path}: missing the objective to report back to the Countess")
        require(refs[GATE]["custom_state"].get("obscript.destroyed") and all(not refs[k]["enabled"] for k in ALLIES),
                f"{path}: incorrect gate or soldiers after collapse")
        require(player["cell"] == form(0xF329) and math.dist(player["position"][:3], (-62944, 83993, 14563)) < 160
                and player["actor_values"]["health.current"] > 0, f"{path}: incorrect Chorrol landing")
        require(count(player, stone_id) == count(source["player"], stone_id) + 1 and fame(state) == fame(source) + 2,
                f"{path}: wrong sigil stone or Fame reward")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "returned", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the sigil stone award, Chorrol gate collapse, journal and return through reload.")
