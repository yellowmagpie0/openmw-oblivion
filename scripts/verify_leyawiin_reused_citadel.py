"""Verify that Leyawiin rearmed Bravil's Gore Steeple before the player reached the sigil stone."""
import argparse
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify_reuse(before, entrance, stone, log):
    sigil = form(0xC47A2)
    unit = form(0xBF02E) + "@oblivion.esm/object/unit=0"
    for path, spent in ((before, True), (entrance, False), (stone, False)):
        state = load_save(path)
        refs = {row["key"]: row for row in state["references"]}
        instance = next(row for row in state["script_instances"] if row["context"] == sigil and row["unit"] == unit)
        require(bool(instance["locals"][3]["value"]) == spent
                and bool(refs[sigil]["custom_state"].get("obscript.destroyed")) == spent,
                f"{path}: wrong sigil availability")
        require(refs[form(0x26EBE)]["custom_state"].get("obscript.destroyed")
                and not refs[form(0x26F13)]["custom_state"].get("obscript.destroyed")
                and counters(state) == [4, 28, 0, 4], f"{path}: incorrect city gate state")
    require(state["player"]["cell"] == form(0x4C9BF), f"{stone}: missed the Sigillum Sanguis")
    verify_events(log, [f"event=onreset unit={form(0xC89C8)}", f"reset3dstate ref={form(0xC479F)}",
                        f"reset3dstate ref={form(0xC47A0)}", f"event=onreset unit={form(0xBF02E)}",
                        f"Oblivion gate travel: ref={form(0x4BD3D)} marker={form(0x4CDC3)}",
                        f"result=teleport ref={form(0x4CDC1)}", "Bruma save requested LeyawiinSigilStone"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "entrance", "stone", "log"):
        parser.add_argument(name, type=Path)
    verify_reuse(**vars(parser.parse_args()))
    print("Verified that Gore Steeple rearmed for Leyawiin and remained open until the player reached the stone.")
