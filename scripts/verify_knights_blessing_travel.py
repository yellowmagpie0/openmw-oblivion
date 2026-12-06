"""Check elapsed travel against earned pilgrimage saves."""
import argparse
import re
from pathlib import Path

from tes4_runtime_state import load_save

QUEST = "content:knights.esp:002d41"
AKATOSH = "content:oblivion.esm:177206"
DIBELLA = "content:oblivion.esm:177205"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def state(path):
    saved = load_save(path)
    player = saved["player"]
    actor = next(entry for entry in saved["native_actor_values"] if entry["actor"] == player["reference"])
    quest = next(entry for entry in saved["quests"] if entry["quest"] == QUEST)
    require(quest["stage"] == 13 and all(quest["completed_stages"].count(n) == 1 for n in (11, 12, 13)),
            f"{path}: travel altered pilgrimage credit")
    require(actor["reputation"]["infamy"] == 0, f"{path}: expected a clean pilgrim")
    effects = {(effect["spell"], effect["actor_value"]): effect["remaining"]
               for effect in actor.get("fortify_effects", ())}
    return effects, player["actor_values"]["magicka.current"]


def elapsed(log, destination):
    match = re.search(r"Fast travelled to " + re.escape(destination) + r" \(([0-9.]+) hours\)", log)
    require(match, f"No travel to {destination} was recorded")
    # The earned probe uses the original profile's default time scale of 30.
    return float(match.group(1)) * 120


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "baseline", "short", "long", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before, initial_magicka = state(args.before)
    baseline, baseline_magicka = state(args.baseline)
    short, short_magicka = state(args.short)
    long, long_magicka = state(args.long)
    log = args.log.read_text(errors="replace")
    short_seconds = elapsed(log, "Wildeye Stables")
    long_seconds = elapsed(log, "Bay Roan Stables")
    require(set(before) == {(AKATOSH, 4), (AKATOSH, 9), (DIBELLA, 6)} and initial_magicka == 90,
            "The initial save should own both shrine blessings")
    require(set(baseline) == set(before) and baseline_magicka == 90,
            "The baseline should keep both blessings across the long trip")
    require(short_seconds < min(before.values()) and set(short) == set(before) and short_magicka == 90,
            "The short trip should keep both blessings")
    for key, remaining in short.items():
        age = before[key] - remaining
        require(short_seconds - 1 <= age <= short_seconds + 45,
                f"{key}: {age:.1f}s elapsed for a {short_seconds:.1f}s trip")
    require(long_seconds > max(short.values()) and not long and long_magicka == 80,
            "The long trip should expire both blessings and restore base Magicka")
    print(f"Verified a short {short_seconds:.1f}s trip and a long {long_seconds:.1f}s trip.")


if __name__ == "__main__":
    main()
