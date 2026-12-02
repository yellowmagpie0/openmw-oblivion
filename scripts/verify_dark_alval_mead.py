"""Check Alval's Sunday meal, the saved allergy and the resulting contract kill."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


ALVAL, HOUSE, INN, CUPBOARD, HONOR = map(form, (0x359C4, 0x30058, 0x302F4, 0x8325E, 0x2FF22))
MEAD = 0xB1201


def check(path, checkpoint):
    state = load_save(path)
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    honor = next(q for q in state["quests"] if q["quest"] == HONOR)
    ai = next(a for a in state["actor_ai"] if a["actor"] == ALVAL)
    life = next(a for a in state["native_actor_life"] if a["actor"] == ALVAL)
    dead = checkpoint == "defeat"
    reacted = checkpoint in ("reaction", "reloaded", "defeat")
    at_inn = checkpoint in ("before_purchase", "purchase")
    require(player["cell"] == (INN if at_inn else HOUSE), f"Wrong player location in {path.name}")
    require(honor["running"] and honor["stage"] == (20 if dead else 10)
            and honor["completed_stages"] == ([10, 20] if dead else [10]), f"Wrong contract in {path.name}")
    require(count(player, MEAD) == int(checkpoint == "purchase")
            and count(refs[CUPBOARD], MEAD) == int(checkpoint in ("stocked", "failed", "approach"))
            and count(refs[ALVAL], MEAD) == 0, f"Wrong bottle ownership in {path.name}")
    if checkpoint == "failed":
        require(ai["cell"] == INN and ai["phase"] == 8, "Expected the interrupted dinner back in Bruma")
    if checkpoint == "approach" or reacted:
        require(ai["cell"] == HOUSE, f"Alval failed to reach his dining room in {path.name}")
    require(ai["restrained"] == reacted, f"Unexpected restraint in {path.name}")
    if reacted:
        def locals_for(script, context):
            instance = next(s for s in state["script_instances"]
                            if s["context"] == context and s["unit"].startswith(form(script) + "@"))
            return [v["value"] for v in instance["locals"]]

        require(locals_for(0x3019A, ALVAL) == [int(dead), 3, 0, 0], f"Wrong allergy state in {path.name}")
        quest_vars = locals_for(0x661DA, HONOR)
        require(quest_vars[0] == 1 and quest_vars[5] == (2 if dead else 0),
                f"Wrong allergy or death acknowledgement in {path.name}")
    require(life["phase"] == int(dead) and (not dead or life["killer"] == player["reference"]),
            f"Unexpected life state or killer in {path.name}")
    print(f"Verified {path.name}", flush=True)
    return count(player, 15)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    checkpoints = ("before_purchase", "purchase", "stocked", "failed", "approach", "reaction", "reloaded", "defeat")
    for checkpoint in checkpoints:
        parser.add_argument(checkpoint, type=Path)
    args = parser.parse_args()
    gold = [check(getattr(args, name), name) for name in checkpoints]
    require(gold[0] - gold[1] == 3 and len(set(gold[1:])) == 1, "Expected one three-gold purchase")
