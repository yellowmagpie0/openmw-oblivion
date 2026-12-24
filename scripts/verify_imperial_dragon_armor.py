"""Check the two-week Imperial Dragon Armor commission, collection and cold inventory."""
import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events

QUEST = form(0xADE3F)
DOOR = form(0x53701)
HEAVY = (0xADDAA, 0xADDA2, 0xADD51, 0xADD52, 0xADD4E)
LIGHT = (0xADD50, 0xADE2A, 0xADE26, 0xADE27, 0xADDA3)


def check(path, stage, worn=False):
    check_state(load_save(path), stage, worn, path)


def check_state(state, stage, worn=False, path="armor"):
    player = state["player"]
    refs = {r["key"]: r for r in state["references"]}
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["stage"] == stage and quest["running"] == (stage != 30), f"{path}: incorrect reward stage")
    require(quest["completed_stages"] == list(range(10, stage + 1, 10)), f"{path}: incomplete armor journal")
    days = state["globals"][form(0x39)]
    script = next(s for s in state["script_instances"]
                  if s["context"] == QUEST and s["unit"].startswith(form(0xADF26) + "@"))
    finish = script["locals"][0]["value"]
    require(days == finish - 14 if stage == 10 else days >= finish, f"{path}: incorrect commission deadline")
    require(player["actor_values"]["heavyarmor.base"] > player["actor_values"]["lightarmor.base"],
            "Expected the heavy armor character used in this course")
    require(all(count(player, item) == int(stage == 30) for item in HEAVY)
            and all(count(player, item) == 0 for item in LIGHT), f"{path}: incorrect armor inventory")
    if stage >= 20:
        require(refs[DOOR]["lock_level"] <= 0 and refs[form(0xAE00D)]["enabled"]
                and not refs[form(0xAE00C)]["enabled"], f"{path}: incorrect armory lock or armor selection")
    if stage == 30:
        require(player["cell"] == form(0x2C17B), f"{path}: expected the Imperial Legion armory")
    if worn:
        slots = {item["base"]: item["equipped_slots"] for item in player["inventory"]}
        require([slots[form(item)] for item in HEAVY] == [4, 2, 16, 8, 32],
                f"{path}: expected each of the five heavy pieces in its own slot")


def check_collection(log):
    verify_events(log, ["Fast travelled to Imperial City Prison",
                                        f"result=teleport ref={DOOR}", "Loading cell ICImperialLegionHQArmory",
                                        f"setstage quest={QUEST} stage=30"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("commission", "ready", "collected", "reloaded", "collection_log"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--worn", type=Path, help="cold save after equipping the reward")
    args = parser.parse_args()
    for save, stage in ((args.commission, 10), (args.ready, 20), (args.collected, 30), (args.reloaded, 30)):
        check(save, stage)
    if args.worn:
        check(args.worn, 30, worn=True)
    check_collection(args.collection_log)
    print("Verified the two-week commission, unlocked armory and all five heavy armor pieces after restarting.")
