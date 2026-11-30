"""Check the Skingrad sigil reward, gate collapse and return through a restart."""
import argparse
import math
import re
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame
from verify_noon_inscription import count


def verify(before, log, returned, reloaded):
    source = load_save(before)
    gate, partner, sigil = map(form, (0x270F8, 0x91CA2, 0xC4752))
    quest = next(q for q in source["quests"] if q["quest"] == QUEST)
    require(quest["journal"][-1]["stage"] == 22 and source["player"]["cell"] == form(0x4D9DE)
            and math.dist(source["player"]["position"][:3], (9, -490, 218)) < 100,
            f"{before}: expected the player at the final approach to the sigil stone with Skingrad's request open")
    events = log.read_text(encoding="utf-8", errors="replace")
    awards = re.findall(r"additem owner=dynamic:player:0+1 list=content:oblivion.esm:05e1d9 "
                        r"item=(content:oblivion.esm:[0-9a-f]+) count=1", events)
    require(len(awards) == 1, f"{log}: expected one leveled sigil stone award")
    item_id = int(awards[0].rsplit(":", 1)[1], 16)
    verify_events(log, [f"playgroup ref={sigil} group=unequip played=true", f"item={awards[0]} count=1",
                        f"closed-oblivion-gate ref={gate} exit={partner}", f"gate-collapse ref={gate} played=true",
                        f"setstage quest={QUEST} stage=41"])
    for path in (returned, reloaded):
        state = load_save(path)
        updated = next(q for q in state["quests"] if q["quest"] == QUEST)
        refs = {r["key"]: r for r in state["references"]}
        player = state["player"]
        require(updated["running"] and updated["stage"] == 50
                and updated["journal"] == [*quest["journal"], {"stage": 41, "entries": [0], "unresolved": False}]
                and counters(state) == [1, 41, 0, 2], f"{path}: missing Skingrad report objective")
        require(refs[gate]["custom_state"].get("obscript.destroyed")
                and all(not refs[form(k)]["enabled"] for k in (0x26F23, 0x3E473)),
                f"{path}: incorrect gate or soldiers after collapse")
        require(player["cell"] == form(0x807A) and math.dist(player["position"][:3], (-50889, 2347, 7941)) < 160
                and player["actor_values"]["health.current"] > 0, f"{path}: incorrect Tamriel landing")
        require(count(player, item_id) == count(source["player"], item_id) + 1 and fame(state) == fame(source) + 2,
                f"{path}: wrong sigil stone or Fame reward")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "returned", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Skingrad sigil stone, gate closure and return.")
