"""Verify Berich's key recovery, the castle passage and the gate lever through reload."""

import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_noon_inscription import count


CASTLE, BERICH, LEVER = map(form, (0x28C72, 0x91A1, 0x277E4))
KEY = 0x31D31
GATES = tuple(map(form, (0x28C55, 0x28C58)))


def verify(before, looted, passage, raised, cold, log, reload_log):
    source = load_save(before)
    original = {q["quest"]: q for q in source["quests"]}
    old = original[CASTLE]
    corpse = next(r for r in source["references"] if r["key"] == BERICH)
    player = source["player"]
    require(old["stage"] == 45 and old["completed_stages"] == [10, 20, 30, 40, 45]
            and count(corpse, KEY) == 1 and count(player, KEY) == 0
            and player["cell"] == corpse["cell"]
            and math.dist(player["position"][:3], corpse["position"][:3]) < 160,
            f"{before}: expected the player beside Berich's body with the key still on him")
    fallen = next(a for a in source["native_actor_life"] if a["actor"] == BERICH)
    require(fallen["phase"] == 1, f"{before}: expected the recovery branch after Berich's death")

    stage60 = f"setstage quest={CASTLE} stage=60"
    verify_events(log, [f"setstage quest={CASTLE} stage=30",
                        f"setstage quest={CASTLE} stage=40",
                        f"result=teleport ref={form(0x2A256)}", f"result=teleport ref={form(0x27A24)}",
                        f"setstage quest={CASTLE} stage=45", f"actor={BERICH} killer={fallen['killer']} handled=true",
                        "Bruma save requested KvatchBesideBerich", "Bruma save requested KvatchGuardHouseKeyLooted",
                        f"result=teleport ref={form(0x5D0AB)}", f"setstage quest={CASTLE} stage=50",
                        f"setquestobject base={form(KEY)} flag=0", "Bruma save requested KvatchCastlePassage",
                        f"result=teleport ref={form(0x26593)}", "Bruma save requested KvatchGateLeverReady",
                        *(f"playgroup ref={key} group=forward played=true" for key in (LEVER, *GATES)),
                        f"enablelinkedpathpoints object={LEVER} changed=true",
                        stage60, "Bruma save requested KvatchGateRaised"])
    require(log.read_text(errors="replace").count(stage60) == 1, f"{log}: repeated gate opening stage")
    verify_events(reload_log, ["Loading saved game 'KvatchGateRaised'",
                               "Bruma save requested KvatchGateRaisedReloaded"])
    restart = reload_log.read_text(errors="replace")
    require(stage60 not in restart, f"{reload_log}: the lever quest result replayed after load")

    for path, stages in ((looted, []), (passage, [50]), (raised, [50, 60]), (cold, [50, 60])):
        state = load_save(path)
        current = {q["quest"]: q for q in state["quests"]}
        quest = current[CASTLE]
        player = state["player"]
        refs = {r["key"]: r for r in state["references"]}
        latest = stages[-1] if stages else 45
        require(quest["running"] and quest["stage"] == latest
                and quest["completed_stages"] == [*old["completed_stages"], *stages]
                and quest["journal"] == [*old["journal"], *(
                    {"stage": stage, "entries": [0], "unresolved": False} for stage in stages)],
                f"{path}: incorrect castle stages or journal")
        require(counters(state) == counters(source) == [6, 0, 0, 6] and current[QUEST] == original[QUEST],
                f"{path}: unexpected aid progress")
        require(count(player, KEY) == 1 and count(refs[BERICH], KEY) == 0
                and player["actor_values"]["health.current"] > 0, f"{path}: lost the key transfer or the player died")
        require(next(a for a in state["native_actor_life"] if a["actor"] == BERICH) == fallen,
                f"{path}: lost Berich's death state")
        if latest >= 50:
            require(state["quest_book_flags"].get(form(KEY)) is False
                    and not refs[form(0xCD4D5)]["enabled"], f"{path}: incorrect transition into the castle passage")
        if latest == 50:
            require(player["cell"] == form(0x27676), f"{path}: expected the player in the passage")
        elif latest == 60:
            lever = next(i for i in state["script_instances"] if i["context"] == LEVER
                         and i["unit"] == form(0x27687) + "@oblivion.esm/object/unit=0")
            require(player["cell"] == form(0xDB05)
                    and math.dist(player["position"][:3], refs[LEVER]["position"][:3]) < 160,
                    f"{path}: expected the player beside the lever")
            require([local["value"] for local in lever["locals"]] == [1, 1] and refs[form(0x26154)]["enabled"]
                    and all(refs[key]["custom_state"].get("obscript.animation_group") == "forward" for key in GATES),
                    f"{path}: lost the raised gate or the marker for Savlian's advance")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "looted", "passage", "raised", "cold", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Berich's key, the castle passage and both raised gate halves through reload.")
