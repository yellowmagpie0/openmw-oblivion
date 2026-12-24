"""Check the playable Great Sigil Stone retrieval, return to Bruma and cold victory save."""

import argparse
from pathlib import Path

from verify_bruma_gates import GREAT_GATE
from verify_noon_inscription import count, form, load_save, require, verify_events


STONE = 0x03844E
GATES = tuple(map(form, (0x02756E, 0x027574, 0x027571, 0x02756F)))


def verify(path, stage, cell):
    verify_state(load_save(path), path, stage, cell)


def verify_state(state, path, stage, cell):
    player = state["player"]
    quest = next(q for q in state["quests"] if q["quest"] == GREAT_GATE)
    require(quest["stage"] == stage and quest["running"] and 40 not in quest["completed_stages"],
            f"{path}: unexpected Great Gate stage or siege defeat")
    require(player["cell"] == form(cell) and player["actor_values"]["health.current"] > 0
            and count(player, STONE) == int(stage >= 45), f"{path}: wrong location, health or Great Sigil Stone count")
    timer = next(s["locals"] for s in state["script_instances"]
                 if s["context"] == GREAT_GATE and s["unit"].startswith(form(0x027D83) + "@"))
    require(timer[5]["value"] == int(stage < 45), f"{path}: incorrect siege timer")
    if stage == 50:
        require(quest["journal"][-1]["stage"] == 50 and {45, 48, 50} <= set(quest["completed_stages"]),
                f"{path}: missing victory journal or return")
        refs = {r["key"]: r for r in state["references"]}
        for gate in GATES:
            cs = refs[gate]["custom_state"]
            require(cs.get("obscript.destroyed") is True and cs.get("obscript.animation_group") == "unequip",
                    f"{path}: missing gate collapse for {gate}")


def verify_collapse(log, player, *, include_entrance=False):
    prefix = [f"result=teleport ref={form(0x017165)}"] if include_entrance else []
    verify_events(log, [*prefix, f"setstage quest={GREAT_GATE} stage=45",
                        f"additem owner={player} item={form(STONE)} count=1",
                        f"closed-oblivion-gate ref={GATES[0]} exit={form(0x045FF6)}",
                        f"setstage quest={GREAT_GATE} stage=48", f"setstage quest={GREAT_GATE} stage=50",
                        *(f"closed-oblivion-gate ref={gate}" for gate in GATES[1:])])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "taken", "returned", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.before, 20, 0x0165A0)
    verify(args.taken, 45, 0x0165A0)
    verify(args.returned, 50, 0x0044F1)
    verify(args.reloaded, 50, 0x0044F1)
    verify_collapse(args.log, "dynamic:player:0000000000000001", include_entrance=True)
    print("Verified the timed retrieval, one Great Sigil Stone, the Bruma victory journal and all four gate collapses through reload.")
