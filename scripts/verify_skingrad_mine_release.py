"""Verify the Skingrad tower mine fragments and their lifetime across a restart."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


FIRST, SECOND = form(0x185760), form(0x18575E)
MODEL = "meshes/oblivion/clutter/traps/obminetrap01.nif"


def check(path, released, enabled):
    state = load_save(path)
    poses = {p["reference"]: p for p in state["native_animated_references"]}
    refs = {r["key"]: r for r in state["references"]}
    require(state["player"]["cell"] == form(0x4F7D9), f"{path}: expected the right tower hall")
    for mine in (FIRST, SECOND):
        require(refs[mine]["enabled"] == enabled and not refs[mine]["deleted"], f"{path}: wrong mine visibility")
        require((mine in poses) == (mine in released), f"{path}: wrong physical owner")
        if mine in poses:
            pose = poses[mine]
            require(pose["base"] == form(0xB52AA) and pose["model"] == MODEL and len(pose["bodies"]) == 8,
                    f"{path}: wrong fragment model or body count")


def verify(run_log, aftermath, in_flight, cold_log, cold_aftermath):
    release = "TES4 animated reference released: "
    verify_events(run_log, [f"{release}{FIRST} bodies=8", f"{release}{SECOND} bodies=8",
                            f"disable ref={FIRST}", f"disable ref={SECOND}"])
    check(in_flight, {FIRST}, True)
    check(aftermath, {FIRST, SECOND}, False)
    verify_events(cold_log, [f"{release}{SECOND} bodies=8", f"disable ref={FIRST}", f"disable ref={SECOND}"])
    require(f"{release}{FIRST}" not in cold_log.read_text(), f"{cold_log}: first mine released a second time")
    check(cold_aftermath, {FIRST, SECOND}, False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("run_log", "aftermath", "in_flight", "cold_log", "cold_aftermath"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified both mine releases and a restart with the first mine's fragments in flight.")
