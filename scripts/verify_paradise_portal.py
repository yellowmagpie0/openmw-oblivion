"""Verify Martin's portal ritual, Bruma statue identity, and arrival in the Savage Garden."""
import argparse
import math
from pathlib import Path

from verify_bruma_gates import MARTIN
from verify_great_stone_delivery import PARADISE
from verify_noon_inscription import form, load_save, require, verify_events

SPELL, HALL, MARKER, PORTAL, LIGHT, WELKYND, SIGIL = map(form, (
    0x88B62, 0x313AE, 0x62659, 0x653D7, 0x653DB, 0x67A33, 0x67A34))


def check_save(path, checkpoint):
    check_state(load_save(path), path, checkpoint)


def check_state(state, path, checkpoint):
    refs = {r["key"]: r for r in state["references"]}
    quest = next(q for q in state["quests"] if q["quest"] == PARADISE)
    martin = next(a for a in state["native_actor_values"] if a["actor"] == MARTIN)
    entered = checkpoint in ("arrived", "reloaded")
    require(quest["running"] and quest["stage"] == (20 if entered else 15), f"{path}: Paradise stage")
    if checkpoint == "before":
        require(not martin.get("fire_weakness") and all(refs[k]["enabled"] for k in (WELKYND, SIGIL)),
                f"{path}: expected untouched ritual")
        return
    statue, = [r for r in refs.values() if r["custom_state"].get("native.spawn.source") == state["player"]["reference"]
               and r["base"] == form(7) and r["cell"] == refs[MARKER]["cell"]]
    require(math.dist(statue["position"][:3], refs[MARKER]["position"][:3]) < 100
            and statue["custom_state"].get("obscript.destroyed") and statue["custom_state"].get("obscript.ghost")
            and abs(statue["custom_state"]["scale"] - 1.8) < 0.01, f"{path}: Bruma statue placement or flags")
    require(refs[MARTIN]["cell"] == HALL and not refs[MARTIN]["custom_state"].get("obscript.destroyed"),
            f"{path}: Martin was used as the statue")
    if checkpoint == "cast":
        def item_stacks(items):
            return sorted((i["base"], i["count"], i["equipped_slots"]) for i in items)
        expected = [i for i in state["player"]["inventory"] if i["base"] != form(0x2CF9F)]
        require(item_stacks(statue["inventory"]) == item_stacks(expected), f"{path}: statue inventory or equipment")
        effect, = martin["fire_weakness"]
        require(effect["spell"] == SPELL and effect["magnitude"] == 1 and 0 < effect["remaining"] <= 10
                and martin["values"][61][1] == -1, f"{path}: missing timed weakness on Martin")
    if checkpoint == "expired":
        require(not martin.get("fire_weakness") and not martin["values"][61][1], f"{path}: weakness did not expire after reloading the cast")
    if checkpoint == "open" or entered:
        require(all(not refs[k]["enabled"] for k in (WELKYND, SIGIL)), f"{path}: ritual stones still present")
    if checkpoint == "open":
        require(refs[LIGHT]["enabled"] and refs[PORTAL]["custom_state"]["obscript.animation_group"] in ("equip", "forward"),
                f"{path}: portal did not open")
    if entered:
        require(not refs[form(0x3C38D)]["enabled"] and state["player"]["cell"] != HALL
                and quest["journal"][-1]["stage"] == 20 and not refs[LIGHT]["enabled"],
                f"{path}: missing arrival or portal cleanup")
        require(refs[PORTAL]["custom_state"]["obscript.animation_group"] == "forward"
                and state["player"]["cell"] == form(0x2F26E), f"{path}: portal animation or arrival cell")


def check_ritual(log):
    verify_events(log, [f"Native AI package done: actor={MARTIN} package={form(0x872D6)}",
                        f"disable ref={WELKYND}", f"disable ref={SIGIL}", f"enable ref={LIGHT}",
                        f"setstage quest={PARADISE} stage=20"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "cast", "expired", "open", "arrived", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for key, path in vars(args).items():
        if key != "log":
            check_save(path, key)
    check_ritual(args.log)
    print("Verified the player statue, Martin's self-cast, the portal ritual and arrival in Paradise through reload.")
