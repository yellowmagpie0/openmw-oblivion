"""Check the earned Luciana sales and the Lost Histories commission."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_turn_in import rank
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_misdirection_turn_in import LOST_HISTORIES
from verify_thieves_guild_recruitment import quest, reference

LUCIANA = form(0xA10A)
STOCK = form(0xC3ED)
HAMLOF = form(0x15EA0)
AMULET, RING, NECKLACE = 0x3802D, 0x38023, 0x38027
AMUSEI = form(0x34A7)
AMUSEI_BASE = form(0x3563B)
PALE_LADY_MARKER = form(0x838CD)
LARTHJAR = form(0xBD61)
BLOOD_TRAIL = (form(0x83437), form(0x83438))


def verify_sale(before, after, base):
    payment = count(after["player"], GOLD) - count(before["player"], GOLD)
    old_stock, new_stock = reference(before, STOCK), reference(after, STOCK)
    require(payment > 0 and fenced(after) == fenced(before) + payment,
            f"The sale of {form(base)} should credit the paid price to the ledger")
    require(count(after["player"], base) == count(before["player"], base) - 1
            and count(new_stock, base) == count(old_stock, base) + 1
            and all(item["owner"] == LUCIANA for item in new_stock["inventory"] if item["base"] == form(base)),
            f"Luciana should take one copy of {form(base)} into her stock")


def verify_course(refused, before, amulet_sold, rings_taken, first_sold, second_sold, qualified, accepted):
    before_commission = (refused, before, amulet_sold, rings_taken, first_sold, second_sold, qualified)
    for state in (*before_commission, accepted):
        player = next(row for row in state["native_actor_values"] if row["actor"] == state["player"]["reference"])
        require(rank(state) == 4 and not (player.get("bounty") or {}).get("normal", 0)
                and not state["native_crime"]["incidents"], "Expected Cat Burglar and a clean burglary and fencing route")
    for state in before_commission:
        require(quest(state, LOST_HISTORIES)["stage"] == 0,
                "Lost Histories should await commission acceptance")
    require(fenced(refused) == fenced(before) == 301 and fenced(second_sold) < 400 == fenced(qualified),
            "The final sale should meet the 400-gold requirement exactly")
    require(fenced(amulet_sold) == fenced(rings_taken) and count(rings_taken["player"], RING) == 2
            and all(item["owner"] == HAMLOF for item in rings_taken["player"]["inventory"] if item["base"] == form(RING)),
            "Bendu should carry two stolen rings before fencing them")
    for prior, after, base in ((before, amulet_sold, AMULET), (rings_taken, first_sold, RING),
                               (first_sold, second_sold, RING), (second_sold, qualified, NECKLACE)):
        verify_sale(prior, after, base)

    mission = quest(accepted, LOST_HISTORIES)
    require(mission["running"] and mission["stage"] == 10 and fenced(accepted) == fenced(qualified),
            "S'krivva should grant Lost Histories without changing the fencing total")
    require(reference(accepted, AMUSEI)["cell"] == reference(accepted, PALE_LADY_MARKER)["cell"]
            and accepted["quest_book_flags"].get(AMUSEI_BASE) is True
            and all(reference(accepted, key)["enabled"] for key in (LARTHJAR, *BLOOD_TRAIL)),
            "The commission should protect Amusei, move him to the wine cellar, and enable the prisoner and clues")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("refused", "before", "amulet_sold", "rings_taken", "first_sold", "second_sold", "qualified",
                       "accepted"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified Luciana's sales, the 400-gold fencing gate, and the Lost Histories commission.")
