"""Verify the remote wait and recovered Methredhel warning on earned saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_travel import AMANTIUS_HOUSE, behavior
from verify_thieves_guild_recruitment import quest
from verify_thieves_guild_taxes import ELVEN

FIND_PLAYER = form(0x9187)
BUST = 0x8032


def verify_course(before, remote, parked, manual, automatic):
    initial_ai = behavior(before)
    require(quest(before, ELVEN)["stage"] == 30
            and initial_ai["phase"] == 7 and initial_ai["package"] == FIND_PLAYER,
            "The baseline did not reach the premature Find completion")
    remote_ai = behavior(remote)
    ai = behavior(parked)
    require(quest(parked, ELVEN)["stage"] == 30 and ai["package"] == FIND_PLAYER and ai["phase"] == 5
            and ai["cell"] == AMANTIUS_HOUSE and parked["player"]["cell"] != AMANTIUS_HOUSE
            and ai["last_valid_position"] == remote_ai["last_valid_position"],
            "The recovered Find should wait at its starting position while Bendu is elsewhere")
    for state in (manual, automatic):
        require(quest(state, ELVEN)["stage"] == 50 and state["player"]["cell"] == AMANTIUS_HOUSE,
                "Methredhel did not give her warning in Amantius's house")
        require(count(state["player"], BUST) == 1 and not state["native_crime"]["incidents"],
                "Methredhel's handoff changed the bust inventory or reported a crime")
    require(quest(manual, ELVEN) == quest(automatic, ELVEN),
            "The recovered greeting recorded different quest progress from the manual conversation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "remote", "parked", "manual", "automatic"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the remote Find wait and both routes through Methredhel's warning.")
