"""Verify Anvil's Nether Tunnels entrance, reciprocal return, reentry and saved pairing."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(stalled, old_log, inside, returned, reentered, log, reloaded):
    city, entrance, partner = map(form, (0x26EBF, 0x9BDDF, 0x9AFEC))
    field = "native.oblivion_gate.door." + entrance
    def gate(state):
        return next(ref["custom_state"] for ref in state["references"] if ref["key"] == city)

    previous = load_save(stalled)
    verify_events(old_log, [f"result=animated ref={entrance}"])
    require(field not in gate(previous), f"{stalled}: unexpected tunnel link before the repair")
    verify_events(log, [f"Oblivion gate travel: ref={entrance} marker={form(0x9AFED)}",
                        f"Oblivion gate travel: ref={partner} marker={form(0x9BDEF)}",
                        f"Oblivion gate travel: ref={entrance} marker={form(0x9AFED)}"])
    quest = next(row for row in previous["quests"] if row["quest"] == QUEST)
    for path in (inside, returned, reentered, reloaded):
        state = load_save(path)
        target = previous["player"]["cell"] if path == returned else form(0x9A99B)
        position = (659, -4790, 830) if path == returned else (649, -796, 1649)
        player = state["player"]
        require(player["cell"] == target and math.dist(position, player["position"][:3]) < 160
                and player["actor_values"]["health.current"] > 0, f"{path}: incorrect tunnel landing")
        require(gate(state).get(field) == partner and gate(state).get("native.oblivion_gate.partner") == form(0x9BDE9),
                f"{path}: lost cave or city gate pairing")
        require(next(row for row in state["quests"] if row["quest"] == QUEST) == quest
                and quest["journal"][-1]["stage"] == 20 and counters(state) == [2, 20, 0, 2],
                f"{path}: city request changed during cave travel")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stalled", "old_log", "inside", "returned", "reentered", "log", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Anvil Nether Tunnels round trip and saved pairing.")
