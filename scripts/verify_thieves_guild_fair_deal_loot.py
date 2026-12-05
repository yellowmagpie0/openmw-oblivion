"""Verify the Fair Deal's loose stock keeps its owner through pickup and a cold reload."""

import argparse
from pathlib import Path

from verify_noon_inscription import count, form, load_save, require
from verify_thieves_guild_fencing import fenced
from verify_thieves_guild_recruitment import quest, reference

NILAWEN = form(0xA087)
MISDIRECTION = form(0x36332)
SHOP_LOOT = ((0xA9648, 0x2457F), (0xA964A, 0x24581), (0xA964B, 0x1F112), (0xA963D, 0x849D5))


def verify_course(before, baseline, corrected, cold):
    for placed, base in SHOP_LOOT:
        key = form(base)
        require(count(before["player"], base) == 0 and reference(before, form(placed))["custom_state"]["count"] == 1,
                f"The shared replay should start with {key} on the shelf")
        require(count(baseline["player"], base) == 1
                and any(item["base"] == key and item["owner"] == "null" for item in baseline["player"]["inventory"]),
                f"The old game should lose shop ownership for {key}")
        for state in (corrected, cold):
            require(count(state["player"], base) == 1
                    and any(item["base"] == key and item["owner"] == NILAWEN for item in state["player"]["inventory"])
                    and reference(state, form(placed))["custom_state"]["taken"],
                    f"Taking {key} should transfer Nilawen's stock to Bendu as stolen goods")
    for state in (before, baseline, corrected, cold):
        require(fenced(state) == 237 and quest(state, MISDIRECTION)["stage"] == 0,
                "Pickup should preserve the fencing ledger and commission")
        player = next(actor for actor in state["native_actor_values"] if actor["actor"].startswith("dynamic:player:"))
        require(not (player.get("bounty") or {}).get("normal", 0) and not state["native_crime"]["incidents"],
                "The theft should leave no reported crime")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for checkpoint in ("before", "baseline", "corrected", "cold"):
        parser.add_argument(checkpoint, type=Path)
    verify_course(*(load_save(path) for path in vars(parser.parse_args()).values()))
    print("Verified inherited shop ownership through pickup and a cold reload.")
