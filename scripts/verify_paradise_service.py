"""Verify Kathutet's service bargain, Anaxes's release and the peaceful handover."""
import argparse
from pathlib import Path

from verify_paradise_bands import BANDS, KATHUTET, PARADISE, count, form, load_save, require, verify_events

ANAXES = form(0x4669E)


def verify_save(path, expected_stages, reward):
    state = load_save(path)
    quest = next(q for q in state["quests"] if q["quest"] == PARADISE)
    completed = set(quest["completed_stages"])
    require(set(expected_stages) <= completed and not completed.intersection((32, 36, 42)),
            f"{path}: expected the service branch with Anaxes alive")
    life = {a["actor"]: a for a in state["native_actor_life"]}
    require(all(life[a]["phase"] == 0 for a in (ANAXES, KATHUTET)), f"{path}: missing a surviving participant")
    require(count(state["player"], BANDS) == int(reward), f"{path}: unexpected number of bands")
    if 35 in expected_stages:
        rock = next(i for i in state["script_instances"] if i["context"] == form(0x5E14A)
                    and i["unit"].startswith(form(0x897B9) + "@"))
        require(rock["locals"][0]["value"] == 4, f"{path}: boulder did not finish rolling")
    if reward:
        require(form(0x3E8FB) in state["spoken_dialogue_infos"], f"{path}: missing Kathutet's handover")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("bargain", "freed", "reward", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify_save(args.bargain, (30,), False)
    verify_save(args.freed, (30, 35), False)
    for path in (args.reward, args.reloaded):
        verify_save(path, (30, 35, 40), True)
    verify_events(args.log, [f"setstage quest={PARADISE} stage=30", f"result=teleport ref={form(0x3EB13)}",
                             *(f"playgroup ref={form(ref)} group=unequip played=true"
                               for ref in (0x897B6, 0x897B7, 0x5E14A)), f"setstage quest={PARADISE} stage=35",
                             f"setstage quest={PARADISE} stage=40"])
    print("Verified Kathutet's peaceful bargain and the release of Anaxes across a cold restart.")
