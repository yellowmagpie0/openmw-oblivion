"""Verify the earned Pilgrim's Grace cast, reload, expiry, and daily reset."""
import argparse
from pathlib import Path

from tes4_runtime_state import load_save

GRACE = "content:oblivion.esm:014d23"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def player_state(path):
    saved = load_save(path)
    player = saved["player"]
    actor = next(entry for entry in saved["native_actor_values"] if entry["actor"] == player["reference"])
    effects = {effect["actor_value"]: effect for effect in actor.get("fortify_effects", []) if effect["spell"] == GRACE}
    uses = [use["used_at"] for use in actor.get("used_powers", []) if use["spell"] == GRACE]
    require(saved["player_spell_overrides"].get(GRACE), f"{path}: lost the earned power")
    attributes = [row.copy() for row in actor["values"][:8]]
    # Other timed shrine effects can expire independently during the course.
    for effect in actor.get("fortify_effects", []):
        av = effect["actor_value"]
        if effect["spell"] != GRACE and av < len(attributes):
            attributes[av][1] = (attributes[av][1] or 0) - effect["magnitude"]
    return player["actor_values"], attributes, effects, uses


def verify_active(path, before):
    metrics, values, effects, uses = player_state(path)
    require(set(effects) == set(range(8)), f"{path}: missing Fortify attributes")
    for av, effect in effects.items():
        require(effect["magnitude"] == 10 and 0 < effect["remaining"] <= 300,
                f"{path}: invalid Fortify magnitude or duration for attribute {av}")
        require(values[av][0] == before[1][av][0]
                and (values[av][1] or 0) == (before[1][av][1] or 0) + 10,
                f"{path}: changed base attribute {av} or applied the modifier more than once")
    require(len(uses) == 1, f"{path}: expected one daily-use owner")
    require(metrics["magicka.current"] == 100, f"{path}: expected 100 Magicka")
    return min(effect["remaining"] for effect in effects.values()), uses[0]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "first", "cold", "expired", "next_day"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = player_state(args.before)
    require(not before[2] and not before[3] and before[0]["magicka.current"] == 80,
            "Expected the earned, unused power at 80 Magicka")
    first_remaining, first_use = verify_active(args.first, before)
    cold_remaining, cold_use = verify_active(args.cold, before)
    require(first_remaining - 45 <= cold_remaining <= first_remaining and cold_use == first_use,
            "Fresh load changed the daily use or unexpectedly aged the active effects")
    expired = player_state(args.expired)
    require(not expired[2] and expired[3] == [first_use] and expired[0]["magicka.current"] == 80,
            "Expiry did not restore Magicka and retain the daily cooldown")
    require(expired[1][:8] == before[1][:8], "Expiry did not restore the eight original attribute values")
    _, reset_use = verify_active(args.next_day, before)
    require(reset_use - first_use >= 24, "The power reset before 24 game hours elapsed")
    print("Verified all eight Fortify attributes, cold load, expiry, and 24-hour reuse.")
