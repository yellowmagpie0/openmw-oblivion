"""Verify the Great Welkynd Stone pickup and the resulting changes in Morimath."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events


QUEST = form(0x01E72E)
STONE = 0x0345AF
PLACED = form(0x01E6FC)
SCRIPT = form(0x00BD2B) + "@oblivion.esm/object/unit=0"


def verify_save(path):
    state = load_save(path)
    player = state["player"]
    refs = {r["key"]: r for r in state["references"]}
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["stage"] == 30 and quest["journal"][-1]["stage"] == 30,
            f"{path}: missing the journal entry to return the stone to Martin")
    require(player["cell"] == form(0x0160A2) and player["actor_values"]["health.current"] > 0
            and count(player, STONE) == 1, f"{path}: expected the player and one stone in Morimath")
    require(refs[PLACED]["deleted"] and refs[PLACED]["custom_state"]["count"] == 0,
            f"{path}: the placed stone still exists")
    owner = next(i["script_owner"] for i in player["inventory"] if i["base"] == form(STONE))
    instances = [s for s in state["script_instances"] if s["unit"] == SCRIPT]
    require(owner and owner.startswith("dynamic:inventory-script:") and len(instances) == 1
            and instances[0]["context"] == owner and instances[0]["locals"] == [{"type": "number", "value": 1}],
            f"{path}: the inventory stone should own its initialized script")
    require(all(refs[form(ref)]["enabled"] and refs[form(ref)]["cell"] == player["cell"]
                for ref in (0x018138, 0x0C5B42, 0x0C5B43))
            and not refs[form(0x00C09D)]["enabled"], f"{path}: wrong guardians or lights")
    require(all(refs[form(ref)]["lock_level"] == 90 and refs[form(ref)]["custom_state"]["locked"]
                for ref in (0x022906, 0x024E76)), f"{path}: both pit gates should be locked")


def verify_pickup(log):
    verify_events(log, [f"event=onadd unit={SCRIPT}", f"disable ref={form(0x066EF3)}",
                             f"setstage quest={QUEST} stage=30", f"enable ref={form(0x018138)}",
                             *(f"playgroup ref={form(ref)} group=forward played=true"
                               for ref in (0x022904, 0x022833, 0x022834, 0x022835)),
                             f"result=taken ref={PLACED} base={form(STONE)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("pickup", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.pickup, args.reloaded):
        verify_save(path)
    verify_pickup(args.log)
    print("Verified the Great Welkynd Stone, its quest update and Morimath encounter through reload.")
