"""Verify Mathieu's attack, his victims, and the journal after his defeat."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


MOTHER, CRYPT, ARQUEN, MATHIEU, NIGHT_MOTHER = map(form, (0x30062, 0x2FF44, 0x3987, 0x398B, 0x922D))
VICTIMS = tuple(map(form, (0x3988, 0x3989)))
DAGGER, TORCH = map(form, (0x3DB7D, 0x2CF9F))


def inspect(path, *, traitor, attacked=False, defeated=False, named=False, protected=False):
    inspect_state(load_save(path), traitor=traitor, attacked=attacked, defeated=defeated, named=named,
                  protected=protected, label=path.name)


def inspect_state(state, *, traitor, attacked=False, defeated=False, named=False, protected=False, label="campaign"):
    actors = {a["actor"]: a for a in state["native_actor_life"]}
    refs = {r["key"]: r for r in state["references"]}
    mother = next(q for q in state["quests"] if q["quest"] == MOTHER)
    stage = 50 if named else 40 if defeated else 30
    require(mother["running"] and mother["stage"] == stage
            and mother["completed_stages"] == list(range(10, stage + 1, 10)), f"Wrong journal in {label}")
    require(state["player"]["cell"] == CRYPT and all(refs[a]["cell"] == CRYPT
            for a in (ARQUEN, MATHIEU, NIGHT_MOTHER, *VICTIMS)), f"Missing crypt participants in {label}")
    flags = next(s["locals"] for s in state["script_instances"] if s["context"] == MOTHER)
    require(flags[2]["value"] == 5 and flags[3]["value"] == traitor
            and flags[4]["value"] == (3 if defeated else 2 if attacked else 0), f"Wrong scene state in {label}")
    require(all(form(i) in state["spoken_dialogue_infos"] for i in range(0x96DE, 0x96E4)),
            f"Missing accusation or confession in {label}")
    if named:
        require(form(0x9C7B) in state["spoken_dialogue_infos"], f"Missing Night Mother greeting in {label}")
    for victim in VICTIMS:
        require(actors[victim]["phase"] == int(attacked)
                and actors[victim]["killer"] == (MATHIEU if attacked else "null"),
                f"Wrong victim or killer in {label}")
    require(actors[ARQUEN]["phase"] == actors[NIGHT_MOTHER]["phase"] == 0
            and actors[MATHIEU]["phase"] == int(defeated), f"Wrong survivor in {label}")
    require(actors[MATHIEU]["killer"] == (state["player"]["reference"] if defeated else "null"),
            f"Wrong credit for Mathieu in {label}")
    require(any(s["base"] == TORCH and s["count"] == 1 and s["equipped_slots"] == 1 << 18
                for s in refs[ARQUEN]["inventory"]), f"Arquen's torch missing in {label}")
    dagger = next(s for s in refs[MATHIEU]["inventory"] if s["base"] == DAGGER)
    require(0 <= dagger["charge"] < 300 if attacked else dagger["charge"] == 300,
            f"Unexpected Dagger of Numbing charge in {label}")
    if protected:
        values = next(a["values"] for a in state["native_actor_values"] if a["actor"] == NIGHT_MOTHER)
        require(refs[NIGHT_MOTHER]["custom_state"].get("obscript.ghost") is True
                and values[8] == [345, None, None, None], f"Protected Night Mother lost health in {label}")
    print(f"Verified {label}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("script_failure", "frost_failure", "attack", "defeat", "reloaded"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--protected", action="store_true", help="Also check the Night Mother’s ghost protection")
    args = parser.parse_args()
    inspect(args.script_failure, traitor=3)
    inspect(args.frost_failure, traitor=4, protected=args.protected)
    inspect(args.attack, traitor=4, attacked=True, protected=args.protected)
    inspect(args.defeat, traitor=4, attacked=True, defeated=True, protected=args.protected)
    inspect(args.reloaded, traitor=4, attacked=True, defeated=True, named=True, protected=args.protected)
