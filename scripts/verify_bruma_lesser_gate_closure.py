"""Verify that closing one unlinked battlefield gate persists and leaves its neighbors open."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


GATES = tuple(map(form, (0x027574, 0x027571, 0x02756F, 0x02756E)))


def verify(path, closed):
    refs = {r["key"]: r for r in load_save(path)["references"]}
    for index, key in enumerate(GATES):
        state = refs[key]["custom_state"]
        require(bool(state.get("obscript.destroyed")) == (closed and index == 0),
                f"{path}: unexpected destruction state for {key}")
        if closed and index == 0:
            require(state.get("obscript.animation_group") == "unequip", f"{path}: missing collapse animation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "after", "reloaded", "log", "reload_log"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    verify(args.before, False)
    verify(args.after, True)
    verify(args.reloaded, True)
    collapse = f"gate-collapse ref={GATES[0]} played=true"
    verify_events(args.log, [f"closed-oblivion-gate ref={GATES[0]}", collapse])
    require(args.log.read_text().count(collapse) == 1 and collapse not in args.reload_log.read_text(),
            "The collapse replayed")
    print("Verified one addressed gate collapsed once and stayed closed through reload; its neighbors stayed open.")
