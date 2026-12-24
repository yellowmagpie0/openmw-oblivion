"""Check Kastav's key transfer and passage through the Sancre Tor prison door."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require, verify_events


def check(path, *, looted, crossed):
    check_state(load_save(path), path, looted=looted, crossed=crossed)


def check_state(state, path, *, looted, crossed):
    player = state["player"]
    refs = {ref["key"]: ref for ref in state["references"]}
    warden = refs[form(0x035DE3)]
    door = refs[form(0x0B1301)]
    require(player["cell"] == form(0x035D91) and player["actor_values"]["health.current"] > 0,
            f"{path}: expected a living player in Sancre Tor Prison")
    require(count(player, 0x035DAB) == int(looted) and count(warden, 0x035DAB) == int(not looted),
            f"{path}: incorrect ownership of Kastav's key")
    require(door["lock_level"] == (-70 if crossed else 70)
            and door["custom_state"].get("locked") is (not crossed),
            f"{path}: incorrect prison door lock state")
    require((player["position"][1] > door["position"][1]) == crossed,
            f"{path}: player is on the wrong side of the prison door")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("defeated", "looted", "crossed", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check(args.defeated, looted=False, crossed=False)
    check(args.looted, looted=True, crossed=False)
    check(args.crossed, looted=True, crossed=True)
    verify_events(args.log, ["Bruma save requested KastavKeyTaken",
                             "door activation: result=animated ref=" + form(0x0B1301),
                             "Bruma save requested BeyondPrisonDoor"])
    print("Verified Kastav's key transfer, the unlocked prison door and passage through it.")
