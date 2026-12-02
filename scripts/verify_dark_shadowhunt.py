"""Check the earned Shadowhunt and the Rose of Sithis in Permanent Retirement saves."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, checkpoint):
    state = load_save(path)
    player = state["player"]
    released = checkpoint != "ready"
    hit = checkpoint in ("hit", "reloaded")
    bow = next(item for item in player["inventory"] if item["base"] == form(0x34897))
    require(bow["count"] == 1 and bow["equipped_slots"] != 0 and bow["charge"] == (88 if released else 100),
            f"Wrong Shadowhunt equipment or charge in {path.name}")
    require(count(player, 0x3266D) == int(not released), f"Wrong Rose count in {path.name}")
    contract = next(q for q in state["quests"] if q["quest"] == form(0x253C1))
    require(contract["running"] and contract["completed_stages"] == ([10, 20] if hit else [10]),
            f"Unexpected Permanent Retirement progress in {path.name}")
    life = next(row for row in state["native_actor_life"] if row["actor"] == form(0x15EB0))
    require(life["phase"] == int(hit), f"Unexpected Phillida life state in {path.name}")
    values = next(row["values"] for row in state["native_actor_values"] if row["actor"] == form(0x15EB0))
    if hit:
        script = next(s for s in state["script_instances"] if s["context"] == form(0x15EB0)
                      and s["unit"].startswith(form(0x35E0A) + "@"))
        require(script["locals"][1]["value"] == 1, f"Missing Rose hit event in {path.name}")
    return state["next_arrow_projectile"], sum(x for x in values[9] if x is not None)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ready", "miss", "hit", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    serial, magicka = inspect(args.ready, "ready")
    require(inspect(args.miss, "miss") == (serial + 1, magicka), "A missed arrow altered Phillida")
    for path, checkpoint in ((args.hit, "hit"), (args.reloaded, "reloaded")):
        require(inspect(path, checkpoint) == (serial + 1, magicka - 5),
                f"Unexpected projectile count or target magicka in {path.name}")
    print("Verified Shadowhunt charge on a miss and a hit, the Rose kill, and the cold resave.")
