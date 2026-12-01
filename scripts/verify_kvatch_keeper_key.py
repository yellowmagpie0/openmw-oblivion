"""Verify looting the Sigil Keeper advances the siege once and survives reload."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_noon_inscription import count


def verify(before, log, taken, reload_log, reloaded):
    keeper, siege, sprawl = map(form, (0x878D5, 0x224D8, 0x33B5E))
    key = 0x93EF5
    source = load_save(before)
    quests = {q["quest"]: q for q in source["quests"]}
    original = quests[siege]
    corpse = next(r for r in source["references"] if r["key"] == keeper)
    player = source["player"]
    require(original["stage"] == 30 and count(corpse, key) == 1 and count(player, key) == 0
            and corpse["cell"] == player["cell"] == sprawl
            and math.dist(corpse["position"][:3], player["position"][:3]) < 160,
            f"{before}: expected to stand beside the keeper with his key still on him")
    require(next(a for a in source["native_actor_life"] if a["actor"] == keeper)["phase"] == 1,
            f"{before}: keeper is alive")
    key_owner = None
    for path in (taken, reloaded):
        state = load_save(path)
        q = next(q for q in state["quests"] if q["quest"] == siege)
        player = state["player"]
        corpse = next(r for r in state["references"] if r["key"] == keeper)
        require(count(corpse, key) == 0 and count(player, key) == 1 and player["cell"] == sprawl,
                f"{path}: the corpse-to-player transfer did not persist")
        require(q["running"] and q["completed_stages"] == [*original["completed_stages"], 40]
                and q["stage"] == 40 and q["journal"] == [*original.get("journal", []),
                {"stage": 40, "unresolved": False, "entries": [0, 1]}], f"{path}: incorrect siege journal")
        owner = next(i["script_owner"] for i in player["inventory"] if i["base"] == form(key))
        unit = form(0x1896B8) + "@oblivion.esm/object/unit=0"
        require(owner and owner.startswith("dynamic:inventory-script:")
                and (key_owner is None or key_owner == owner)
                and any(i["unit"] == unit and i["context"] == owner for i in state["script_instances"]),
                f"{path}: missing or changed inventory script owner")
        key_owner = owner
        require(next(q for q in state["quests"] if q["quest"] == QUEST) == quests[QUEST]
                and counters(state) == counters(source) == [6, 0, 0, 6], f"{path}: unexpected Bruma progress")

    add = f"inventory add event: item={form(key)} self={key_owner} container={player['reference']}"
    event = f"event=onadd unit={unit} instance={key_owner}"
    stage = f"setstage quest={siege} stage=40"
    verify_events(log, ["Bruma save requested KvatchReturnedToKeeper", add, event, stage,
                        "Bruma save requested KvatchKeeperKey"])
    verify_events(reload_log, ["Loading saved game 'KvatchKeeperKey'", "Bruma save requested KvatchKeeperKeyReloaded"])
    for path, expected in ((log, 1), (reload_log, 0)):
        trace = path.read_text(errors="replace")
        require(all(trace.count(line) == expected for line in (add, event, stage)), f"{path}: repeated or missing key event")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "taken", "reload_log", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Sigil Keep Key, its inventory script owner and both siege journal entries through reload.")
