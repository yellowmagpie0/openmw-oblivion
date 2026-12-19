"""Check Arquen's prayer, the opening of the crypt and the party's arrival."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


MOTHER, PLAZA, CRYPT = map(form, (0x30062, 0x661C, 0x2FF44))
STATUE, PEDESTAL, DOOR = map(form, (0x148EB, 0x148EC, 0x148EA))
BLACK_HAND = tuple(map(form, (0x3987, 0x3988, 0x3989, 0x398B)))


def inspect(path, stage, *, party_inside=False, player_inside=False, failed=False, recovered=False, moving=False):
    inspect_state(load_save(path), stage, party_inside=party_inside, player_inside=player_inside,
                  failed=failed, recovered=recovered, moving=moving, label=path.name)


def inspect_state(state, stage, *, party_inside=False, player_inside=False, failed=False, recovered=False,
                  moving=False, label="campaign"):
    refs = {r["key"]: r for r in state["references"]}
    quest = next(q for q in state["quests"] if q["quest"] == MOTHER)
    require(quest["running"] and quest["stage"] == stage
            and quest["completed_stages"] == list(range(10, stage + 1, 10)), f"Wrong ritual stage in {label}")
    require(state["player"]["cell"] == (CRYPT if player_inside else PLAZA) and refs[DOOR]["enabled"],
            f"Wrong location or hidden crypt entrance in {label}")
    require(all(refs[key]["enabled"] and refs[key]["cell"] == (CRYPT if party_inside else PLAZA) for key in BLACK_HAND),
            f"Wrong Black Hand party in {label}")
    require(form(0x566E) in state["spoken_dialogue_infos"], f"Missing Arquen's greeting in {label}")
    ritual = next(s["locals"] for s in state["script_instances"] if s["context"] == MOTHER)
    require(ritual[11]["value"] == 2 and ritual[24]["value"] == 1, f"Missing completed prayer in {label}")
    for key in (STATUE, PEDESTAL):
        ref = refs[key]["custom_state"]
        if stage == 20 and not moving:
            require("obscript.animation_group" not in ref, f"Premature statue motion in {label}")
            continue
        require(ref.get("obscript.animation_group") == "equip" and ref.get("obscript.animation_scripted"),
                f"Missing scripted opening of {key} in {label}")
        if failed and key == PEDESTAL:
            require(ref.get("obscript.animation_playing") is False and "obscript.animation_progress" not in ref,
                    f"Missing original pedestal failure in {label}")
        elif moving:
            require(ref.get("obscript.animation_playing") and 0 < ref["obscript.animation_progress"] < 1,
                    f"Missing partial opening of {key} in {label}")
        else:
            require(ref.get("obscript.animation_progress") == 1
                    and (ref.get("obscript.animation_playing") or (recovered and key == PEDESTAL)),
                    f"Opening of {key} did not finish in {label}")
    if party_inside:
        require(ritual[6]["value"] == 1 and ritual[18]["value"] == 3, f"Missing crypt ritual placement in {label}")
    print(f"Verified {label}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prayer", "failure", "recovered", "moving", "opened", "inside"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    inspect(args.prayer, 20)
    inspect(args.failure, 30, party_inside=True, failed=True)
    inspect(args.recovered, 30, party_inside=True, recovered=True)
    inspect(args.moving, 20, moving=True)
    inspect(args.opened, 30, party_inside=True)
    inspect(args.inside, 30, party_inside=True, player_inside=True)
