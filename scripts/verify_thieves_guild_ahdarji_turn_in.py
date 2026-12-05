"""Verify both Ahdarji rewards, Amusei's relocation, and the Misdirection handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_turn_in import HEIRLOOM
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import GUILD, quest, reference
from verify_thieves_guild_taxes import infamy

MISDIRECTION = form(0x36332)
RING = 0x35E95
AMUSEI = form(0x34A7)
SKINGRAD_MARKER = form(0x34A4)
LEYAWIIN_MAT = form(0x359A3)
SKINGRAD_MAT = form(0x34A5)
CELL_DOOR = form(0x256EE)
PROTECTED = (form(0x34E8C), form(0x34E8D))


def rank(state):
    player = next(row for row in state["native_actor_bases"] if row["base"] == form(7))
    return dict(player["factions"]).get(GUILD)


def verify_course(escaped, returned_without_payment, blocked, prepared, finished, reloaded):
    require(quest(escaped, HEIRLOOM)["stage"] == 60 and count(escaped["player"], RING) == 1,
            "Expected Bendu to escape with one ring")
    require(quest(prepared, HEIRLOOM)["stage"] == 70 and count(prepared["player"], RING) == 0
            and count(prepared["player"], GOLD) == count(escaped["player"], GOLD) + 200,
            "Ahdarji should take the ring and pay the doubled reward")
    require(quest(returned_without_payment, HEIRLOOM)["stage"] == 70
            and count(returned_without_payment["player"], RING) == 1
            and count(returned_without_payment["player"], GOLD) == count(escaped["player"], GOLD),
            "The old Ahdarji result should advance the journal without taking the ring or paying")
    heirloom = quest(blocked, HEIRLOOM)
    require(heirloom["stage"] == 80 and heirloom["running"]
            and not quest(blocked, MISDIRECTION)["running"]
            and count(blocked["player"], GOLD) == count(returned_without_payment["player"], GOLD)
            and rank(blocked) == rank(returned_without_payment),
            "The old stage result should stop before S'krivva's reward and promotion")

    for state in (finished, reloaded):
        heirloom = quest(state, HEIRLOOM)
        misdirection = quest(state, MISDIRECTION)
        require(heirloom["stage"] == 100 and not heirloom["running"]
                and 100 in heirloom["completed_stages"]
                and misdirection["running"] and misdirection["stage"] == 0,
                "The final report should finish the commission and open Misdirection")
        require(count(state["player"], RING) == 0
                and count(state["player"], GOLD) == count(prepared["player"], GOLD) + 200
                and rank(state) == 3 and infamy(state) == infamy(prepared) + 2,
                "S'krivva should pay 200 gold and award Prowler and two Infamy once")
        gold = [stack for stack in reference(state, AMUSEI)["inventory"] if stack["base"] == form(GOLD)]
        require(len(gold) == 1 and gold[0]["count"] == 3 and gold[0].get("negative_count"),
                "Amusei should retain one signed three-gold inventory entry")
        require(reference(state, AMUSEI)["cell"] == reference(state, SKINGRAD_MARKER)["cell"]
                and reference(state, CELL_DOOR)["lock_level"] == 40,
                "The final report should move Amusei to Skingrad and relock his cell")
        require(not reference(state, LEYAWIIN_MAT)["enabled"]
                and reference(state, SKINGRAD_MAT)["enabled"]
                and all(state["quest_book_flags"].get(key) is False for key in PROTECTED),
                "The stage-100 result should swap Amusei's bed and clear the Countess's and Hlidara's quest flags")

    for state in (returned_without_payment, blocked, prepared, finished, reloaded):
        require(fenced(state) == fenced(escaped) and not state["native_crime"]["incidents"],
                "Returning the ring should preserve the fence total and leave no reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("escaped", "returned_without_payment", "blocked", "prepared", "finished", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the doubled reward, repaired final report, Prowler promotion, and cold Misdirection handoff.")
