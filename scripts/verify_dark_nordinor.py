"""Check Nordinor’s weapon sale, repurchase and restored merchant stock in four campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, sold):
    state = load_save(path)
    player = state["player"]
    chest = next(row for row in state["references"] if row["key"] == form(0x181C28))
    quest = next(row for row in state["quests"] if row["quest"] == form(0x253BB))
    require(quest["stage"] == 20, f"Unexpected Faelian journal in {path.name}")
    require(count(player, 0x347EB) == int(not sold) and count(chest, 0x347EB) == int(sold),
            "Sufferthorn was lost or duplicated")
    blade = next(item for item in (chest if sold else player)["inventory"] if item["base"] == form(0x347EB))
    require(blade["owner"] == (form(0x3E17E) if sold else "null"), "Incorrect Sufferthorn ownership")
    require(count(player, 0x4E0A9) == 0 and count(chest, 0x4E0A9) == 5, "Skooma stock changed during weapon trade")
    silver = next(item for item in player["inventory"] if item["base"] == form(0x25224))
    require(silver["owner"] == form(0x29F82) and silver["ownership_rank"] == 0,
            "The Mythic Dawn dagger changed ownership")
    return count(player, 0xF), blade["condition"], blade["charge"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "sold", "repurchased", "sale_reloaded"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--sale-price", required=True, type=int)
    parser.add_argument("--purchase-price", required=True, type=int)
    args = parser.parse_args()
    initial, condition, charge = inspect(args.before, False)
    require(args.sale_price > 0 and args.purchase_price > 0 and condition > 0 and charge > 0,
            "Expected positive offers and an enchanted weapon")
    proceeds = initial + args.sale_price
    require(inspect(args.sold, True) == (proceeds, condition, charge), "Incorrect sale proceeds or weapon state")
    require(inspect(args.repurchased, False) == (proceeds - args.purchase_price, condition, charge),
            "Repurchase changed the weapon or charged the wrong amount")
    require(inspect(args.sale_reloaded, True) == (proceeds, condition, charge), "Sale state changed across restart")
    print("Verified Nordinor’s Sufferthorn sale, repurchase, and the restored sale checkpoint.")
