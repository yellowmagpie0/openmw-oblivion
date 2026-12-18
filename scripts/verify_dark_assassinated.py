"""Verify Motierre's staged death, antidote, escort, reward and next contract in campaign saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def verify(path, stage, next_contract=False):
    return verify_state(load_save(path), stage, next_contract)


def verify_state(state, stage, next_contract=False, *, declined=False):
    player = state["player"]
    quests = {row["quest"]: row for row in state["quests"]}
    quest = quests[form(0x253B9)]
    stages = [s for s in (10, 20, 30, 40, 45, 50, 60, 100) if s <= stage]
    require(quest["completed_stages"] == stages and [j["stage"] for j in quest["journal"]] == stages
            and quest["running"] == (stage < 100), f"Incorrect Motierre journal at stage {stage}")
    life = {row["actor"]: row for row in state["native_actor_life"]}
    require(life[form(0x2F255)]["phase"] == 0, "Hides-His-Heart died")
    original = life[form(0x234D6)]
    require((original["phase"] != 0) == (stage >= 30) and original["killer"] == "null",
            "Motierre's staged death or its attribution changed")
    require(count(player, 0x28277) == 1 and count(player, 0x28276) == int(stage < 45),
            "Incorrect Languorwine Blade or Antidote count")
    if stage >= 50:
        require(life[form(0x2C0C7)]["phase"] == 0, "The revived Motierre died")
    if stage == 50:
        member = next(row for row in state["actor_ai"] if row["actor"] == form(0x2C0C7))
        require(member["package"] == form(0x2EE1E) and member["target"] == player["reference"]
                and member["companion_group"] == player["reference"], "Motierre lost his follower target")
    if stage == 60:
        actor = next(row for row in state["actor_ai"] if row["actor"] == form(0x2C0C7))
        require(actor["cell"] == form(0x804), "Motierre did not reach the Gray Mare")
    rewarded = stage == 100
    for item in (0x347DD, 0xB258):
        require(count(player, item) == int(rewarded), "Incorrect Cruelty's Heart or Sanctuary Well Key count")
    if rewarded:
        flags = state["quest_book_flags"]
        require(all(flags.get(form(item)) is False for item in (0x28277, 0x28276)),
                "The blade or antidote is still a quest object")
        base = next(row for row in state["native_actor_bases"] if row["base"] == form(7))
        require(dict(base["factions"]).get(form(0x2F872)) == 2, "Missing Eliminator promotion")
        require(quests[form(0x253BA)]["stage"] == (100 if next_contract else 20 if declined else 10),
                "Incorrect My Brother's Keeper handoff")
    if declined:
        require(quests[form(0x4CE4C)]["stage"] == 10 and form(0x8F0) in state["spoken_dialogue_infos"],
                "Missing response to Vicente and Darkness Eternal")
    if next_contract:
        require(quests[form(0x253BB)]["stage"] == 10, "Missing Ocheeva's Lonely Wanderer contract")
    stats = next(row for row in state["native_actor_values"] if row["actor"] == player["reference"])
    return stats["reputation"]["infamy"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("briefing", "before_antidote", "following", "safe", "rewarded", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, stage in ((args.briefing, 20), (args.before_antidote, 40), (args.following, 50)):
        verify(path, stage)
    infamy = verify(args.safe, 60)
    require(verify(args.rewarded, 100) == infamy + 1, "Incorrect infamy award")
    require(verify(args.reloaded, 100, True) == infamy + 1, "Infamy changed across handoff")
    print("Verified the staged death, antidote, escort to the Gray Mare, Vicente's reward and Ocheeva's contract.")
