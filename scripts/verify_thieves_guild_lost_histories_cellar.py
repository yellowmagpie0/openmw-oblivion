"""Check the secret route to Amusei and his rescue with the Pale Lady still alive."""

import argparse
import math
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_lost_histories_commission import AMUSEI, LARTHJAR
from verify_thieves_guild_misdirection_turn_in import LOST_HISTORIES
from verify_thieves_guild_recruitment import quest, reference

WINE_CELLAR = form(0x2D619)
DINING_HALL = form(0x2EEA0)
SECRET_BARREL = form(0x8397E)
PORTCULLIS = form(0x8343E)
PALE_LADY = form(0x838CF)
CHAMELEON, SECRET_KEY = 0x84AEB, 0x838CE


def verify_course(approach, freed, escort, dining):
    require(quest(approach, LOST_HISTORIES)["stage"] == 40
            and reference(approach, SECRET_BARREL)["custom_state"]["obscript.animation_group"] == "forward"
            and reference(approach, PORTCULLIS)["custom_state"]["locked"]
            and count(approach["player"], CHAMELEON) == 1,
            "The secret barrel should reveal the locked portcullis before the Chameleon attempt")
    for state, cell in ((approach, WINE_CELLAR), (freed, WINE_CELLAR), (escort, WINE_CELLAR), (dining, DINING_HALL)):
        player = state["player"]
        actor = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
        require(player["cell"] == cell and fenced(state) == 400
                and count(player, GOLD) == count(approach["player"], GOLD)
                and not (actor.get("bounty") or {}).get("normal", 0) and not state["native_crime"]["incidents"],
                "The cellar route and rescue should preserve the ledger, gold, and clean record")
    for state in (freed, escort, dining):
        mission = quest(state, LOST_HISTORIES)
        gate = reference(state, PORTCULLIS)["custom_state"]
        require(mission["stage"] == 50 and {45, 50}.issubset(mission["completed_stages"])
                and not gate["locked"] and gate["unlocked_with_lockpick"]
                and gate["lockpick_auto_attempts"] == 1 and count(state["player"], SECRET_KEY) == 0,
                "Bendu should find Theranis and free Amusei by picking the portcullis")
        require(count(state["player"], CHAMELEON) == 0 and reference(state, PALE_LADY)["enabled"]
                and not any(row["actor"] == PALE_LADY and row["phase"] != 0 for row in state["native_actor_life"])
                and state["native_death_counts"] == approach["native_death_counts"],
                "The Chameleon scroll should be spent and the Pale Lady should survive")
        require(reference(state, LARTHJAR)["cell"] != reference(approach, LARTHJAR)["cell"],
                "The rescue should also move Larthjar out of the dungeon")
    before = reference(freed, AMUSEI)["position"][:3]
    after = reference(escort, AMUSEI)["position"][:3]
    require(math.dist(before, after) > 512 and math.dist(after, escort["player"]["position"][:3]) < 384,
            "Amusei should follow Bendu out of the prison chamber into the upper tunnel")
    require(reference(dining, AMUSEI)["cell"] == DINING_HALL
            and reference(dining, PALE_LADY)["cell"] == WINE_CELLAR,
            "Amusei should cross the load door with Bendu and leave the Pale Lady in the cellar")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("approach", "freed", "escort", "dining"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the cellar infiltration, picked portcullis, and live escort past the Pale Lady.")
