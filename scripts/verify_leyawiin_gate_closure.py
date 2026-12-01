"""Verify Leyawiin's sigil reward, gate collapse and return after a cold reload."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require
from verify_chorrol_soldiers import counters
from verify_skingrad_gate_closure import verify_closure


def verify(before, log, returned, reloaded):
    state = load_save(before)
    cell = state["player"]["cell"]
    stone_refs = {i["context"] for i in state["script_instances"]
                  if i["unit"] == form(0xBF02E) + "@oblivion.esm/object/unit=0"}
    stones = [r["key"] for r in state["references"] if r["cell"] == cell and r["key"] in stone_refs]
    require(counters(state) == [4, 28, 0, 4] and len(stones) == 1,
            f"{before}: expected Leyawiin's outstanding request and a sigil chamber")
    verify_closure(state, log, returned, reloaded, gate=form(0x26F13), partner=form(0x53201), sigil=stones[0],
                   report_counters=[4, 44, 0, 5], troops=(0x26F1D, 0x3E472),
                   return_cell=0x6122, position=(104644, -137451, 50))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "log", "returned", "reloaded"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Leyawiin's sigil reward, gate closure and cold return.")
