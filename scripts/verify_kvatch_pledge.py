"""Verify Castle Kvatch's victory, its reward and the seventh Bruma pledge."""

import argparse
import math
import re
from pathlib import Path

from verify_chorrol_aid_request import QUEST, form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_martin_artifact import fame
from verify_noon_inscription import count


CASTLE, SAVLIAN, GOLDWINE = map(form, (0x28C72, 0x28A7A, 0x31E98))
RING = 0x32DA0
COURTYARD = tuple(map(form, (0x31E94, 0xC5DE, 0x7BAD2, 0x7BAD1, 0x7BAD0, 0x31E93, 0x31E92, 0x31E8F, 0x31E77)))
REINFORCEMENTS = tuple(map(form, (0x26F1A, 0x3E471)))


def journal(stage):
    return {"stage": stage, "entries": [0], "unresolved": False}


def verify(found, looted, won, pledged, cold, log, escape_log, return_log, reload_log):
    before = load_save(found)
    old = {q["quest"]: q for q in before["quests"]}
    player = before["player"]
    refs = {r["key"]: r for r in before["references"]}
    corpse = refs[GOLDWINE]
    require(old[CASTLE]["stage"] == 70 and player["cell"] == corpse["cell"] == form(0x2CDCC)
            and math.dist(player["position"][:3], corpse["position"][:3]) < 160
            and count(corpse, RING) == 1 and count(player, RING) == 0,
            f"{found}: expected to be beside the Count with his ring still on him")
    life = {a["actor"]: a["phase"] for a in before["native_actor_life"]}
    require(all(life[key] == 1 for key in COURTYARD) and life[SAVLIAN] in (0, 2),
            f"{found}: expected the courtyard defeated and Savlian alive")
    trace = log.read_text(errors="replace")
    stage70 = f"setstage quest={CASTLE} stage=70"
    fight = trace[:trace.index(stage70)]
    require(all(fight.count(f"actor={key} killer=") == 1 for key in COURTYARD),
            f"{log}: not all nine courtyard death callbacks preceded the advance")
    awards = re.findall(r"additem owner=dynamic:player:0+1 list=content:oblivion.esm:0c49cb "
                        r"item=(content:oblivion.esm:[0-9a-f]+) count=1", return_log.read_text(errors="replace"))
    require(len(awards) == 1, f"{log}: expected exactly one Kvatch cuirass")
    award = int(awards[0].rsplit(":", 1)[1], 16)
    verify_events(log, [stage70, f"actor={SAVLIAN} info={form(0x32D9F)}",
                        f"result=teleport ref={form(0x2D0CE)}", f"result=teleport ref={form(0x2D0CB)}",
                        f"result=teleport ref={form(0x2CDCE)}", "Bruma save requested KvatchFoundGoldwine",
                        f"setstage quest={CASTLE} stage=90", "Bruma save requested KvatchGoldwineRingTaken"])
    verify_events(escape_log, ["Loading saved game 'KvatchGoldwineRingRested'",
                        f"result=teleport ref={form(0x2CE35)}", f"actor={form(0x32DA5)} killer=",
                        "Bruma save requested KvatchRingEscapeNorth"])
    verify_events(return_log, ["Loading saved game 'KvatchRingEscapeNorth'",
                        f"actor={form(0x32DA6)} killer=", f"result=teleport ref={form(0x2D0CC)}",
                        f"item={awards[0]} count=1", f"setstage quest={CASTLE} stage=100",
                        f"actor={SAVLIAN} info={form(0x91C5A)}", "Bruma save requested KvatchCastleWon",
                        f"setstage quest={QUEST} stage=33", f"setstage quest={QUEST} stage=100",
                        f"actor={SAVLIAN} info={form(0x26EA9)}", "Bruma save requested SevenAlliesPledged"])
    verify_events(reload_log, ["Loading saved game 'SevenAlliesPledged'",
                               "Bruma save requested SevenAlliesReloaded"])

    for path, siege_won, aid in ((looted, False, False), (won, True, False),
                                  (pledged, True, True), (cold, True, True)):
        state = load_save(path)
        quests = {q["quest"]: q for q in state["quests"]}
        castle = quests[CASTLE]
        stages = [90, 100] if siege_won else [90]
        require(castle["stage"] == stages[-1] and castle["running"] != siege_won
                and castle["completed_stages"] == [*old[CASTLE]["completed_stages"], *stages]
                and castle["journal"] == [*old[CASTLE]["journal"], *(journal(stage) for stage in stages)],
                f"{path}: incorrect castle quest or journal")
        refs = {r["key"]: r for r in state["references"]}
        player = state["player"]
        require(count(refs[GOLDWINE], RING) == 0 and count(player, RING) == int(not siege_won)
                and count(refs[SAVLIAN], RING) == int(siege_won), f"{path}: wrong signet ring owner")
        require(count(player, award) == count(before["player"], award) + int(siege_won)
                and fame(state) == fame(before) + int(siege_won) + int(aid), f"{path}: wrong reward or Fame")
        require(all(refs[key]["enabled"] == aid for key in REINFORCEMENTS)
                and counters(state) == [6 + int(aid), 0, 0, 6], f"{path}: wrong Bruma pledge or soldiers")
        if aid:
            ally_quest = quests[QUEST]
            require(ally_quest["stage"] == 100 and not ally_quest["running"]
                    and ally_quest["completed_stages"] == sorted([*old[QUEST]["completed_stages"], 33, 100])
                    and ally_quest["journal"] == [*old[QUEST]["journal"], journal(33), journal(100)],
                    f"{path}: missing the seventh pledge or the quest conclusion")
        else:
            require(quests[QUEST] == old[QUEST], f"{path}: premature aid progress")
        require(player["actor_values"]["health.current"] > 0
                and next(a for a in state["native_actor_life"] if a["actor"] == SAVLIAN)["phase"] in ((0,) if siege_won else (0, 2)),
                f"{path}: Savlian or the player died")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("found", "looted", "won", "pledged", "cold", "log", "escape_log", "return_log", "reload_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the courtyard, signet ring, castle reward and all seven Bruma pledges through reload.")
