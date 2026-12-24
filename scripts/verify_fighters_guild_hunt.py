"""Check Pinarus's escort completion and the start of the hunt across a restart."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def inspect(path, package, package_variable, *, completed=None):
    check_hunt(load_save(path), package, package_variable, completed=completed, label=path.name)


def check_hunt(state, package, package_variable, *, completed=None, label="Hunt"):
    quest = next(record for record in state["quests"] if record["quest"] == form(0x35713))
    require(quest["running"] and quest["stage"] == 50
            and [entry["stage"] for entry in quest["journal"]] == [10, 20, 30, 40, 50],
            f"{label} does not contain the accepted hunt")
    pinarus = form(0xBC72)
    script = next(record for record in state["script_instances"]
                  if record["context"] == pinarus and record["unit"].startswith(form(0x36634) + "@"))
    require(script["locals"][0]["value"] == package_variable,
            f"{label} contains the wrong Pinarus package variable")
    actor = next(record for record in state["actor_ai"] if record["actor"] == pinarus)
    require(actor["package"] == form(package)
            and (completed is None or (actor["phase"] == 7) == completed),
            f"{label} contains the wrong Pinarus package or phase")
    print(label, "package", actor["package"], "phase", actor["phase"], "script variable", package_variable)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("stalled", "before_arrival", "hunt", "reloaded"):
        parser.add_argument(checkpoint, type=Path)
    args = parser.parse_args()
    inspect(args.stalled, 0x36632, 1, completed=True)
    inspect(args.before_arrival, 0x36632, 1, completed=False)
    inspect(args.hunt, 0x36633, 3)
    inspect(args.reloaded, 0x36633, 3)


if __name__ == "__main__":
    main()
