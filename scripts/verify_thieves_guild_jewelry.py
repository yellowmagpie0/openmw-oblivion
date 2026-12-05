"""Check the Red Diamond burglary and the second Thieves Guild fencing threshold."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import FENCING, GOLD, ONGAR, ONGAR_STOCK, fenced, verify_sale
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import ELVEN

HAMLOF = form(0x15EA0)
DISPLAY_KEY = 0x1D1FF
JEWELRY = (0x3802C, 0x38032)
JEWELRY_KEYS = frozenset(map(form, JEWELRY))


def carried_jewelry(state):
    return [stack for stack in state["player"]["inventory"] if stack["base"] in JEWELRY_KEYS]


def verify_course(locked, before, refused, sold, accepted):
    require(fenced(locked) == 53 and quest(locked, ELVEN)["stage"] == 0 and quest(locked, FENCING)["stage"] == 30,
            "Armand did not defer The Elven Maiden below 100 fenced gold")
    player = before["player"]
    require(count(player, DISPLAY_KEY) == 1 and all(count(player, base) == 1 for base in JEWELRY)
            and all(stack["owner"] == HAMLOF for stack in carried_jewelry(before))
            and not before["native_crime"]["incidents"], "Expected Hamlof's key and the two stolen pieces")
    require(fenced(refused) == fenced(before) == 53
            and count(refused["player"], GOLD) == count(player, GOLD)
            and carried_jewelry(refused) == carried_jewelry(before)
            and reference(refused, ONGAR_STOCK)["inventory"] == reference(before, ONGAR_STOCK)["inventory"],
            "The pre-fix offer should leave gold and stock unchanged")
    verify_sale(before, sold, JEWELRY)
    require(fenced(sold) >= 100 and quest(sold, FENCING)["stage"] == 35,
            "The jewelry did not unlock the second fencing threshold")
    require(any(stack["base"] in JEWELRY_KEYS and stack["owner"] == ONGAR
                for stack in reference(sold, ONGAR_STOCK)["inventory"]), "Ongar did not take ownership")
    require(fenced(accepted) == fenced(sold) and quest(accepted, ELVEN)["stage"] == 10,
            "Armand did not give the second commission at the new total")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("locked", "before", "refused", "sold", "accepted"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the jewelry burglary, pre-fix refusal, trade, and second commission.")
