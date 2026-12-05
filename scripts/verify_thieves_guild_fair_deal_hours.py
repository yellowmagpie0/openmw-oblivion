"""Check that Nilawen opens the Fair Deal and keeps it open through her service hours."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require
from verify_thieves_guild_fencing import fenced
from verify_thieves_guild_recruitment import quest, reference

NILAWEN = form(0xA123)
SERVICE = form(0x23637)
DOORS = tuple(map(form, (0x2FF9A, 0x2FFD5)))
MISDIRECTION = form(0x36332)


def nilawen_ai(state):
    return next(actor for actor in state["actor_ai"] if actor["actor"] == NILAWEN)


def locks(state):
    return tuple(reference(state, door)["custom_state"]["locked"] for door in DOORS)


def verify_course(blocked, dawn, open_shop, midday, closed):
    require(8 <= blocked["clock"]["hour"] < 20 and locks(blocked) == (True, True)
            and nilawen_ai(blocked)["package"] == SERVICE and nilawen_ai(blocked)["phase"] == 7,
            "Expected the service package to finish early and relock both doors on the old build")
    require(dawn["clock"]["hour"] < 8 and locks(dawn) == (True, True),
            "Both doors should start locked before opening")
    require(8 <= open_shop["clock"]["hour"] < midday["clock"]["hour"] < 20,
            "Sample opening and a later time during the same service window")
    for state in (open_shop, midday):
        ai = nilawen_ai(state)
        require(locks(state) == (False, False) and ai["package"] == SERVICE and ai["phase"] == 6,
                "Nilawen should stay on duty with both doors unlocked")
    require(20 <= closed["clock"]["hour"] < 24 and locks(closed) == (True, True)
            and nilawen_ai(closed)["package"] != SERVICE,
            "Both doors should lock after she finishes her shift")
    for state in (dawn, open_shop, midday, closed):
        player = next(actor for actor in state["native_actor_values"] if actor["actor"].startswith("dynamic:player:"))
        bounty = player.get("bounty") or {}
        require(quest(state, MISDIRECTION)["stage"] == 0 and fenced(state) == fenced(blocked)
                and not bounty.get("normal", 0) and not state["native_crime"]["incidents"],
                "The shop schedule should preserve the commission, fencing ledger and crime record")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("blocked", "dawn", "open_shop", "midday", "closed"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the daytime stall, opening, service hours, and evening relock.")
