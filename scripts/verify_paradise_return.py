"""Verify Mankar's defeat, the collapse, and the Amulet's return to Martin."""
import argparse
from pathlib import Path

from verify_great_stone_delivery import MARTIN, PARADISE
from verify_noon_inscription import count, form, load_save, require, verify_events


AMULET = 0x250A0
MANKAR = form(0x3392D)
DRAGONFIRES = form(0x2A38F)


def check_speech(state):
    require(state["player"]["cell"] == form(0x1FB1E) and count(state["player"], AMULET) == 0,
            "The player must start in Carac Agaialor without the Amulet")
    require(next(q for q in state["quests"] if q["quest"] == PARADISE)["stage"] == 80,
            "Mankar must finish his speech before battle")
    require(set(map(form, range(0x8B09E, 0x8B0A9))) <= set(state["spoken_dialogue_infos"]),
            "The eleven speech responses must be recorded")


def check_recovery(state):
    require(count(state["player"], AMULET) == 1, "The return must grant one Amulet")
    death = next(a for a in state["native_actor_life"] if a["actor"] == MANKAR)
    require(death["phase"] == 1 and death["killer"] == state["player"]["reference"], "Mankar must fall to the player")


def check_assignment(state):
    quests = {q["quest"]: q for q in state["quests"]}
    quest = quests[PARADISE]
    require(quest["stage"] == 100 and not quest["running"]
            and {78, 79, 80, 85, 89, 90, 91, 92, 95, 100} <= set(quest["completed_stages"]),
            "Paradise must be complete")
    require(quests[DRAGONFIRES]["running"] and quests[DRAGONFIRES]["stage"] == 5, "Missing escort assignment")
    martin = next(a for a in state["references"] if a["key"] == MARTIN)
    amulets = [i for i in martin["inventory"] if i["base"] == form(AMULET)]
    require(count(state["player"], AMULET) == 0 and count(martin, AMULET) == 1
            and any(i["equipped_slots"] for i in amulets), "Martin must receive and wear the Amulet")


def verify(before, recovered, assigned, reloaded, log):
    check_speech(load_save(before))
    check_recovery(load_save(recovered))
    for path in (assigned, reloaded):
        check_assignment(load_save(path))
    check_collapse(log)


def check_collapse(log):
    verify_events(log, [f"setstage quest={PARADISE} stage=89", "triggerhitshader strength=4",
                        "moveto ref=dynamic:player:", f"setstage quest={PARADISE} stage=90",
                        f"item={form(AMULET)} count=1", "look actor=" + form(0x375A0),
                        f"setstage quest={PARADISE} stage=95", f"setstage quest={DRAGONFIRES} stage=5"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("before", "recovered", "assigned", "reloaded", "log"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    verify(**vars(args))
    print("Verified the palace confrontation, collapse, Amulet hand-in and cold restart.")
