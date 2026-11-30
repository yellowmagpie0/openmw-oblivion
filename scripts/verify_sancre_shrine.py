"""Verify the four Blades at the shrine and the recovery of Tiber Septim's armor."""

import argparse
import math
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events


QUEST = form(0x01E72B)
ARMOR = 0x01FECF
TOMB = form(0x033C06)
BLADES = (0x0364C9, 0x0364CD, 0x0364BE, 0x035DAD)
BARRIERS = (0x0C4C1B, 0x0C4C1C, 0x0C4C1D, 0x0C4C1A)


def check(path, stage):
    state = load_save(path)
    player = state["player"]
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    refs = {r["key"]: r for r in state["references"]}
    require(quest["stage"] == stage and quest["running"], f"{path}: unexpected quest progress")
    require(player["actor_values"]["health.current"] > 0 and count(player, ARMOR) == int(stage == 80),
            f"{path}: incorrect player health or armor count")
    require(all(refs[form(ref)]["enabled"] == (i == 3 and stage == 53)
                for i, ref in enumerate(BARRIERS)), f"{path}: incorrect barrier state")
    if stage == 53:
        require(player["cell"] == form(0x033C05), f"{path}: expected the Catacombs")
        script = next(s for s in state["script_instances"] if s["unit"] == form(0x026EAC) + "@oblivion.esm/quest/unit=0")
        require(script["locals"][0] == {"type": "number", "value": 4}, f"{path}: expected four freed Blades")
    else:
        require(player["cell"] == TOMB and {55, 56, 70}.issubset(quest["completed_stages"]),
                f"{path}: missing shrine sequence")
    if stage == 80:
        armor = next(item for item in player["inventory"] if item["base"] == form(ARMOR))
        owners = [entry["context"] for entry in state["script_instances"]
                  if entry["unit"] == form(0x026EAE) + "@oblivion.esm/object/unit=0"]
        require(armor["script_owner"] and armor["script_owner"].startswith("dynamic:inventory-script:")
                and armor["script_owner"] in owners and form(0x033C3E) not in owners,
                f"{path}: the armor's script did not transfer to inventory")
    if stage == 70:
        for blade, marker in zip(BLADES, range(0x036654, 0x036658)):
            ghost, destination = refs[form(blade)], refs[form(marker)]
            require(ghost["cell"] == destination["cell"] == TOMB and
                    math.dist(ghost["position"][:3], destination["position"][:3]) < 100,
                    f"{path}: {form(blade)} did not reach its marker")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("freed", "dispelled", "recovered", "reloaded", "shrine_log", "pickup_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, stage in ((args.freed, 53), (args.dispelled, 70), (args.recovered, 80), (args.reloaded, 80)):
        check(path, stage)
    verify_events(args.shrine_log, [f"setstage quest={QUEST} stage={stage}" for stage in (53, 55, 56, 70)])
    verify_events(args.pickup_log, ["inventory add event: item=" + form(ARMOR), f"setstage quest={QUEST} stage=80",
                                    "interaction: kind=take result=taken ref=" + form(0x033C3E)])
    print("Verified all four shrine arrivals, barrier removal and armor recovery through reload.")
