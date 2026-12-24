"""Check the Countess's journey, the assembled council and her deployment order."""

import argparse
from pathlib import Path

from verify_miscarcand_delivery import DEFENSE
from verify_noon_inscription import form, load_save, require, verify_events


COUNTESS = form(0x036276)
CHAPEL = form(0x03062D)


def check_council(state, path, *, audience=False, deployment=False):
    quest = next(q for q in state["quests"] if q["quest"] == DEFENSE)
    stage = 30 if deployment else 20
    require(quest["running"] and quest["stage"] == stage and quest["journal"][-1]["stage"] == stage,
            f"{path}: unexpected Defense of Bruma progress")
    refs = {r["key"]: r for r in state["references"]}
    require(form(0x02777A) in state["spoken_dialogue_infos"], f"{path}: missing the Countess's agreement")
    if audience:
        require(state["player"]["cell"] == form(0x035FC5), f"{path}: expected Castle Bruma")
    else:
        require(state["player"]["cell"] == CHAPEL, f"{path}: player outside the chapel")
        if deployment:
            require(form(0x027783) in state["spoken_dialogue_infos"], f"{path}: missing battle order")
        else:
            require(all(refs[form(ref)]["cell"] == CHAPEL for ref in (0x036276, 0x01E745, 0x01CB98, 0x032A17)),
                    f"{path}: council members missing from the chapel")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("audience", "council", "reloaded", "deployment", "log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for path in (args.audience, args.council, args.reloaded, args.deployment):
        state = load_save(path)
        check_council(state, path, audience=path == args.audience, deployment=path == args.deployment)
    verify_events(args.log, ["Fast travelled to Castle Bruma", f"result=teleport ref={form(0x0303F0)}",
                             f"setstage quest={DEFENSE} stage=20", f"result=teleport ref={form(0x03040C)}",
                             f"Native dialogue menu: actor={COUNTESS} info={form(0x0272BD)}",
                             f"setstage quest={DEFENSE} stage=30"])
    print("Verified the Castle Bruma audience, the council through reload and the deployment order.")
