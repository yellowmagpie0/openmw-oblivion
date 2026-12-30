"""Check an Arena Yellow Team crossfire encounter in an OpenMW verbose log."""

import argparse
from pathlib import Path
import re

from verify_noon_inscription import form, require


def verify(log):
    fighter, archer = map(form, (0x18AE68, 0x18AE69))
    releases = set()
    impact = None
    counted = attacked = False
    for line in log:
        shot = re.search(r"actor arrow released: id=(\d+) .*caster=(\S+)", line)
        if shot and shot[2] == archer:
            releases.add(shot[1])
        hit = re.search(r"actor arrow impact: id=(\d+) target=(\S+) damage=(\S+)", line)
        if hit and hit[1] in releases and hit[2] == fighter and impact is None:
            require(float(hit[3]) > 0, "Crossfire must still deal physical damage")
            impact = hit[1]
        if impact is None:
            continue
        if line.rstrip().endswith(f"friendly arrow hit: victim={fighter} shooter={archer} count=1"):
            counted = True
        melee = re.search(r"melee hit committed: actor=(\S+) .*victim=(\S+)", line)
        if melee and melee[1] == fighter:
            require(melee[2] != archer, "Fighter retaliated against his archer")
            if melee[2].startswith("dynamic:player:"):
                attacked = True
        if "native death callback:" in line and any(
                f"actor={key}" in line for key in (fighter, archer, "dynamic:player:")):
            break
    require(impact is not None, "No friendly hit observed, repeat the encounter")
    require(counted, "Missing first friendly-hit notification")
    require(attacked, "Fighter did not land a subsequent hit on the player")
    return impact


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    with parser.parse_args().log.open(errors="replace") as stream:
        print("Verified allied arrow", verify(stream))
