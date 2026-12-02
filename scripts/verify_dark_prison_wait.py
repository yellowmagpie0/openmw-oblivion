"""Check a full-day wait after accepting Scheduled for Execution in one session."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


GUARD = form(0x950D1)
CONTRACT = form(0x239E1)


def inspect(path, accepted):
    state = load_save(path)
    reference = next((row for row in state["references"] if row["key"] == GUARD), None)
    values = next((row for row in state["native_actor_values"] if row["actor"] == GUARD), None)
    if not accepted:
        require(reference is None and values is None, f"Guard already present in {path.name}")
        return
    quest = next(row for row in state["quests"] if row["quest"] == CONTRACT)
    require(quest["running"] and quest["stage"] == 10, f"Wrong prison contract stage in {path.name}")
    require(reference and reference["base"] == form(0x45F7F) and reference["cell"] == form(0x2D93F)
            and not reference["enabled"] and not reference["deleted"] and values,
            f"Missing disabled Imperial Prison Guard in {path.name}")
    update = next((row["time"] for row in state["native_actor_update_times"] if row["actor"] == GUARD), None)
    hour = state["globals"][form(0x39)] * 24 + state["clock"]["hour"]
    return hour, values, update


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for label in ("before_contract", "before_wait", "after_wait"):
        parser.add_argument(label, type=Path)
    args = parser.parse_args()
    inspect(args.before_contract, False)
    start, guard, updated = inspect(args.before_wait, True)
    end, rested_guard, rested_update = inspect(args.after_wait, True)
    require(24 <= end - start < 24.5, f"Unexpected elapsed hours {end - start:.3f}")
    require((rested_guard, rested_update) == (guard, updated), "Rest processed the disabled guard")
    print(f"Verified {end - start:.3f} elapsed hours with the disabled prison guard retained and skipped.")
