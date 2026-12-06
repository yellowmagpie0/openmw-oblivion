"""Verify the pilgrimage's authored transition from an earned game save."""
import argparse
import math
from pathlib import Path

from tes4_runtime_state import _save_records, load_save

PILGRIMAGE = "content:knights.esp:002d41"
SHRINE = "content:knights.esp:002d40"
RETURN_MARKER = "content:knights.esp:002698"
VISION_LIGHT = "content:knights.esp:00268e"
PELINAL = "content:knights.esp:0026a6"
GRACE = "content:oblivion.esm:014d23"
VANUA_GATE = "content:knights.esp:001853"


def wrapper_fields(path):
    data = path.read_bytes()
    return {(record, name): data[start + 8:end] for _, _, record, fields in _save_records(data)
            if record in (b"ENAB", b"INPU") for name, start, end in fields}


def by_key(records, field, value):
    return next(record for record in records if record[field] == value)


def player_actor(state):
    return by_key(state["native_actor_values"], "actor", state["player"]["reference"])


def check_vision(before_path, after_path, variant):
    before = load_save(before_path)
    after = load_save(after_path)
    pilgrimage = by_key(after["quests"], "quest", PILGRIMAGE)
    shrine = by_key(after["quests"], "quest", SHRINE)
    return_marker = by_key(after["references"], "key", RETURN_MARKER)
    assert pilgrimage["stage"] == 200 and not pilgrimage["running"], pilgrimage
    assert shrine["stage"] == 5 and shrine["running"], shrine
    assert by_key(after["references"], "key", VANUA_GATE)["custom_state"]["locked"] is False
    for stage in (*range(11, 21), 30, 35, 40, 50, 60, 70, 200):
        assert pilgrimage["completed_stages"].count(stage) == 1, stage
    assert all(after["player"]["cell"] == ref["cell"] for ref in (before["player"], return_marker))
    # The Talos checkpoint was saved on the slope. The player settled
    # downhill during the cold load before activating the same altar.
    assert math.dist(before["player"]["position"][:3], return_marker["position"][:3]) <= 160
    assert math.dist(after["player"]["position"][:2], return_marker["position"][:2]) <= 1
    assert abs(after["player"]["position"][2] - return_marker["position"][2]) <= 64
    flags = wrapper_fields(after_path)
    assert flags[(b"ENAB", b"TELE")] == b"\x01"
    assert not int.from_bytes(flags[(b"INPU", b"CFLG")], "little") & 0x4
    assert not by_key(after["references"], "key", VISION_LIGHT)["enabled"]
    assert not by_key(after["references"], "key", PELINAL)["enabled"]
    assert player_actor(after)["reputation"]["infamy"] == 0
    assert player_actor(before)["reputation"]["infamy"] == (11 if variant == "penitent" else 0)
    assert bool(after["player_spell_overrides"].get(GRACE)) == (variant == "clean")
    print(f"{variant}: all prayers retained, Pelinal completed, returned to {return_marker['cell']}, "
          "fast travel and movement restored, Vanua quest active")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("variant", choices=["clean", "penitent"])
    args = parser.parse_args()
    check_vision(args.before, args.after, args.variant)
