"""Verify Bravil's eastern tower entrance, elevator and gate control across a restart."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(ridge, entrance, reloaded, landing, control, opened, road_log, tower_log):
    switch, latch, lift = map(form, (0x3F7EC, 0x3F7EA, 0x6C157))
    ridge_state = load_save(ridge)
    lives = {row["actor"]: row for row in ridge_state["native_actor_life"]}
    require(all(lives[form(actor)]["phase"] == 1 and lives[form(actor)]["killer"] == "dynamic:player:0000000000000001"
                for actor in (0x17699A, 0x1769B1, 0x1769EE, 0x17789A)), f"{ridge}: unresolved ridge encounters")
    verify_events(road_log, ["Bruma save requested BravilNorthernRidge", "Bruma save requested BravilEasternShore",
                             "Bruma save requested BravilEasternTowerDoor", f"result=teleport ref={form(0x3E710)}",
                             "Bruma save requested BravilEasternTower"])
    verify_events(tower_log, ["Reading save file BravilEasternTower.omwsave", "Bruma save requested BravilEasternTowerReloaded",
                              f"playgroup ref={lift} group=forward played=true",
                              "Bruma save requested BravilEasternLiftLanding", "Bruma save requested BravilEastGateControl",
                              f"playgroup ref={switch} group=forward played=true",
                              f"activate-script ref={latch} activator={switch}", "message text=You have opened a gate.",
                              "Bruma save requested BravilEastSwitchOpened"])
    ridge_quest = next(q for q in ridge_state["quests"] if q["quest"] == QUEST)
    for path, position, tolerance in (
        (entrance, (-216, 616, -508), 120),
        (reloaded, (-216, 616, -508), 120),
        (landing, (-204, 357, 516), 150),
        (control, (-568, -347, 2534), 230),
        (opened, (-568, -347, 2534), 230),
    ):
        state = load_save(path)
        player = state["player"]
        require(player["cell"] == form(0x3E50D) and player["actor_values"]["health.current"] > 0
                and math.dist(player["position"][:3], position) < tolerance, f"{path}: wrong tower landing")
        quest = next(q for q in state["quests"] if q["quest"] == QUEST)
        gate = next(row for row in state["references"] if row["key"] == form(0x26EBE))
        require(quest == ridge_quest and quest["running"] and quest["journal"][-1]["stage"] == 26
                and counters(state) == [3, 26, 0, 3]
                and gate["custom_state"].get("native.oblivion_gate.partner") == form(0x3C9FA)
                and not gate["custom_state"].get("obscript.destroyed"), f"{path}: incorrect Bravil gate or request")
        script = next(row for row in state["script_instances"] if row["context"] == switch
                      and row["unit"] == form(0xC49FC) + "@oblivion.esm/object/unit=0")
        values = [v["value"] if v is not None else None for v in script["locals"]]
        # OblivionGateSwitch01 declares myParent, mySelf, opened, GatesOpen, Busy.
        if path == opened:
            require(values[:4] == [latch, switch, 1, 1], f"{path}: switch did not open")
        else:
            require(values[2:4] == [0, 0], f"{path}: switch opened before activation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ridge", "entrance", "reloaded", "landing", "control", "opened", "road_log", "tower_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bravil's eastern tower, lift and gate control.")
