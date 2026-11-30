"""Check that surviving siege attackers leave the battlefield when the player returns."""

import argparse
from pathlib import Path

from verify_bruma_gates import GREAT_GATE
from verify_noon_inscription import form, load_save, require


SIEGE_LISTS = {form(n) for n in (0x05C00B, 0x05C00C, 0x05C00D, 0x05C017, 0x03AB93, 0x03AB94, 0x03ABA0)}


def attackers(state):
    return {r["key"]: r for r in state["references"]
            if r["custom_state"].get("native.spawn.requested_base") in SIEGE_LISTS}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "returned", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = load_save(args.before)
    wave = attackers(before)
    life = {a["actor"]: a["phase"] for a in before["native_actor_life"]}
    living = {key for key, ref in wave.items() if ref["enabled"] and life[key] == 0}
    dead = {key for key, ref in wave.items() if ref["enabled"] and life[key] == 1}
    require(living and dead, "Expected both surviving siege attackers and casualties before the return")
    log = args.log.read_text()
    return_log = log[log.index("closed-oblivion-gate ref=" + form(0x02756E)):]
    for key in living:
        unit = wave[key]["custom_state"]["native.spawn.script"]
        event = f"event=onload unit={unit}@oblivion.esm/object/unit=0 instance={key}"
        require(return_log.count(event) == 1 and "disable ref=" + key in return_log,
                f"{key}: missing authored cleanup on return")
    for path in (args.returned, args.reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == GREAT_GATE)
        require(quest["stage"] == 50 and state["player"]["actor_values"]["health.current"] > 0,
                f"{path}: missing battlefield victory")
        after = attackers(state)
        require(after.keys() == wave.keys() and all(not after[key]["enabled"] for key in living)
                and all(after[key]["enabled"] for key in dead), f"{path}: siege survivors or casualties changed incorrectly")
    print(f"Verified {len(living)} living siege attackers disabled and {len(dead)} casualties preserved through reload.")
