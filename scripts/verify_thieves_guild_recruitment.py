"""Verify the first Thieves Guild quest's earned saves and flag replays."""

import argparse
from pathlib import Path

from verify_kvatch_topic_learning import known_topics
from verify_noon_inscription import count, form, load_save, require

CONTEST = form(0x355E1)
FINDING = form(0x355DF)
DIARY = 0x355ED
DESK = form(0x35E7D)
METHREDHEL = form(0x34E99)
GUILD = form(0x24164)
TAXES = form(0x3486D)
FENCING = form(0x1EE46)
BRIEFING_TOPICS = {("oblivion.esm", 0x355CC), ("oblivion.esm", 0x7DF9)}


def quest(state, key):
    return next(row for row in state["quests"] if row["quest"] == key)


def reference(state, key):
    return next(row for row in state["references"] if row["key"] == key)


def verify_contest(state, expected_flag):
    require(state["player"]["class"] == form(0x2378F), "Bendu did not keep the Thief class")
    started = quest(state, CONTEST)
    require(started["running"] and started["stage"] == 10, "Expected the initial diary contest")
    require(quest(state, FINDING)["stage"] == 100, "Finding the Thieves Guild is incomplete")
    require(count(reference(state, DESK), DIARY) == 1 and count(state["player"], DIARY) == 0,
            "The contest did not stock exactly one diary")
    require(state["quest_book_flags"].get(METHREDHEL) is expected_flag,
            "Incorrect quest flag for Methredhel")


def verify_stolen(state):
    require(quest(state, CONTEST)["stage"] == 40, "Expected the direct diary theft")
    require(count(reference(state, DESK), DIARY) == 0 and count(state["player"], DIARY) == 1,
            "Expected the desk's diary in Bendu's inventory")
    require(len(state["native_crime"]["incidents"]) == 0, "A crime was reported during the diary theft")


def verify_joined(state):
    player = state["player"]
    finished = quest(state, CONTEST)
    require(finished["stage"] == 100 and not finished["running"]
            and finished["completed_stages"] == [10, 40, 50, 100], "Unexpected contest outcome")
    factions = dict(next(row for row in state["native_actor_bases"] if row["base"] == form(7))["factions"])
    require(factions.get(GUILD) == 0, "Armand did not award the Pickpocket rank")
    require(count(player, DIARY) == 0, "Armand did not take the diary")
    require(quest(state, TAXES)["running"] and quest(state, TAXES)["stage"] == 0 and quest(state, FENCING)["running"],
            "The next commission or fencing progression is unavailable")
    values = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    require(values["reputation"]["infamy"] == 1, "The guild enrollment should award one Infamy")
    require(state["quest_book_flags"].get(METHREDHEL) is False,
            "The completed contest did not clear Methredhel’s quest flag")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("stolen", type=Path)
    parser.add_argument("started", type=Path)
    parser.add_argument("stolen_fixed", type=Path)
    parser.add_argument("joined", type=Path)
    parser.add_argument("reloaded", type=Path)
    args = parser.parse_args()
    verify_contest(load_save(args.baseline), None)
    verify_stolen(load_save(args.stolen))
    verify_contest(load_save(args.started), True)
    verify_stolen(load_save(args.stolen_fixed))
    verify_joined(load_save(args.joined))
    verify_joined(load_save(args.reloaded))
    require(not BRIEFING_TOPICS & known_topics(args.baseline)[1], "Baseline had the briefing topics")
    for path in (args.started, args.joined, args.reloaded):
        require(BRIEFING_TOPICS <= known_topics(path)[1], f"Missing briefing topics in {path.name}")
    print("Verified the baseline contest, diary transfer, fixed start and handoff, and cold resave.")
