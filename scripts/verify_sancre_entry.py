"""Verify Sancre Tor discovery, the keyed entrance, and a fresh-process reload."""

import argparse
from pathlib import Path

from verify_azuras_star import count, form, load_save, require, verify_events


QUEST, DOOR, EXTERIOR, ENTRY, MARKER = map(form, (0x01E72B, 0x092E65, 0x00DD6D, 0x033FD1, 0x026EBD))
KEY = 0x00A23F
KEY_REMOVAL = f"removeitem owner=dynamic:player:0000000000000001 item={form(KEY)} count=1"


def verify_save(path, inside):
    state = load_save(path)
    player = state["player"]
    require(player["actor_values"]["health.current"] > 0 and count(player, KEY) == int(not inside),
            f"{path}: expected a living player and the correct Sancre Tor Key count")
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(quest["running"] and quest["stage"] == 30 and quest["completed_stages"] == [5, 10, 20, 30]
            and quest["journal"][-1] == {"stage": 30, "entries": [0], "unresolved": False},
            f"{path}: unexpected Blood of the Divines progress")

    refs = {ref["key"]: ref for ref in state["references"] if ref["key"] in (DOOR, MARKER)}
    door = refs[DOOR]
    require((door["lock_level"] <= 0 if inside else door["lock_level"] == 100)
            and door["custom_state"].get("locked") is (not inside),
            f"{path}: wrong Sancre Tor entrance lock state")
    require(refs[MARKER]["custom_state"].get("native.map_marker.reveal") == 3,
            f"{path}: Sancre Tor marker was not discovered")
    require(player["cell"] == (ENTRY if inside else EXTERIOR), f"{path}: wrong Sancre Tor cell")
    if not inside:
        x, y, z = player["position"][:3]
        require((x + 46972)**2 + (y - 137050)**2 + (z - 24040)**2 <= 420**2,
                f"{path}: expected the player near the keyed door")


def verify(approach, entered, reloaded, route_log):
    verify_save(approach, False)
    verify_save(entered, True)
    verify_save(reloaded, True)
    verify_events(route_log, [
        f"discovered ref={MARKER}",
        f"setstage quest={QUEST} stage=30",
        "Bruma save requested SancreApproach",
        KEY_REMOVAL,
        f"door activation: result=teleport ref={DOOR}",
        "Bruma save requested SancreEntry",
    ])
    log = route_log.read_text(encoding="utf-8", errors="replace")
    require(log.count(KEY_REMOVAL) == 1, f"{route_log}: expected one authored removal of the Sancre Tor Key")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("approach", "entered", "reloaded", "route_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Sancre Tor discovery, normal keyed entry and a living player after cold reload.")
