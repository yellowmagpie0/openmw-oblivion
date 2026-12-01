"""Check the caught and successful pickpocket branches in Lucien's chamber."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, taken):
    state = load_save(path)
    player = state["player"]
    target = next(ref for ref in state["references"] if ref["key"] == form(0x2FD77))
    require(player["cell"] == form(0x2FB2C), "Expected Bendu inside Fort Farragut")
    require(count(player, 15) == (669 if taken else 666), "Incorrect player purse")
    require(count(target, 15) == (0 if taken else 3), "Incorrect gold in Lucien's pockets")
    require(count(target, 10) == 1 and count(player, 10) == 7, "Lockpick transferred unexpectedly")
    return sorted((item["base"], item["count"], item["equipped_slots"])
                  for item in target["inventory"] if item["base"] != form(15))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "caught", "taken", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    inventory = inspect(args.before, False)
    for path, taken in ((args.caught, False), (args.taken, True), (args.reloaded, True)):
        require(inspect(path, taken) == inventory, f"Lucien's other belongings changed in {path.name}")
        print(f"Verified {path.name}", flush=True)
