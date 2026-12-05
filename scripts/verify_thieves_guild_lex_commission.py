"""Verify the fenced loot and S'krivva's 500-gold commission gate."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_turn_in import rank
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_lost_histories_commission import LUCIANA, STOCK
from verify_thieves_guild_lost_histories_turn_in import LEX, bounty
from verify_thieves_guild_recruitment import quest, reference

CALINDIL, NILAWEN = form(0x15EA9), form(0xA087)
LESSER, PETTY, COMMON = 0x382D3, 0x382D1, 0x382D5
DAIRIHILL_DESK, CANDIDATES = form(0xC231), 0xC04A


def verify_loot(state, owner, amounts):
    for base, units in amounts:
        player = state["player"]
        require(count(player, base) == units
                and all(item["owner"] == owner for item in player["inventory"] if item["base"] == form(base)),
                f"Bendu should hold {units} stolen items of type {form(base)} with their original owner")


def verify_sale(before, after, amounts):
    old_stock, new_stock = reference(before, STOCK), reference(after, STOCK)
    for base, units in amounts:
        require(count(before["player"], base) - count(after["player"], base) == units
                and count(new_stock, base) - count(old_stock, base) == units
                and all(item["owner"] == LUCIANA for item in new_stock["inventory"] if item["base"] == form(base)),
                f"Luciana should buy {units} stolen items of type {form(base)}")
    payment = count(after["player"], GOLD) - count(before["player"], GOLD)
    require(payment > 0 and fenced(after) == fenced(before) + payment,
            "The fenced amount should increase by the proceeds paid to Bendu")


def verify_course(refused, mystic_loot, mystic_fenced, shop_loot, qualified, accepted):
    for state in (refused, mystic_loot, mystic_fenced, shop_loot, qualified, accepted):
        require(rank(state) == 4 and bounty(state) == 0 and not state["native_crime"]["incidents"],
                "The commission should be earned as a Cat Burglar with no bounty")
    for state in (refused, mystic_loot, mystic_fenced, shop_loot, qualified):
        require(quest(state, LEX)["stage"] == 0, "S'krivva should withhold the assignment until the acceptance dialogue")
    require(fenced(refused) == fenced(mystic_loot) == 400
            and fenced(mystic_fenced) == fenced(shop_loot) == 477
            and fenced(qualified) >= 500,
            "Only fencing should advance the ledger past the 500-gold threshold")
    verify_loot(mystic_loot, CALINDIL, ((LESSER, 3), (PETTY, 1)))
    verify_loot(shop_loot, NILAWEN, ((COMMON, 2),))
    verify_sale(mystic_loot, mystic_fenced, ((LESSER, 3), (PETTY, 1)))
    verify_sale(shop_loot, qualified, ((COMMON, 2),))
    mission = quest(accepted, LEX)
    require(mission["stage"] == 10 and mission["running"] and fenced(qualified) == fenced(accepted)
            and count(reference(accepted, DAIRIHILL_DESK), CANDIDATES) == 1,
            "The accepted assignment should place one List of Candidates in Dairihill's desk")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("refused", "mystic_loot", "mystic_fenced", "shop_loot", "qualified", "accepted"):
        parser.add_argument(name, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the stolen gem sales and Taking Care of Lex's 500-gold commission gate.")
