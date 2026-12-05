"""Check Amusei's escape bounty, the recovered book, and S'krivva's reward."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_ahdarji_turn_in import rank
from verify_thieves_guild_fencing import GOLD, fenced
from verify_thieves_guild_lost_histories_cellar import PALE_LADY
from verify_thieves_guild_lost_histories_commission import AMUSEI, AMUSEI_BASE, BLOOD_TRAIL
from verify_thieves_guild_lost_histories_jail import QUEST_SCRIPT
from verify_thieves_guild_misdirection_turn_in import LOST_HISTORIES
from verify_thieves_guild_recruitment import quest, reference
from verify_thieves_guild_taxes import infamy

BOOK = 0xBF8C
BOOK_REF, THERANIS = form(0xBF8D), form(0x838CC)
LEX, TAMRIEL_ESCAPE_CELL = form(0x36334), form(0xA7CA)
SKINGRAD_BOOK_CELL = form(0xA7A8)
ESCAPE_CRIME_GOLD, PC_SPOTTED = 6, 7


def escape_locals(state):
    script = next(row for row in state["script_instances"] if row["unit"].startswith(QUEST_SCRIPT + "@"))
    return tuple(script["locals"][slot]["value"] for slot in (ESCAPE_CRIME_GOLD, PC_SPOTTED))


def bounty(state):
    actor = next(row for row in state["native_actor_values"] if row["actor"] == state["player"]["reference"])
    return actor["bounty"]["normal"]


def verify_course(courtyard, charged, escaped, clue, recovered, finished, reloaded):
    require(quest(courtyard, LOST_HISTORIES)["stage"] == 50 and escape_locals(courtyard) == (500, 0),
            "The replay should begin at the courtyard before a guard has spotted the escape")
    for state, stage in ((charged, 50), (escaped, 51)):
        require(quest(state, LOST_HISTORIES)["stage"] == stage and escape_locals(state) == (500, 1)
                and bounty(state) == bounty(courtyard) + 500,
                "A guard should add the 500-gold escape bounty once, until Amusei gives the clue")
    require(escaped["player"]["cell"] == TAMRIEL_ESCAPE_CELL and clue["player"]["cell"] == TAMRIEL_ESCAPE_CELL
            and reference(clue, AMUSEI)["cell"] == TAMRIEL_ESCAPE_CELL,
            "Amusei should follow Bendu out of the castle and join him at the Skingrad escape point")
    require(quest(clue, LOST_HISTORIES)["stage"] == 52 and escape_locals(clue) == (-500, 1)
            and bounty(clue) == bounty(courtyard) and reference(clue, BOOK_REF)["enabled"]
            and count(clue["player"], BOOK) == 0,
            "Amusei's book clue should remove the escape bounty and leave the book available to find")
    require(quest(recovered, LOST_HISTORIES)["stage"] == 60
            and recovered["player"]["cell"] == SKINGRAD_BOOK_CELL and count(recovered["player"], BOOK) == 1,
            "Taking the hidden book in Skingrad should carry one copy and advance the journal")

    for state in (courtyard, charged, escaped, clue, recovered, finished, reloaded):
        require(fenced(state) == 400 and rank(state) == 4
                and state["native_death_counts"] == courtyard["native_death_counts"]
                and not any(row["actor"] == PALE_LADY and row["phase"] != 0 for row in state["native_actor_life"]),
                "The escort and reward should preserve fencing, rank, and the nonlethal escape")
    for state in (courtyard, charged, escaped, clue, recovered):
        require(count(state["player"], GOLD) == count(courtyard["player"], GOLD),
                "The escape bounty should affect the bounty ledger without spending inventory gold")
    for state in (finished, reloaded):
        histories, lex = quest(state, LOST_HISTORIES), quest(state, LEX)
        require(histories["stage"] == 100 and not histories["running"]
                and {51, 52, 60, 65, 70, 100}.issubset(histories["completed_stages"])
                and lex["stage"] == 0 and lex["running"],
                "S'krivva should close Lost Histories and start Taking Care of Lex")
        require(count(state["player"], GOLD) == count(recovered["player"], GOLD) + 400
                and infamy(state) == infamy(recovered) + 2 and bounty(state) == bounty(courtyard)
                and count(state["player"], BOOK) == 0,
                "S'krivva should take the book and award 400 gold and two Infamy exactly once")
        require(not state["quest_book_flags"].get(AMUSEI_BASE, False)
                and all(not reference(state, key)["enabled"] for key in (*BLOOD_TRAIL, THERANIS)),
                "Completion should clear Amusei's quest flag and disable the corpse and blood trail")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("courtyard", "charged", "escaped", "clue", "recovered", "finished", "reloaded"):
        parser.add_argument(name, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified Amusei's live escort, the escape bounty and its removal, and the cold Lex handoff.")
