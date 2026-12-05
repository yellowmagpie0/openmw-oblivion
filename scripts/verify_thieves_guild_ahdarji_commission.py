"""Check the earned fencing gate and the start of Ahdarji's Heirloom."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_turn_in import HEIRLOOM
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import FENCING, quest, reference

NECKLACE = 0x3802C
NECKLACE_PLACEMENT = form(0xC497)
HAMLOF = form(0x15EA0)
LOCKPICK = 0xA
DAR_JEE_STOCK = form(0xC3EE)
AMUSEI = form(0x34A7)
JAIL_MARKER = form(0x35E96)
ALESSIA = form(0x35334)
ALESSIA_BASE = form(0x34E8C)
HLIDARA_BASE = form(0x34E8D)
JEWELRY_BOX = form(0xA0EF)
RING = 0x35E95


def verify_course(refused, burgled, sold, reloaded, commissioned):
    require(fenced(refused) == 119 and quest(refused, FENCING)["stage"] == 40
            and quest(refused, HEIRLOOM)["stage"] == 5,
            "Expected S'krivva's refusal before the 200-gold threshold")
    require(count(refused["player"], NECKLACE) == 1 and fenced(burgled) == 119
            and reference(burgled, NECKLACE_PLACEMENT)["deleted"],
            "Expected the player to add the second necklace by taking it from the display")
    require(sum(item["count"] for item in burgled["player"]["inventory"]
                if item["base"] == form(NECKLACE) and item["owner"] == HAMLOF) == 2,
            "Both necklaces should retain Hamlof's ownership before the sale")
    require(fenced(sold) == 237 and count(sold["player"], GOLD) == count(burgled["player"], GOLD) + 118
            and count(sold["player"], NECKLACE) == 0
            and count(reference(sold, DAR_JEE_STOCK), NECKLACE) == 2,
            "Dar Jee must receive both necklaces and credit both sale prices")
    require(fenced(reloaded) == 237 and 45 in quest(reloaded, FENCING)["completed_stages"]
            and quest(reloaded, HEIRLOOM)["stage"] == 5,
            "The 200-gold milestone should persist through a fresh load before the commission")
    require(count(reloaded["player"], LOCKPICK) == count(sold["player"], LOCKPICK) + 9
            and count(reloaded["player"], GOLD) == count(sold["player"], GOLD) - 45,
            "The lockpick purchases should cost 45 gold and preserve the fencing total")
    require(quest(commissioned, HEIRLOOM)["stage"] == 10 and fenced(commissioned) == 237,
            "S'krivva should grant the ring commission after the qualifying sale")
    require(reference(commissioned, AMUSEI)["cell"] == reference(commissioned, JAIL_MARKER)["cell"],
            "The commission did not send Amusei to the Leyawiin dungeon")
    require(count(reference(commissioned, ALESSIA), RING) + count(reference(commissioned, JEWELRY_BOX), RING) == 1,
            "Expected one quest ring in the Countess's possession or her box")
    require(all(commissioned["quest_book_flags"].get(key) is True for key in (ALESSIA_BASE, HLIDARA_BASE)),
            "The commission did not protect the Countess and her steward")
    require(all(not state["native_crime"]["incidents"] for state in (refused, burgled, sold, reloaded, commissioned)),
            "A reported crime interrupted the fencing or commission route")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("refused", "burgled", "sold", "reloaded", "commissioned"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified S'krivva's fencing gate, Dar Jee's sales and supplies, and the ring commission.")
