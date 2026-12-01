"""Check the Cheydinhal sigil stone, both rescued knights and the fixed gate across reload."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters
from verify_noon_inscription import count
from verify_skingrad_gate_closure import verify_closure


def verify(stone, log, returned, cold, reload_log, reward):
    source = load_save(stone)
    gate, exit_door, sigil, wayward = map(form, (0x26F12, 0x31BC9, 0x2B016, 0x31B77))
    marker = form(0x32DFF)
    knights = [form(0x31BC6), form(0x31BC8)]
    quest = next(q for q in source["quests"] if q["quest"] == wayward)
    require(quest["stage"] == 60 and counters(source) == [5, 30, 0, 5]
            and source["player"]["cell"] == form(0x230ED), f"{stone}: missing outstanding rescue or aid request")
    verify_events(log, [f"result=animated ref={form(0x3B7B9)}", f"result=animated ref={form(0x3B7C4)}",
                        f"result=teleport ref={form(0x3B7A1)}", f"result=teleport ref={form(0x2AFD6)}",
                        f"result=animated ref={form(0x3B7C5)}", f"result=teleport ref={form(0x2B249)}",
                        f"result=teleport ref={form(0x2AFDA)}", "Bruma save requested CheydinhalSigilStone",
                        *(f"moveto ref={k} marker={marker}" for k in knights),
                        f"closed-oblivion-gate ref={gate} exit={exit_door}", f"setstage quest={wayward} stage=80"])
    verify_events(reload_log, ["Loading saved game 'CheydinhalGateClosed'", "Bruma save requested CheydinhalClosureReloaded"])
    verify_closure(source, log, returned, cold, gate=gate, partner=exit_door, sigil=sigil,
                   report_counters=[5, 45, 0, 6], troops=(0x26F0B, 0x3E46D), return_cell=0x5DEF,
                   position=(107712, 96072, 7864), fame_gain=1)
    for path in (returned, cold):
        state = load_save(path)
        rescue = next(q for q in state["quests"] if q["quest"] == wayward)
        require(rescue["running"] and rescue["stage"] == 80 and rescue["journal"][:-1] == quest["journal"]
                and rescue["journal"][-1] == {"stage": 80, "entries": [1], "unresolved": False},
                f"{path}: missing journal directing the player to speak to Farwil")
        refs = {r["key"]: r for r in state["references"]}
        life = {a["actor"]: a["phase"] for a in state["native_actor_life"]}
        for k in knights:
            require(life[k] == 0 and refs[k]["enabled"] and refs[k]["cell"] == refs[marker]["cell"]
                    and math.dist(refs[k]["position"][:3], refs[marker]["position"][:3]) < 1600,
                    f"{path}: knight {k} did not return alive to the patrol")

    verify_events(reload_log, [f"setstage quest={wayward} stage=90", f"actor={knights[0]} info={form(0x2E71E)}",
                               f"list={form(0x6B678)} item={form(0x6B676)} count=1",
                               f"actor={knights[0]} info={form(0x31840)}", "Bruma save requested CheydinhalKnightReward"])
    rewarded = load_save(reward)
    rescue = next(q for q in rewarded["quests"] if q["quest"] == wayward)
    script = next(i for i in rewarded["script_instances"] if i["context"] == wayward
                  and i["unit"] == form(0x31BC4) + "@oblivion.esm/quest/unit=0")
    require(rescue["stage"] == 90 and rescue["journal"][-1]["stage"] == 90 and script["locals"][4]["value"] == 0
            and script["locals"][16]["value"] == 1
            and count(rewarded["player"], 0x6B676) == count(source["player"], 0x6B676) + 1,
            f"{reward}: missing post-rescue thanks or Knights of the Thorn medallion")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("stone", "log", "returned", "cold", "reload_log", "reward"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified the sigil reward, six closed city gates and both living knights in Tamriel through reload.")
