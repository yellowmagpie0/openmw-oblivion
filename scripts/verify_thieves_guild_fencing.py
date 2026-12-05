"""Check earned saves from the first Thieves Guild fencing threshold."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_recruitment import FENCING, TAXES, quest, reference

GOLD = 0xF
LOOT = (0x229B8, 0x229BA, 0x3A863)
LOOT_KEYS = frozenset(map(form, LOOT))
ROHSSAN = form(0x1C14C)
ROHSSAN_KEY = 0x1D157
ONGAR = form(0x35ECA)
ONGAR_STOCK = form(0xC3EB)


def fenced(state):
    return state["player"]["actor_values"].get("pc_amount_sold_stolen", 0)


def weapon_stacks(owner):
    return [stack for stack in owner["inventory"] if stack["base"] in LOOT_KEYS]


def verify_sale(before, after, bases=LOOT):
    before_player, after_player = before["player"], after["player"]
    before_stock, after_stock = (reference(state, ONGAR_STOCK) for state in (before, after))
    gold = count(after_player, GOLD) - count(before_player, GOLD)
    require(gold > 0 and fenced(after) - fenced(before) == gold, "Fencing must count the actual payment")
    sold = 0
    for base in bases:
        removed = count(before_player, base) - count(after_player, base)
        require(removed in (0, 1) and count(after_stock, base) - count(before_stock, base) == removed,
                f"Incorrect stock transfer for {form(base)}")
        sold += removed
    require(sold > 0, "No stolen goods reached Ongar")


def verify_course(bypass, refused, zero, before, first, threshold, accepted):
    require(fenced(bypass) == 0 and quest(bypass, TAXES)["stage"] == 10,
            "The baseline did not reproduce the no-sale commission bypass")
    require(fenced(zero) == 0 and quest(zero, TAXES)["stage"] == 0 and quest(zero, FENCING)["stage"] == 20,
            "Armand did not defer the commission at zero fenced gold")
    require(fenced(refused) == fenced(first), "The baseline changed the saved fencing total")
    require(weapon_stacks(first["player"]) == weapon_stacks(refused["player"])
            and count(first["player"], GOLD) == count(refused["player"], GOLD)
            and reference(first, ONGAR_STOCK)["inventory"] == reference(refused, ONGAR_STOCK)["inventory"],
            "The refused offer changed inventory or gold")
    require(fenced(before) == 0, "The candidate checkpoint already recorded a sale")
    require(len(weapon_stacks(before["player"])) == len(LOOT)
            and all(stack["owner"] == ROHSSAN for stack in weapon_stacks(before["player"]))
            and count(before["player"], ROHSSAN_KEY) == 1
            and not before["native_crime"]["incidents"],
            "Expected the pickpocketed shop key and the owned loot from a burglary without reported crimes")
    verify_sale(before, first)
    require(0 < fenced(first) < 50 and quest(first, TAXES)["stage"] == 0,
            "Expected a completed sale below the first threshold")
    verify_sale(first, threshold)
    require(fenced(threshold) >= 50 and quest(threshold, FENCING)["stage"] == 25,
            "Independent Thievery did not record the first threshold")
    require(any(stack["owner"] == ONGAR for stack in weapon_stacks(reference(threshold, ONGAR_STOCK))),
            "Ongar did not take ownership of the fenced goods")
    require(fenced(accepted) == fenced(threshold) and quest(accepted, TAXES)["stage"] == 10,
            "The total did not survive reload and the first commission was not accepted")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("bypass", "refused", "zero", "before", "first", "threshold", "accepted"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the baseline refusal and bypass, completed fencing sales, threshold, and cold commission handoff.")
