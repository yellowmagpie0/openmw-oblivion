"""Check Fort Sutch's one-time conversation trigger across Bendu’s shopping trip."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require


def check(path, started, picks):
    state = load_save(path)
    require(state["player"]["cell"] == form(0x2C165), f"Expected Three Brothers Trade Goods in {path.name}")
    script = next(s for s in state["script_instances"] if s["context"] == form(0x2F29C)
                  and s["unit"].startswith(form(0x26E66) + "@"))
    flags = [v["value"] for v in script["locals"][4:6]]
    require(flags == [started, 0], f"Unexpected Fort Sutch conversation flags {flags} in {path.name}")
    require(count(state["player"], 0xA) == picks, f"Unexpected lockpick count in {path.name}")
    print(f"{path.name} verified with flags {flags} and {picks} lockpicks", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("original_failure", "shop_entry", "after_pickup"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check(args.original_failure, 1, 0)
    check(args.shop_entry, 0, 0)
    check(args.after_pickup, 0, 3)
