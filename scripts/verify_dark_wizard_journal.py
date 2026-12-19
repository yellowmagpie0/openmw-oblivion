"""Verify the discovery of Celedaen's journal before entering Leafrot Hollow."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def inspect(path, read):
    return inspect_state(load_save(path), read)


def inspect_state(state, read):
    player = state["player"]
    require(player["cell"] in (form(0x31B27), form(0x33D33)), "Expected Bendu inside Leafrot Cave")
    quests = {v["quest"]: v for v in state["quests"]}
    quest = quests[form(0x7BF2)]
    stages = [10, 20] if read else [10]
    require(quest["running"] and quest["stage"] == stages[-1]
            and [entry["stage"] for entry in quest["journal"]] == stages, "Unexpected lich contract journal")
    script = next(v for v in state["script_instances"] if v["context"] == quest["quest"]
                  and v["unit"].startswith(form(0xC489E) + "@"))
    require([v["value"] for v in script["locals"]] == [0, .5, 2 if read else 0],
            "Unexpected hourglass, quest timer or journal script state")
    refs = {v["key"]: v for v in state["references"]}
    require(refs[form(0x36484)]["enabled"] and not refs[form(0x31B44)]["enabled"],
            "Unexpected necromancer or dead drop state")
    require(count(player, 0x2FB3E) == 1 and count(player, 0x2FB3F) == 0,
            "Expected the first orders before stealing the hourglass")
    if read:
        book = refs[form(0x3647F)]
        require(book["enabled"] and not book["deleted"], "Celedaen's journal disappeared")
        instance = next(v for v in state["script_instances"] if v["context"] == book["key"]
                        and v["unit"].startswith(form(0x36480) + "@"))
        require([v["value"] for v in instance["locals"]] == [1], "Journal did not enable itself")
        require(book["custom_state"].get("obscript.last_activator") == player["reference"],
                "Celedaen's journal was not activated by Bendu")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entrance", "journal", "reloaded"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path, read in ((args.entrance, False), (args.journal, True), (args.reloaded, True)):
        inspect(path, read)
        print(f"Verified {path.name}", flush=True)
