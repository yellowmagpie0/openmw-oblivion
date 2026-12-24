"""Verify the playable Temple of the One finale and Ocato's armor commission."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


def verify(save, log):
    check_ending(load_save(save))
    check_battle(log)
    print("Verified the temple animations, ending journal, surviving avatar and Ocato's armor commission.")


def check_ending(state):
    quests = {q["quest"]: q for q in state["quests"]}
    refs = {r["key"]: r for r in state["references"]}
    main = quests[form(0x2A38F)]
    stages = [40, 45, 46, 50, 54, 58, 60, 65, 80, 100]
    require(main["stage"] == 100 and not main["running"] and main["completed_stages"][-10:] == stages,
            "Light the Dragonfires did not finish the temple sequence")
    require(main["journal"][-2:] == [{"stage": 80, "entries": [0], "unresolved": False},
                                     {"stage": 100, "entries": [1], "unresolved": False}], "Missing ending journal")
    armor = quests[form(0xADE3F)]
    require(quests[form(0x2A69D)]["running"] and armor["running"] and armor["stage"] == 10,
            "Missing endgame or armor commission")
    require(refs[form(0x62C7D)]["enabled"] and
            all(not refs[form(i)]["enabled"] for i in (0x1E745, 0x62C7C, 0x62C7E)), "Incorrect surviving actors")


def check_battle(log):
    def group(ref, name):
        return f"playgroup ref={form(ref)} group={name} played=true"

    def stage(index):
        return f"setstage quest={form(0x2A38F)} stage={index}"

    verify_events(log, [stage(46), stage(50), group(0x62C7E, "equip"), group(0x62C7E, "unequip"), stage(54),
                        group(0x62C7C, "equip"), stage(58), group(0x62C7D, "equip"), stage(60), stage(65),
                        "playbink video=OblivionOutro.bik", stage(80), stage(100),
                        f"setstage quest={form(0xADE3F)} stage=10"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    verify(args.save, args.log)
