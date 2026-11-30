"""Verify the Countess of Anvil reaches her audience and requests her gate closed."""
import argparse
import json
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(stalled, events, morning, audience, log):
    countess, throne, hall = map(form, (0xBE4A, 0xC126, 0x308CC))
    def ai(state):
        return next(row for row in state["actor_ai"] if row["actor"] == countess)

    old = ai(load_save(stalled))
    require(old["package"] == throne and old["cell"] == form(0x2C37D) and old["destination_cell"] == hall
            and old["phase"] == 12, f"{stalled}: expected the original stalled morning audience")
    transitions = []
    for line in events.read_text().splitlines():
        event = json.loads(line)
        if event.get("actor") == countess and event["event"] == "door-transition" and event["package"] == throne:
            transitions.append(event["reason"].split()[0])
    expected = [f"door={form(door)}" for door in (0x33BF9, 0x38E95)]
    require(any(transitions[i:i + 2] == expected for i in range(len(transitions))),
            f"{events}: missing the Countess's passage from royal quarters through private quarters to the hall")
    current = ai(load_save(morning))
    require(current["package"] == throne and current["cell"] == hall, f"{morning}: missing morning audience")
    verify_events(log, ["Fast travelled to Castle Anvil", f"result=teleport ref={form(0x38DEC)}",
                        f"setstage quest={QUEST} stage=20", f"actor={countess} info={form(0x26E9F)} choices="])
    state = load_save(audience)
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    refs = {row["key"]: row for row in state["references"]}
    require(quest["running"] and quest["stage"] == 50 and quest["journal"][-1]["stage"] == 20
            and counters(state) == [2, 20, 0, 2], f"{audience}: incorrect Anvil gate request")
    require(state["player"]["cell"] == hall and ai(state)["cell"] == hall
            and refs[form(0x18AE1B)]["enabled"]
            and all(not refs[form(k)]["enabled"] for k in (0x26EC2, 0x3E46C, 0x3E46B)),
            f"{audience}: incorrect audience, gate parent or Anvil soldiers")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stalled", "events", "morning", "audience", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Anvil's morning audience and gate request.")
