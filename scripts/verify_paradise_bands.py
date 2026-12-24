"""Check Kathutet's greeting, duel and the Bands of the Chosen through a fresh process."""
import argparse
from pathlib import Path

from verify_great_stone_delivery import PARADISE
from verify_noon_inscription import count, form, load_save, require, verify_events


KATHUTET = form(0x3C807)
BANDS = 0x3C803


def check(path, stage, wearer):
    return check_state(load_save(path), path, stage, wearer)


def check_state(state, path, stage, wearer):
    quest = next(q for q in state["quests"] if q["quest"] == PARADISE)
    body = next((r for r in state["references"] if r["key"] == KATHUTET), None)
    life = next((a for a in state["native_actor_life"] if a["actor"] == KATHUTET), None)
    require(body is not None and life is not None, f"{path}: missing Kathutet reference or life state")
    player = state["player"]
    require(quest["stage"] == stage and quest["running"], f"{path}: quest stage")
    if stage == 20:
        require(life["phase"] == 0 and count(player, BANDS) == 0, f"{path}: before Kathutet")
        return
    require(life["phase"] == 1 and life["killer"] == player["reference"], f"{path}: duel outcome")
    require(form(0x3E8F7) in state["spoken_dialogue_infos"], f"{path}: missing battle choice")
    require(count(body, BANDS) == (stage == 32) and count(player, BANDS) == (stage == 45),
            f"{path}: bands did not transfer exactly once")
    if stage == 45:
        item, = [i for i in player["inventory"] if i["base"] == form(BANDS)]
        require(bool(item["equipped_slots"]) == wearer and item["script_owner"].startswith("dynamic:inventory-script:"),
                f"{path}: equipped state or script identity")
        return item["script_owner"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("hill", "duel", "loot", "equipped", "reloaded", "log"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    check(args.hill, 20, False)
    check(args.duel, 32, False)
    owner = check(args.loot, 45, False)
    for path in (args.equipped, args.reloaded):
        require(check(path, 45, True) == owner, f"{path}: replaced script identity")
    verify_events(args.log, [f"Native dialogue menu: actor={KATHUTET} info={form(0x3C93C)}",
                             f"event=__result unit={form(0x3E8F7)}@", f"setstage quest={PARADISE} stage=32",
                             f"actor={KATHUTET} killer=dynamic:player:", f"setstage quest={PARADISE} stage=45",
                             "messagebox text=The Bands glow red briefly as they lock around your wrists."])
    print("Verified Kathutet's conversation, duel, transfer and equipping of the bands through reload.")
