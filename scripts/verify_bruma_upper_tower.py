"""Check the Fury Spike balcony climb and the party's Corridors of Dark Salvation checkpoint."""

import argparse
import math
from itertools import combinations
from pathlib import Path

from verify_bruma_gate_tower import PARTY, TOWER, check_party, form, load_save, require


CORRIDORS = form(0x56198)
UPPER_DOOR = form(0x56232)
DEFENDERS = (form(0x5620F), form(0x56211))


def spawned_defenders(state, path):
    # Both placements use LL1Daedra75 (LVLD 25). Absence alone is insufficient.
    refs = {r["key"]: r for r in state["references"] if r["key"] in DEFENDERS}
    lives = {a["actor"] for a in state["native_actor_life"]}
    for actor in DEFENDERS:
        ref = refs.get(actor)
        require(ref and ref["enabled"] and not ref["deleted"], f"{path}: missing placement {actor}")
        empty = ref["custom_state"].get("native.levelled_actor.empty") is True
        if empty:
            require(actor not in lives and ref["base"] == form(0x34098), f"{path}: invalid empty roll {actor}")
        else:
            require(actor in lives and ref["base"] != form(0x34098), f"{path}: missing defender {actor}")
    return tuple(actor for actor in DEFENDERS if actor in lives)


def check_landing(state, path, cell, landing, radius, defenders_dead):
    refs = {r["key"]: r for r in state["references"]}
    members = [state["player"], *(refs[key] for key in PARTY)]
    require(all(member["cell"] == cell for member in members), f"{path}: party outside expected cell")
    positions = [member["position"][:3] for member in members]
    require(all(math.dist(pos, landing) < radius for pos in positions), f"{path}: party outside landing")
    require(all(math.dist(a, b) > 35 for a, b in combinations(positions, 2)), f"{path}: party overlaps")
    lives = {a["actor"]: a["phase"] for a in state["native_actor_life"]}
    require(all(lives.get(key) == 0 for key in PARTY), f"{path}: guard down")
    expected_phase = 1 if defenders_dead else 0
    require(all(lives.get(actor) == expected_phase for actor in spawned_defenders(state, path)),
            f"{path}: unexpected defender state")


def check_crossing(run_log, defenders):
    events = run_log.read_text(encoding="utf-8", errors="replace")
    before, crossing, _ = events.partition(f"result=teleport ref={UPPER_DOOR} destination=FormId:0x1056198")
    require(crossing, f"{run_log}: missing door to the Corridors of Dark Salvation")
    deaths = [line for line in before.splitlines() if "native death callback:" in line]
    for actor in defenders:
        require(any(f" actor={actor} " in line for line in deaths), f"{run_log}: missing fight with {actor}")


def verify(balcony, upper_landing, run_log, corridors, reload_save):
    source = check_party(balcony, TOWER)
    defenders = spawned_defenders(source, balcony)
    check_landing(source, balcony, TOWER, (878, 161, 2355), 450, False)
    landing = load_save(upper_landing)
    require(spawned_defenders(landing, upper_landing) == defenders, "Tower placements changed")
    check_landing(landing, upper_landing, TOWER, (-600, 390, 2987), 400, True)
    check_crossing(run_log, defenders)
    for path in (corridors, reload_save):
        state = check_party(path, CORRIDORS)
        require(spawned_defenders(state, path) == defenders, "Tower placements changed")
        check_landing(state, path, CORRIDORS, (1700, 149, -672), 400, True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("balcony", "upper_landing", "run_log", "corridors", "reload_save"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the tower encounters, the upper door, and the party at the corridor entrance before and after reload.")
