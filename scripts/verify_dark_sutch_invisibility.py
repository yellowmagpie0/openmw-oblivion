"""Check the stock Weak Potion of Invisibility's debit and shared active effect."""

import argparse
import struct
from pathlib import Path

from tes4_runtime_state import _save_records
from verify_noon_inscription import count, load_save, require


def inspect(path, bottles, active):
    state = load_save(path)
    require(count(state["player"], 0x9847D) == bottles, f"Wrong potion count in {path.name}")
    data = path.read_bytes()
    player = next(subrecords for _, _, kind, subrecords in _save_records(data) if kind == b"PLAY")
    matches = []
    for index, (tag, start, end) in enumerate(player):
        if tag != b"MGEF" or not data[start + 8:end].lower().rstrip(b"\0").endswith(b"invisibility"):
            continue
        scalars = {}
        for name, start, end in player[index + 1:]:
            if name in (b"MGEF", b"ID__", b"QID_"):
                break
            if name in (b"DURA", b"LEFT"):
                scalars[name] = struct.unpack("<f", data[start + 8:end])[0]
            if name == b"LEFT":
                break
        matches.append(scalars)
    require(len(matches) == int(active), f"Wrong active Invisibility count in {path.name}")
    if active:
        effect, = matches
        require(effect[b"DURA"] == 15 and 0 < effect[b"LEFT"] <= 15, f"Wrong remaining duration in {path.name}")
        return effect[b"LEFT"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for label in ("original_failed_use", "active", "cold_active", "expired", "cancelled"):
        parser.add_argument(label, type=Path)
    args = parser.parse_args()
    inspect(args.original_failed_use, 1, False)
    elapsed = inspect(args.active, 0, True)
    restored = inspect(args.cold_active, 0, True)
    require(restored <= elapsed, "Reload refreshed the potion duration")
    inspect(args.expired, 0, False)
    inspect(args.cancelled, 0, False)
    print("Verified one potion debit, the 15-second effect, persistence, expiration and cancellation.")
