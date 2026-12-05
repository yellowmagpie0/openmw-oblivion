"""Verify Armand's reward and the bust's placement in an inactive cell."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_elven_opening import BUST, BUST_REFERENCE, PROTECTED
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_recruitment import GUILD, quest, reference
from verify_thieves_guild_taxes import ELVEN, infamy

HEIRLOOM = form(0x35DE0)
UNDERCROFT = form(0x35030)
BUST_MARKER = form(0x8044)
MYVRYNA = form(0x3529B)
PRISON_MARKER = form(0x904DC)


def restored_busts(state):
    return [row for row in state["references"] if row["base"] == form(BUST)
            and row["key"].startswith("dynamic:native-reference:") and not row["deleted"]]


def verify_course(prepared, blocked, finished, reloaded):
    require(quest(prepared, ELVEN)["stage"] == 75 and quest(prepared, ELVEN)["running"],
            "Expected the checkpoint after Lex's investigation")
    require(quest(blocked, ELVEN)["stage"] == 100 and quest(blocked, ELVEN)["running"]
            and not quest(blocked, HEIRLOOM)["running"] and not restored_busts(blocked),
            "The blocked turn-in must preserve the interrupted final result")
    require(all(blocked["quest_book_flags"].get(key) for key in PROTECTED),
            "The interrupted result should still protect Lex and Myvryna")

    for state in (blocked, finished, reloaded):
        factions = dict(next(row["factions"] for row in state["native_actor_bases"] if row["base"] == form(7)))
        require(factions.get(GUILD) == 2 and infamy(state) == infamy(prepared) + 2,
                "Armand did not confer the Bandit rank and two Infamy")
        require(count(state["player"], GOLD) == count(prepared["player"], GOLD) + 100
                and fenced(state) == fenced(prepared) and not state["native_crime"]["incidents"],
                "The reward should add 100 gold without changing fenced sales or reporting a crime")
        require(reference(state, MYVRYNA)["cell"] == reference(state, PRISON_MARKER)["cell"],
                "Armand's result did not send Myvryna to prison")
    for state in (finished, reloaded):
        elven = quest(state, ELVEN)
        heirloom = quest(state, HEIRLOOM)
        require(elven["stage"] == 100 and not elven["running"] and 100 in elven["completed_stages"],
                "The Elven Maiden did not finish its final result")
        require(heirloom["running"] and heirloom["stage"] == 0,
                "The final result did not open Ahdarji's Heirloom")
        require(all(state["quest_book_flags"].get(key) is False for key in PROTECTED),
                "The final result did not clear Lex's and Myvryna's quest flags")
        require(count(state["player"], BUST) == 0 and reference(state, BUST_REFERENCE)["deleted"],
                "The original stolen bust should stay removed")
        busts = restored_busts(state)
        require(len(busts) == 1 and busts[0]["cell"] == UNDERCROFT and busts[0]["enabled"]
                and busts[0]["position"] == reference(state, BUST_MARKER)["position"],
                "Expected one new bust at the undercroft marker")
    require(restored_busts(finished)[0]["key"] == restored_busts(reloaded)[0]["key"],
            "The returned bust lost its identity on cold reload")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("prepared", "blocked", "finished", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified the blocked stage, successful Bandit promotion, next commission, and cold bust placement.")
