"""Verify Regulus's request, the north road and the crossing into Bravil's Wastes."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(before, audience, approach, inside, log):
    count, marker, gate, partner = map(form, (0xA121, 0x26EC1, 0x26EBE, 0x3C9FA))
    state = load_save(before)
    old = next(row for row in state["quests"] if row["quest"] == QUEST)
    require(old["journal"][-1]["stage"] == 21 and counters(state) == [3, 0, 0, 3],
            f"{before}: expected the three pledges through Anvil")
    journal = [*old["journal"], {"stage": 26, "entries": [0], "unresolved": False}]
    for path in (audience, approach, inside):
        state = load_save(path)
        quest = next(row for row in state["quests"] if row["quest"] == QUEST)
        refs = {row["key"]: row for row in state["references"]}
        player = state["player"]
        require(quest["running"] and quest["journal"] == journal and counters(state) == [3, 26, 0, 3]
                and not refs[marker]["enabled"], f"{path}: incorrect outstanding request")
        if path == audience:
            actor = next(row for row in state["actor_ai"] if row["actor"] == count)
            require(actor["cell"] == player["cell"] == form(0x2FF50), f"{path}: missing the audience with Regulus")
        else:
            require(refs[gate]["enabled"] and not refs[gate]["custom_state"].get("obscript.destroyed"),
                    f"{path}: Bravil gate unavailable")
            if path == approach:
                require(player["cell"] == form(0x65E0)
                        and math.dist(player["position"][:3], (71021, -26094, 1443)) < 500
                        and "native.oblivion_gate.partner" not in refs[gate]["custom_state"],
                        f"{path}: expected the exterior gate approach")
            else:
                require(player["cell"] == form(0x3E5B0)
                        and math.dist(player["position"][:3], (67356, 58488, 116)) < 100
                        and refs[gate]["custom_state"].get("native.oblivion_gate.partner") == partner,
                        f"{path}: incorrect landing or saved gate pair")
    verify_events(log, ["Fast travelled to Castle Bravil", f"result=teleport ref={form(0x3189B)}",
                        f"setstage quest={QUEST} stage=26", f"actor={count} info={form(0x26E9B)} choices=",
                        f"result=teleport ref={form(0x3195D)}", f"result=teleport ref={form(0x5603)}",
                        f"Oblivion gate travel: ref={gate} marker={form(0x91CA3)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "audience", "approach", "inside", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bravil's audience, outstanding request and gate crossing.")
