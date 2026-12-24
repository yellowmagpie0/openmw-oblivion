"""Verify the battlefield hand-in to Martin and the start of Paradise across a cold reload."""

import argparse
from pathlib import Path

from verify_bruma_gates import DEFENSE, GREAT_GATE, MARTIN
from verify_great_gate_victory import STONE
from verify_miscarcand_delivery import fame
from verify_noon_inscription import count, form, load_save, require, verify_events


PARADISE = form(0x00C20B)
GREETING = form(0x03D7ED)


def check_delivery(state, path, expected_fame):
    quests = {q["quest"]: q for q in state["quests"]}
    require(all(quests[k]["stage"] == 100 and not quests[k]["running"] for k in (DEFENSE, GREAT_GATE)),
            f"{path}: unfinished battle or gate quest")
    require(quests[GREAT_GATE]["completed_stages"][-2:] == [60, 100]
            and quests[PARADISE]["running"] and quests[PARADISE]["stage"] == 10
            and quests[PARADISE]["journal"][-1] == {"stage": 10, "entries": [0], "unresolved": False},
            f"{path}: missing delivery or Paradise journal")
    require(count(state["player"], STONE) == 0 and fame(state) == expected_fame
            and GREETING in state["spoken_dialogue_infos"], f"{path}: incorrect stone, fame or conversation")
    require(any(a["actor"] == MARTIN and a["phase"] == 0 for a in state["native_actor_life"]),
            f"{path}: Martin did not survive the battle")


def check_conversation(log, player):
    verify_events(log, [f"event=__result unit={GREETING}@", f"setstage quest={GREAT_GATE} stage=60",
                        f"removeitem owner={player} item={form(STONE)} count=1",
                        f"setstage quest={GREAT_GATE} stage=100", f"setstage quest={PARADISE} stage=10"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "assigned", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = load_save(args.before)
    player = before["player"]["reference"]
    require(count(before["player"], STONE) == 1, "Missing Great Sigil Stone before delivery")
    for path in (args.assigned, args.reloaded):
        state = load_save(path)
        check_delivery(state, path, fame(before) + 2)
    check_conversation(args.log, player)
    print("Verified Martin's battlefield hand-in, fame reward, completed Great Gate and Paradise assignment through reload.")
