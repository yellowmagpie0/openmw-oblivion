"""Check the earned book and soul gem sales from stock stolen at the Fair Deal."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_commission import DAR_JEE_STOCK
from verify_thieves_guild_fair_deal_loot import MISDIRECTION, NILAWEN
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import quest, reference

BOOK = 0x2457F
GEM = 0x382D6
DAR_JEE = form(0x34E76)


def verify_course(refused, before, book, gem):
    for state in (refused, before, book, gem):
        player = next(actor for actor in state["native_actor_values"] if actor["actor"].startswith("dynamic:player:"))
        require(not (player.get("bounty") or {}).get("normal", 0) and not state["native_crime"]["incidents"]
                and quest(state, MISDIRECTION)["stage"] == 0,
                "Expected no reported crime and Misdirection still awaiting a commission")
    for state in (refused, before):
        player = state["player"]
        require(fenced(state) == 237 and count(player, GOLD) == 725,
                "The attempted sale must leave the original ledger and gold intact")
        for base in (BOOK, GEM):
            require(count(player, base) == 1 and any(item["base"] == form(base) and item["owner"] == NILAWEN
                    for item in player["inventory"]), f"Expected stolen shop stock {form(base)} before sale")
    for prior, after, base, price in ((before, book, BOOK, 8), (book, gem, GEM, 45)):
        require(fenced(after) - fenced(prior) == price
                and count(after["player"], GOLD) - count(prior["player"], GOLD) == price,
                f"The sale of {form(base)} must pay and credit {price} gold")
        stock = reference(after, DAR_JEE_STOCK)
        require(count(after["player"], base) == 0 and count(reference(prior, DAR_JEE_STOCK), base) == 0
                and count(stock, base) == 1 and any(item["base"] == form(base) and item["owner"] == DAR_JEE
                    for item in stock["inventory"]), f"Dar Jee should take ownership of {form(base)}")
    require(count(book["player"], GEM) == 1 and fenced(gem) == 290,
            "Expected separate book and gem sales and a total of 290 fenced gold")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("refused", "before", "book", "gem"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the refused baseline and both earned sales of stolen shop stock to Dar Jee.")
