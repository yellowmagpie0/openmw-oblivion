"""Check Cheydinhal's post-crisis setup and its state after restarting the game."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events


def verify_save(path):
    check_survivors(load_save(path), path)


def check_survivors(state, path="survivors"):
    refs = {r["key"]: r for r in state["references"]}
    for actor in (0x31BC6, 0x31BC8):
        require(refs[form(actor)]["custom_state"].get("obscript.no_rumors") is False,
                f"{path}: missing rumor override on {form(actor)}")
    for guard in (0x8FD02, 0x8FD04, 0x31C74):
        require(not refs[form(guard)]["enabled"], f"{path}: siege guard {form(guard)} remains enabled")
    script = next(s for s in state["script_instances"] if s["context"] == form(0xC452E)
                  and s["unit"].startswith(form(0xC8921) + "@"))
    require(script["locals"][0]["value"] == 1, f"{path}: PostMQSetup did not finish")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("reloaded", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    verify_save(args.save)
    verify_save(args.reloaded)
    verify_events(args.log, [f"setnorumors actor={form(0x31BC6)} value=0",
                             f"setnorumors actor={form(0x31BC8)} value=0",
                             *(f"disable ref={form(guard)}" for guard in (0x8FD02, 0x8FD04, 0x31C74))])
    print("Verified the survivors' rumor overrides and the retired siege guards across a cold restart.")
