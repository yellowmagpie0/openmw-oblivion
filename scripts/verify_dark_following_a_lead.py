"""Verify the lighthouse investigation, the Applewatch promotion and the Bravil ritual handoff."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


FOLLOWING, MOTHER, BROTHERHOOD = map(form, (0x30060, 0x30062, 0x2F872))
KEY, DIARY, HOOD, ROBE = 0x54031, 0x3968, 0x651D3, 0x651D2
BLACK_HAND = tuple(map(form, (0x3987, 0x3988, 0x3989, 0x398B)))
APPLEWATCH, BRAVIL = map(form, (0x30FDD, 0x661C))


def inspect(path, stage, *, stalled=False):
    return inspect_state(load_save(path), stage, stalled=stalled, label=path.name)


def inspect_state(state, stage, *, stalled=False, label="campaign"):
    player = state["player"]
    refs = {r["key"]: r for r in state["references"]}
    quests = {q["quest"]: q for q in state["quests"]}
    following, mother = quests[FOLLOWING], quests[MOTHER]
    stages = [s for s in (10, 20, 25, 26, 30, 40, 100) if s <= stage]
    require(following["stage"] == stage and following["running"] == (stage < 100)
            and following["completed_stages"] == stages
            and [j["stage"] for j in following["journal"]] == stages, f"Unexpected investigation journal in {label}")
    require(mother["stage"] == (10 if stage == 100 else 0) and mother["running"] == (stage == 100),
            f"Unexpected Honor Thy Mother handoff in {label}")
    require(count(player, KEY) == int(stage >= 25) and count(player, DIARY) == int(stage >= 30),
            f"Unexpected key or diary in {label}")
    if stage >= 25:
        require(count(refs[form(0xBC82)], KEY) == 0 and
                any(form(i) in state["spoken_dialogue_infos"] for i in (0x54033, 0x54036, 0x54037)),
                f"Missing the keeper's key handover in {label}")
    if stage == 26:
        require(player["cell"] == form(0x308BE) and refs[form(0x3969)]["enabled"]
                and not refs[form(0x3969)]["deleted"] and refs[form(0x53F1F)]["custom_state"]["locked"] is False,
                f"Missing cellar entry and placed diary in {label}")
    if stage >= 30:
        require(refs[form(0x83913)]["custom_state"].get("unlocked_with_lockpick")
                and refs[form(0x3969)]["custom_state"].get("read") and refs[form(0x3969)]["deleted"],
                f"Missing the unlocked inner door or recovered diary in {label}")
        require(all(refs[key]["enabled"] for key in BLACK_HAND) and refs[form(0x5D2D4)]["enabled"]
                and not refs[form(0x34B0)]["enabled"], f"Wrong Applewatch cast in {label}")
    base = next(s for s in state["native_actor_bases"] if s["base"] == form(7))
    if stage >= 40:
        require(dict(base["factions"])[BROTHERHOOD] == 6 and count(player, HOOD) == 1 and count(player, ROBE) == 1
                and form(0x566F) in state["spoken_dialogue_infos"], f"Missing Speaker promotion in {label}")
    if stage == 100:
        general = next(s for s in state["script_instances"] if s["context"] == form(0x23DD9))
        ritual, timer = (general["locals"][i]["value"] for i in (15, 17))
        party_cell = APPLEWATCH if stalled else BRAVIL
        require(player["cell"] == BRAVIL and all(refs[key]["cell"] == party_cell for key in BLACK_HAND),
                f"Wrong ritual participants in {label}")
        require((ritual == 2 and timer == 0) if stalled else (ritual == 3 and timer > 2),
                f"Wrong ritual position or teleport timer in {label}")
        require(form(0x567C) in state["spoken_dialogue_infos"] and refs[form(0x148EA)]["enabled"],
                f"Missing agreement to the ritual in {label}")
    stats = next(s for s in state["native_actor_values"] if s["actor"] == player["reference"])
    return count(player, 15), stats["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("lead", "key", "cellar", "diary", "speaker", "stalled", "ritual", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    gold, infamy = inspect(args.lead, 20)
    print(f"Verified {args.lead.name}", flush=True)
    for path, stage in ((args.key, 25), (args.cellar, 26), (args.diary, 30), (args.speaker, 40),
                        (args.stalled, 100), (args.ritual, 100), (args.reloaded, 100)):
        reward = inspect(path, stage, stalled=path == args.stalled)
        require(reward == (gold, infamy + int(stage == 100)), f"Unexpected reward in {path.name}")
        print(f"Verified {path.name}", flush=True)
