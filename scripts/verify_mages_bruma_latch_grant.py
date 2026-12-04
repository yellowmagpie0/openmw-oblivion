"""Verify Volanaro's original spell grant and its cold reload."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


QUEST = form(0x2CBC8)
LATCH = form(0x1CEED)
MAGE = form(0x105D6)
PLAYER = "dynamic:player:0000000000000001"


def inspect(path, expected_stage, learned):
    state = load_save(path)
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["stage"] == expected_stage and quest["running"], f"{path}: wrong journal stage")
    require(state["player"]["class"] == MAGE, f"{path}: wrong player class")
    player = next(actor for actor in state["native_actor_values"] if actor["actor"] == PLAYER)
    require(player["values"][20][0] >= 25, f"{path}: Alteration is below Apprentice")
    spells = state.get("player_spell_overrides", {})
    require(spells.get(LATCH, False) is learned, f"{path}: wrong learned spell ownership")
    return state["native_crime"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("source", "learned", "reloaded", "trace"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    crime = inspect(args.source, 10, False)
    require(inspect(args.learned, 20, True) == crime, "Learning the spell changed crime")
    require(inspect(args.reloaded, 20, True) == crime, "Cold load changed crime")
    verify_events(args.trace, [
        f"setstage quest={QUEST} stage=20",
        f"addspell actor={PLAYER} spell={LATCH}",
    ])
    print("Verified Volanaro's spell grant and the Mage checkpoint after a cold reload.")
