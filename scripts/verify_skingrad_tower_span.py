"""Verify the upper Skingrad span after a linked switch and after loading a pre-fix save."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def check_crossing(path):
    state = load_save(path)
    p = state["player"]
    require(p["cell"] == form(0x4C448) and math.dist(p["position"][:3], (0, 1242, -800)) < 400
            and p["actor_values"]["health.current"] > 0, f"{path}: player did not reach the left tower landing")
    require(counters(state) == [1, 22, 0, 1], f"{path}: unexpected aid progress")


def verify(source, live_log, crossed, legacy, legacy_log, legacy_crossed):
    before = load_save(source)
    require(before["player"]["cell"] == form(0x4D5FD), f"{source}: expected the right tower batten")
    old = load_save(legacy)
    saved_span = next(r for r in old["references"] if r["key"] == form(0x32432))["custom_state"]
    require(saved_span.get("obscript.animation_group") == "forward"
            and saved_span.get("obscript.animation_playing") is False
            and "obscript.animation_progress" not in saved_span, f"{legacy}: expected a pre-fix span request")
    crossing = [f"result=teleport ref={form(0x4D603)}", "step 67128 66183 5234", "step 69206 66188 5240",
                f"result=teleport ref={form(0x32438)}"]
    verify_events(live_log, ["Lock one of two has been released",
                             f"playgroup ref={form(0x32432)} group=forward played=true", *crossing])
    verify_events(legacy_log, crossing)
    check_crossing(crossed)
    check_crossing(legacy_crossed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "live_log", "crossed", "legacy", "legacy_log", "legacy_crossed"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified both Skingrad tower span crossings, including the pre-fix save.")
