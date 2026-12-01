"""Verify the southern plaza battle, its cold reload and the handoff to the castle assault."""

import argparse
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame


SIEGE, CASTLE, SAVLIAN, ILEND = map(form, (0x224D8, 0x28C72, 0x28A7A, 0x98138))
ATTACKERS = tuple(map(form, (0x7200C, 0x7200D, 0x7200E, 0x7200F, 0x72010, 0x72012)))


def verify(entered, log, cleared, cold, reload_log, safe, briefing):
    before = load_save(entered)
    ready = {q["quest"]: q for q in before["quests"]}
    require(ready[SIEGE]["stage"] == 65 and before["player"]["cell"] == form(0x71F8C),
            f"{entered}: expected arrival in the southern plaza")
    original_life = {a["actor"]: a for a in before["native_actor_life"]}
    require(all(original_life[k]["phase"] == 0 for k in (*ATTACKERS, SAVLIAN, ILEND)),
            f"{entered}: the wave and both guards should start alive")

    trace = log.read_text(errors="replace")
    stage80 = f"setstage quest={SIEGE} stage=80"
    verify_events(log, ["Loading saved game 'KvatchEnteredSouthernPlaza'",
                        f"setstage quest={SIEGE} stage=70", stage80,
                        "Bruma save requested KvatchPlazaClearedForAllies",
                        f"setstage quest={SIEGE} stage=90", f"actor={SAVLIAN} info={form(0x24851)}",
                        "Bruma save requested KvatchSurvivorsSafe",
                        f"result=teleport ref={form(0x7214E)}",
                        f"setstage quest={SIEGE} stage=100", f"setstage quest={CASTLE} stage=10",
                        f"actor={SAVLIAN} info={form(0x28865)}", "Bruma save requested KvatchCastleBriefing"])
    for key in ATTACKERS:
        require(trace.count(f"actor={key} killer=") == 1, f"{log}: expected one death callback for {key}")
    require(trace.count(stage80) == 1, f"{log}: repeated plaza completion")
    verify_events(reload_log, ["Loading saved game 'KvatchPlazaClearedForAllies'",
                               "Bruma save requested KvatchPlazaReloaded"])
    restart = reload_log.read_text(errors="replace")
    require(stage80 not in restart and all(f"actor={key} killer=" not in restart for key in ATTACKERS),
            f"{reload_log}: plaza battle events replayed on load")

    life_at_clearance = None
    for path, stages in (
        (cleared, [70, 80]),
        (cold, [70, 80]),
        (safe, [70, 80, 90]),
        (briefing, [70, 80, 90, 100]),
    ):
        state = load_save(path)
        quests = {q["quest"]: q for q in state["quests"]}
        siege = quests[SIEGE]
        stage = stages[-1]
        completed = stage == 100
        journal = [{"stage": entry, "entries": [0], "unresolved": False} for entry in stages]
        require(siege["running"] != completed and siege["stage"] == stage
                and siege["completed_stages"] == [*ready[SIEGE]["completed_stages"], *stages]
                and siege["journal"] == [*ready[SIEGE]["journal"], *journal],
                f"{path}: incorrect siege stages or journal")
        castle = quests[CASTLE]
        if completed:
            require(castle["running"] and castle["stage"] == 10 and castle["completed_stages"] == [10]
                    and castle["journal"] == [{"stage": 10, "entries": [0], "unresolved": False}]
                    and state["player"]["cell"] == form(0x2A24B),
                    f"{path}: missing the castle briefing in the chapel")
        else:
            require(castle == ready[CASTLE], f"{path}: castle assault started before the chapel briefing")
        require(quests[QUEST] == ready[QUEST] and counters(state) == counters(before) == [6, 0, 0, 6],
                f"{path}: unexpected Bruma progress")
        life = {a["actor"]: a for a in state["native_actor_life"]}
        fallen = {key: life[key] for key in (*ATTACKERS, ILEND)}
        require(all(a["phase"] == 1 for a in fallen.values()) and life[SAVLIAN]["phase"] == 0
                and state["player"]["actor_values"]["health.current"] > 0, f"{path}: incorrect battle outcome")
        require(life_at_clearance is None or fallen == life_at_clearance, f"{path}: fallen actor state changed")
        life_at_clearance = fallen
        require(fame(state) == fame(before) + int(stage >= 90), f"{path}: incorrect Fame after the battle")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entered", "log", "cleared", "cold", "reload_log", "safe", "briefing"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the six plaza kills, cold battle outcome and castle briefing.")
