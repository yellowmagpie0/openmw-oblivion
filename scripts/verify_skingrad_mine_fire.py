"""Verify the right-tower mine's fire projectile, instant damage and saved burn."""
import argparse
import math
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


MINE = form(0x185760)
SPELL = form(0x55B6)
PLAYER = "dynamic:player:0000000000000001"


def exposure(path):
    state = load_save(path)
    actor = state["player"]
    require(actor["cell"] == form(0x4F7D9), f"{path}: expected the right tower hall")
    ref = next(row for row in state["references"] if row["key"] == MINE)
    return actor["actor_values"]["health.current"], actor["position"][:3], ref


def verify(before, failed, old_log, flight, burning, settled, log, reloaded, cold_log, from_flight, flight_log):
    start, _, _ = exposure(before)
    unchanged, position, old = exposure(failed)
    require(math.isclose(unchanged, start, abs_tol=0.01) and not old["enabled"]
            and 200 < math.dist(position, (237, -170, 2274)) < 250,
            f"{failed}: expected the missed hit beside the spent mine")
    verify_events(old_log, ["deferred command=cast unit=" + form(0xC5593), f"disable ref={MINE}"])

    impact = f"target={PLAYER} damage=26 burn=2 duration=5"
    verify_events(log, [f"TES4 environmental projectile: source={MINE}", impact, f"disable ref={MINE}"])
    launched = load_save(flight)
    projectiles = [p for p in launched["native_magic_projectiles"] if p["caster"] == MINE]
    require(len(projectiles) == 1 and projectiles[0]["source"] == SPELL and projectiles[0]["magnitude"] == 26
            and math.isclose(launched["player"]["actor_values"]["health.current"], start, abs_tol=0.01),
            f"{flight}: expected the projectile before the first hit")
    verify_events(flight_log, [impact, f"disable ref={MINE}"])
    require(flight_log.read_text().count(impact) == 1 and log.read_text().count(impact) == 1,
            "Expected exactly one player impact in each flight")
    current, position, ref = exposure(burning)
    fire = ref["custom_state"]
    age = fire.get("native.fire.age." + PLAYER, -1)
    require(fire.get("native.fire.spell") == SPELL and fire.get("native.fire.duration") == 5
            and fire.get("native.fire.magnitude") == 2 and fire.get("native.fire.target." + PLAYER) == 1
            and 0 < age < 5 and math.isclose(start - current, 26 + 2 * age, abs_tol=0.05)
            and 200 < math.dist(position, (237, -170, 2274)) < 250,
            f"{burning}: incorrect impact or remaining burn")
    verify_events(cold_log, [f"disable ref={MINE}"])
    require(impact not in cold_log.read_text(), f"{cold_log}: the instant hit repeated after reload")
    for path in (settled, reloaded, from_flight):
        health, _, ref = exposure(path)
        require(math.isclose(start - health, 36, abs_tol=0.05) and not ref["enabled"]
                and not any(key.startswith("native.fire.") for key in ref["custom_state"]),
                f"{path}: incorrect final Health or stale burn")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "failed", "old_log", "flight", "burning", "settled", "log", "reloaded", "cold_log",
                 "from_flight", "flight_log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the Skingrad mine's instant hit and five-second burn through a restart.")
