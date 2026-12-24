"""Verify the battle order deploys the citizens and issues Martin's helmet once."""

import argparse
from pathlib import Path

from verify_bruma_council import DEFENSE
from verify_noon_inscription import count, form, load_save, require, verify_events


MARTIN, HELMET = form(0x01E745), 0x01FED2
CITIZENS = (0x036283, 0x03626B, 0x03626D, 0x03626C, 0x03627E, 0x03627F, 0x036280, 0x015DA8, 0x036284)


MARKERS = (0x03D603, 0x03D604, 0x03D605, 0x03D606, 0x03D5FF, 0x03D600, 0x03D601, 0x03D602, 0x03D5FE)


def check_deployment(state, path, helmets):
    refs = {r["key"]: r for r in state["references"]}
    quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
    script = next(i for i in state["script_instances"] if i["context"] == DEFENSE)
    require(quest["stage"] == 30 and quest["running"] and script["locals"][1]["value"] == 0,
            f"{path}: the deployment script has not finished")
    require(count(refs[MARTIN], HELMET) == helmets + 1, f"{path}: incorrect number of helmets")
    require(all(refs[form(ref)]["cell"] != form(0x03062D) for ref in CITIZENS),
            f"{path}: a citizen was left in the chapel")


def check_orders(path):
    log = path.read_text(errors="replace")
    helmet = f"additem owner={MARTIN} item={form(HELMET)} count=1"
    require(log.count(helmet) == 1 and not any("diagnostic:" in line and form(0x0152E6) in line
            for line in log.splitlines()), "Repeated or interrupted battlefield setup")
    verify_events(path, [f"setstage quest={DEFENSE} stage=30", helmet,
                         *(f"moveto ref={form(ref)} marker={form(marker)}" for ref, marker in zip(CITIZENS, MARKERS)),
                         f"evp actor={form(CITIZENS[1])} evaluated=true"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("council", "deployed", "reloaded", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    before = load_save(args.council)
    helmets = count(next(r for r in before["references"] if r["key"] == MARTIN), HELMET)
    for path in (args.deployed, args.reloaded):
        state = load_save(path)
        check_deployment(state, path, helmets)
    check_orders(args.log)
    print("Verified all nine citizens moved and Martin received one helmet across a fresh reload.")
