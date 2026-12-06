"""Verify a base-game save loaded and resaved with the official Knights plugin."""

import argparse
from pathlib import Path

from tes4_runtime_state import load_save


ALTAR = "content:oblivion.esm:010491"
ORIGINAL_ALTAR = "content:oblivion.esm:064dad"
KNIGHTS_ALTAR = "content:knights.esp:000e6a"
DELETED_OBJECT = "content:oblivion.esm:0354ab"
MARA_SCRIPT = "content:oblivion.esm:066cd9"
MARA_ALTAR = "content:oblivion.esm:06c406"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def content(state):
    return {entry["plugin"]: entry["fingerprint"] for entry in state["content"]}


def bases(state):
    return {entry["key"]: entry["base"] for entry in state["references"]}


def reputation(state):
    identity = state["player"]["reference"]
    return next(actor["reputation"] for actor in state["native_actor_values"] if actor["actor"] == identity)


def altar_locals(state, plugin):
    unit = f"{MARA_SCRIPT}@{plugin}/object/unit=0"
    matching = [script["locals"] for script in state["script_instances"]
                if script["context"] == MARA_ALTAR and script["unit"] == unit]
    require(len(matching) == 1, f"Expected one {plugin} script instance for the Altar of Mara")
    return matching[0]


def verify(source, destination, restarted, rejected_log):
    require(f"TES4 runtime-state reference base mismatch: {ALTAR}" in rejected_log.read_text(errors="replace"),
            "The baseline run should have rejected the save at the replaced altar")
    original = load_save(source)
    old_content = content(original)
    old_bases = bases(original)
    old_locals = altar_locals(original, "oblivion.esm")
    require("knights.esp" not in old_content and old_bases.get(ALTAR) == ORIGINAL_ALTAR
            and DELETED_OBJECT in old_bases, "The original save should carry both obsolete reference entries")

    for path in (destination, restarted):
        restored = load_save(path)
        new_content = content(restored)
        new_bases = bases(restored)
        require(old_content.items() <= new_content.items() and "knights.esp" in new_content,
                f"{path}: original content identities and Knights should be present")
        require(new_bases.get(ALTAR) == KNIGHTS_ALTAR and DELETED_OBJECT not in new_bases,
                f"{path}: the replaced altar and deleted chapel object should follow Knights")
        require(altar_locals(restored, "knights.esp") == old_locals,
                f"{path}: the Altar of Mara lost its saved script locals")
        for field in ("name", "class", "race", "cell", "inventory"):
            require(restored["player"][field] == original["player"][field], f"{path}: player {field} changed")
        require(reputation(restored) == reputation(original), f"{path}: player reputation changed")
        completed = {quest["quest"]: set(quest["completed_stages"]) for quest in restored["quests"]}
        for quest in original["quests"]:
            if quest["completed_stages"]:
                require(set(quest["completed_stages"]) <= completed.get(quest["quest"], set()),
                        f"{path}: lost progress in {quest['quest']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("source", "destination", "restarted", "rejected_log"):
        parser.add_argument(argument, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Knights save admission, chapel overrides, and the cold resave.")
