"""Verify the first citadel hall with and without the wait that restored the knights."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_kvatch_guard_defense import health


def verify(before, fallen, rested, upper, failed_log, log):
    farwil, bremman = form(0x31BC6), form(0x31BC8)
    verify_events(failed_log, [f"actor={form(0x2B029)} killer={bremman}", "Bruma save requested CheydinhalCitadelDoor7",
                               f"actor={bremman} killer={form(0x165C97)}", "Bruma save requested CheydinhalBremmanFallen"])
    verify_events(log, ["Loading saved game 'CheydinhalCitadelDoor7'", "native rest hour: sleeping=false completed=1 total=1",
                        "Bruma save requested CheydinhalHallRest", f"result=teleport ref={form(0x2AFD8)}",
                        "Bruma save requested CheydinhalCitadelDoor20", f"result=teleport ref={form(0x2B055)}"])
    source = load_save(before)
    require(0 < health(source, bremman) < 6, f"{before}: expected Bremman wounded after defending the party")
    dead = load_save(fallen)
    victim = next(a for a in dead["native_actor_life"] if a["actor"] == bremman)
    require(victim["phase"] == 1 and victim["killer"] == form(0x165C97), f"{fallen}: missing lethal encounter")
    for path, cell in ((rested, form(0x230EF)), (upper, form(0x230EA))):
        state = load_save(path)
        require(state["player"]["cell"] == cell and counters(state) == [5, 30, 0, 5], f"{path}: unexpected progress")
        quest = next(q for q in state["quests"] if q["quest"] == form(0x31B77))
        require(quest["running"] and quest["stage"] == 60, f"{path}: expected active rescue")
        for actor in (farwil, bremman):
            life = next(a for a in state["native_actor_life"] if a["actor"] == actor)
            ref = next(a for a in state["references"] if a["key"] == actor)
            require(life["phase"] == 0 and ref["cell"] == cell and ref["enabled"] and health(state, actor) > 0,
                    f"{path}: missing living knight {actor}")
            if path == rested:
                base = next(a for a in state["native_actor_values"] if a["actor"] == actor)["values"][8][0]
                require(health(state, actor) == base and health(source, actor) < base,
                        f"{path}: the wait did not restore {actor}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "fallen", "rested", "upper", "failed_log", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Bremman's death on the first attempt and both knights surviving the first hall on replay.")
