"""Inspect the Fighters Guild enrollment and the A Rat Problem start saves."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def inspect(path, expected_stage, public, *, joined=True, cell=0x308CB):
    check_entry(load_save(path), expected_stage, public, joined=joined, cell=cell, label=path.name)


def check_entry(state, expected_stage, public, *, joined=True, cell=0x308CB, label="Anvil"):
    require(state["player"]["cell"] == form(cell), f"{label} player is in the wrong cell")
    actor = next((entry for entry in state["native_actor_bases"] if entry["base"] == form(7)), {})
    guild_rank = dict(actor.get("factions") or []).get(form(0x2228F), -1)
    require(guild_rank == (0 if joined else -1), f"{label} has the wrong Fighters Guild rank")
    quests = {entry["quest"]: entry for entry in state["quests"]}
    membership = quests[form(0x24298)]
    rats = quests[form(0x35713)]
    require(membership["stage"] == (100 if joined else 0), f"{label} missing membership journal")
    require(rats["stage"] == expected_stage
            and [entry["stage"] for entry in rats.get("journal", ())] == [stage for stage in (10, 20, 30, 40, 50, 55, 60, 65, 70, 80, 90, 100) if stage <= expected_stage],
            f"{label} has the wrong A Rat Problem history")
    flags = state.get("cell_public_flags", {})
    for key in (form(0x308C3), form(0x4CE5C)):
        require(flags.get(key) is public, f"{label} has the wrong public flag for {key}")
    print(label, "rank", guild_rank, "A Rat Problem stage", expected_stage, "public", public)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "associate", "fault", "fixed", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    args = parser.parse_args()
    inspect(args.before, 0, None, joined=False)
    inspect(args.associate, 0, None)
    inspect(args.fault, 10, None)
    inspect(args.fixed, 10, True)
    inspect(args.reloaded, 10, True)


if __name__ == "__main__":
    main()
