"""Verify Arkay's blessing, its reload and expiry, and the penitent prayer."""
import argparse
from pathlib import Path

from tes4_runtime_state import load_save


PILGRIMAGE = "content:knights.esp:002d41"
BLESSING = "content:oblivion.esm:177204"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(path, stage, base, bonus, infamy):
    save = load_save(path)
    player = save["player"]
    actor = next(entry for entry in save["native_actor_values"] if entry["actor"] == player["reference"])
    quest = next(entry for entry in save["quests"] if entry["quest"] == PILGRIMAGE)
    require(quest["running"] and quest["stage"] == stage
            and quest["completed_stages"].count(12) == (stage == 12),
            f"{path}: unexpected prayer state")
    require(actor["reputation"]["infamy"] == infamy, f"{path}: unexpected Infamy")
    require(actor["values"][8][0] == base and player["actor_values"]["health.current"] == base + bonus,
            f"{path}: unexpected base or current Health")
    effects = [effect for effect in actor.get("fortify_effects", ()) if effect["spell"] == BLESSING]
    if bonus:
        require(len(effects) == 1 and effects[0]["actor_value"] == 8 and effects[0]["magnitude"] == bonus
                and 0 < effects[0]["remaining"] <= 600, f"{path}: missing or duplicated Breath of Arkay")
    else:
        require(not effects, f"{path}: unexpected Breath of Arkay")
    return effects[0]["remaining"] if effects else 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "baseline", "first", "repeated", "cold", "expired", "penitent"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.before, 10, 80, 0, 0)
    verify(args.baseline, 12, 80, 0, 0)
    verify(args.first, 12, 80, 10, 0)
    repeated = verify(args.repeated, 12, 80, 10, 0)
    require(repeated >= 575, "Repeated prayer did not refresh the ten-minute blessing")
    cold = verify(args.cold, 12, 80, 10, 0)
    require(cold <= repeated and cold >= repeated - 15, "Cold load changed the remaining blessing duration")
    verify(args.expired, 12, 80, 0, 0)
    verify(args.penitent, 12, 100, 0, 11)
    print("Verified Arkay's prayer, blessing refresh, cold reload, expiry, and penitent branch.")
