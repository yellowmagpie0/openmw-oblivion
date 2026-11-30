"""Verify the first Bruma gate spawns its Dremora and two creatures with the original templates."""

import argparse
from pathlib import Path

from verify_bruma_council import DEFENSE
from verify_noon_inscription import form, load_save, require


SPAWNS = {
    form(0x03ABA4): (form(0x05C00B), form(0x03ABB4), form(0x05C00E)),
    form(0x03ABA5): (form(0x03AB93), form(0x03AB89), form(0x005073)),
    form(0x03ABA6): (form(0x03AB93), form(0x03AB89), form(0x005073)),
}


def wave(state):
    result = {}
    for ref in state["references"]:
        cs = ref["custom_state"]
        marker = cs.get("native.spawn.source")
        if marker not in SPAWNS:
            continue
        require(marker not in result and ref["key"].startswith("dynamic:native-reference:"),
                "Duplicate first-wave spawn or missing dynamic reference identity")
        require(tuple(cs.get("native.spawn." + k) for k in ("requested_base", "template", "script")) == SPAWNS[marker],
                f"{marker}: wrong leveled list, template or quest script")
        result[marker] = (ref["key"], ref["base"])
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "spawned", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    require(not wave(load_save(args.before)), "Expected the gate before its first wave")
    fresh = None
    for path in (args.spawned, args.reloaded):
        state = load_save(path)
        quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
        require(45 in quest["completed_stages"], f"{path}: missing first-wave quest stage")
        refs = wave(state)
        require(refs.keys() == SPAWNS.keys(), f"{path}: missing first-wave actors")
        if fresh is not None:
            require(fresh == refs, f"{path}: changed first-wave identities or base actors after reload")
        fresh = refs
    print("Verified one Dremora and two creatures, their gate scripts and all three identities through reload.")
