"""Check template packages from the Bruma battlefield and the isolated Dremora probe."""

import argparse
from pathlib import Path

from verify_bruma_first_wave import wave
from verify_noon_inscription import form, load_save, require


def packages(state):
    return {row["actor"]: row["package"] for row in state["actor_ai"]}


def verify(wave_paths, boss_paths):
    selections = []
    for path in wave_paths:
        state = load_save(path)
        actors = wave(state)
        ai = packages(state)
        selected = {(ref, ai[ref]) for marker, (ref, _) in actors.items()
                    if marker in (form(0x03ABA5), form(0x03ABA6)) and ai[ref] != "null"}
        require(selected and all(pkg in {form(n) for n in range(0x03AB8A, 0x03AB8E)} for _, pkg in selected),
                f"{path}: missing gate scamp package")
        selections.append(selected)
    require(selections[0] == selections[1], "Scamp package changed through reload")
    boss = None
    for path in boss_paths:
        state = load_save(path)
        actor, base = wave(state)[form(0x03ABA4)]
        require(base == form(0x000FCC) and packages(state)[actor] == form(0x03ABB6),
                f"{path}: Dremora Churl did not select the template's advance package")
        require(boss is None or actor == boss, "Dremora identity changed through reload")
        boss = actor


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wave", type=Path, nargs=2)
    parser.add_argument("boss", type=Path, nargs=2)
    args = parser.parse_args()
    verify(args.wave, args.boss)
    print("Verified scamp and Dremora template packages and persistence through fresh reloads.")
