"""Verify Martin accepts the armor, completes MQ09 and gives the Miscarcand lead."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events
from verify_sancre_shrine import ARMOR, QUEST


MISCARCAND = form(0x01E72E)


def check(path, owner):
    state = load_save(path)
    quests = {q["quest"]: q for q in state["quests"]}
    complete, lead = quests[QUEST], quests[MISCARCAND]
    require(not complete["running"] and complete["stage"] == 100
            and {80, 90, 100}.issubset(complete["completed_stages"]), f"{path}: incomplete armor delivery")
    player = state["player"]
    require(player["actor_values"]["health.current"] > 0 and count(player, ARMOR) == 0,
            f"{path}: the player should have survived and given Martin the cuirass")
    require(not any(i["context"] == owner or i["unit"] == form(0x026EAE) + "@oblivion.esm/object/unit=0"
                    for i in state["script_instances"]),
            f"{path}: the delivered cuirass still owns script state")
    require({form(0x026D6E), form(0x026EF5)} <= set(state["spoken_dialogue_infos"]),
            f"{path}: missing Martin's acceptance or his next assignment")
    marker = next(ref for ref in state["references"] if ref["key"] == form(0x0175AF))
    require(marker["custom_state"].get("native.map_marker.reveal", 0) & 1,
            f"{path}: missing Miscarcand map marker")
    require(lead["stage"] == 10 and lead["running"] and lead["journal"][-1]["stage"] == 10,
            f"{path}: missing Miscarcand lead")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "delivered", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = load_save(args.before)
    require(count(before["player"], ARMOR) == 1 and
            next(q for q in before["quests"] if q["quest"] == QUEST)["stage"] == 80,
            f"{args.before}: expected the recovered cuirass")
    owner = next(i["script_owner"] for i in before["player"]["inventory"] if i["base"] == form(ARMOR))
    require(owner and owner.startswith("dynamic:inventory-script:"), "Missing cuirass script owner")
    for checkpoint in (args.delivered, args.reloaded):
        check(checkpoint, owner)
    verify_events(args.log, [f"setstage quest={QUEST} stage=90",
                             f"removeitem owner={before['player']['reference']} item={form(ARMOR)} count=1",
                             f"setstage quest={QUEST} stage=100", f"setstage quest={MISCARCAND} stage=10"])
    print("Verified Blood of the Divines completion and Martin's Miscarcand assignment through reload.")
