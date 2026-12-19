"""Check the Listener promotion, Blade of Woe, and first weekly payment."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


MOTHER, WHISPERS, BROTHERHOOD = map(form, (0x30062, 0x30064, 0x2F872))
CRYPT, SANCTUARY, PLAZA = map(form, (0x2FF44, 0x25031, 0x661C))
ARQUEN, TORCH = map(form, (0x3987, 0x2CF9F))


def inspect(path, stage, cell, *, speak=0, sanctuary_clean=False, already_paid=False, days_since_payment=0):
    inspect_state(load_save(path), stage, cell, speak=speak, sanctuary_clean=sanctuary_clean,
                  already_paid=already_paid, days_since_payment=days_since_payment, label=path.name)


def inspect_state(state, stage, cell, *, speak=0, sanctuary_clean=False, already_paid=False, days_since_payment=0,
                  label="campaign", starting_gold=3766, reply=0x90795, require_unequipped=True,
                  assignment=(0x86721, 0x86725)):
    player = state["player"]
    quests = {q["quest"]: q for q in state["quests"]}
    refs = {r["key"]: r for r in state["references"]}
    infos = state["spoken_dialogue_infos"]
    stages = [s for s in (10, 20, 30, 40, 50, 60, 100) if s <= stage]
    require(player["cell"] == cell and quests[MOTHER]["stage"] == stage
            and quests[MOTHER]["running"] == (stage < 100)
            and [j["stage"] for j in quests[MOTHER]["journal"]] == stages, f"Wrong Honor journal or cell in {label}")
    require(quests[WHISPERS]["running"] == (stage == 100)
            and quests[WHISPERS]["stage"] == (10 if stage == 100 else 0), f"Wrong Whispers journal in {label}")
    factions = dict(next(b for b in state["native_actor_bases"] if b["base"] == form(7))["factions"])
    values = next(a for a in state["native_actor_values"] if a["actor"] == player["reference"])
    require(values["reputation"]["infamy"] == 27 and factions[BROTHERHOOD] == (7 if stage >= 60 else 6),
            f"Wrong Infamy or Brotherhood rank in {label}")
    require(count(player, 0x22BA8) == int(stage < 60) and count(player, 0x918FF) == int(stage >= 60),
            f"Wrong Blade of Woe in {label}")
    require(all(form(i) in infos for i in (0x9C7B, 0x9078F, 0x90792, reply)),
            f"Missing Listener conversation in {label}")
    if stage >= 60:
        require(form(0x9079B) in infos and refs[ARQUEN]["cell"] == SANCTUARY and not refs[form(0x148EA)]["enabled"]
                and dict(next(b for b in state["native_actor_bases"] if b["base"] == refs[ARQUEN]["base"])["factions"])[BROTHERHOOD] == 6,
                f"Wrong return to the Sanctuary in {label}")
    if stage == 60:
        torch = next(s for s in refs[ARQUEN]["inventory"] if s["base"] == TORCH)
        if not require_unequipped and torch["equipped_slots"]:
            print(f"Known discrepancy in {label}: Arquen still has her torch equipped", flush=True)
        require(torch["count"] == 1 and (not require_unequipped or torch["equipped_slots"] == 0), f"Arquen kept her torch equipped in {label}")
    require(count(player, 15) == starting_gold + (200 if speak == 5 or already_paid else 0), f"Wrong gold in {label}")
    if stage == 100:
        flags = next(s["locals"] for s in state["script_instances"] if s["context"] == WHISPERS)
        require(form(0x9C7C) in infos and flags[2]["value"] == speak
                and flags[6]["value"] == int(sanctuary_clean) and flags[17]["value"] == int(speak == 0), f"Wrong orders or Sanctuary state in {label}")
        if sanctuary_clean:
            require(all(refs[form(i)]["enabled"] for i in (0x86757, 0x86758, 0x86759)),
                    f"Missing Sanctuary recruits in {label}")
        if speak >= 4 or already_paid:
            if assignment is None:
                # A first visit must yield exactly one city and one petitioner.
                pair = []
                for choices in (range(0x86711, 0x86724), range(0x86724, 0x86733)):
                    selected = [i for i in choices if form(i) in infos]
                    require(len(selected) == 1, f"Missing or ambiguous assignment in {label}")
                    pair.append(selected[0])
                assignment = tuple(pair)
            require(all(form(i) in infos for i in (0x86710, *assignment, 0x86733)),
                    f"Missing statue assignment in {label}")
        if speak == 5 or already_paid:
            require(form(0xA09F) in infos and flags[0]["value"] == int(state["globals"][form(0x39)]) + 7 - days_since_payment,
                    f"Missing payment or weekly deadline in {label}")
        if already_paid:
            require(form(0xA0A0) in infos, f"Missing repeat-payment refusal in {label}")
    print(f"Verified {label}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("named", "teleported", "accepted", "names", "delivered", "paid", "repeat", "reloaded", "before_week", "next_week"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    inspect(args.named, 50, CRYPT)
    inspect(args.teleported, 60, SANCTUARY)
    inspect(args.accepted, 100, SANCTUARY)
    inspect(args.names, 100, PLAZA, speak=4, sanctuary_clean=True)
    inspect(args.delivered, 100, SANCTUARY, speak=4, sanctuary_clean=True)
    inspect(args.paid, 100, SANCTUARY, speak=5, sanctuary_clean=True)
    for path in (args.repeat, args.reloaded):
        inspect(path, 100, SANCTUARY, speak=5, sanctuary_clean=True, already_paid=True)
    inspect(args.before_week, 100, SANCTUARY, speak=5, sanctuary_clean=True, already_paid=True, days_since_payment=6)
    inspect(args.next_week, 100, SANCTUARY, speak=0, sanctuary_clean=True, already_paid=True, days_since_payment=7)
