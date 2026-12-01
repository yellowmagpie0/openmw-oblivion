"""Verify both knights follow through the last two citadel doors after their fight."""
import argparse
import math
from pathlib import Path

from verify_chorrol_aid_request import form, load_save, require, verify_events
from verify_chorrol_soldiers import counters


def verify(balcony, sigillum, stone, returned, log):
    bremman = form(0x31BC8)
    enemy = form(0x3B7B1)
    verify_events(log, ["Loading saved game 'CheydinhalHighestHall'", f"actor={enemy} killer={bremman}",
                        f"result=teleport ref={form(0x2B249)}", "Bruma save requested UpperBalconyParty30",
                        f"result=teleport ref={form(0x2AFDA)}", "Bruma save requested TogetherInsideSigillum",
                        f"actor={form(0x2B02F)} killer={form(0x31BC6)}", f"actor={form(0x2B030)} killer={bremman}",
                        "Bruma save requested PartyAtCheydinhalStone", f"closed-oblivion-gate ref={form(0x26F12)}",
                        "Bruma save requested CheydinhalPartyReturned"])
    for path, cell in ((balcony, form(0x230EF)), (sigillum, form(0x230ED)), (stone, form(0x230ED))):
        state = load_save(path)
        player = state["player"]
        lives = {l["actor"]: l for l in state["native_actor_life"]}
        require(player["cell"] == cell and lives[enemy]["phase"] == 1 and lives[enemy]["killer"] == bremman,
                f"{path}: wrong arrival or outstanding upper-hall opponent")
        quest = next(q for q in state["quests"] if q["quest"] == form(0x31B77))
        require(quest["stage"] == 60 and counters(state) == [5, 30, 0, 5], f"{path}: unexpected quest change")
        for knight in (form(0x31BC6), bremman):
            ref = next(v for v in state["references"] if v["key"] == knight)
            ai = next(v for v in state["actor_ai"] if v["actor"] == knight)
            require(lives[knight]["phase"] == 0 and ref["cell"] == cell and ai["cell"] == cell
                    and ai["target"] == player["reference"] and math.dist(ref["position"][:3], player["position"][:3]) < 500,
                    f"{path}: {knight} has not followed the player through the door")

    home = load_save(returned)
    refs = {r["key"]: r for r in home["references"]}
    life = {a["actor"]: a["phase"] for a in home["native_actor_life"]}
    quest = next(q for q in home["quests"] if q["quest"] == form(0x31B77))
    require(quest["stage"] == 80 and counters(home) == [5, 45, 0, 6] and home["player"]["cell"] == form(0x5DEF)
            and refs[form(0x26F12)]["custom_state"].get("obscript.destroyed"), f"{returned}: missing gate closure")
    require(all(life[k] == 0 and refs[k]["enabled"] and refs[k]["cell"] == form(0x5DEF)
                for k in (form(0x31BC6), bremman)), f"{returned}: a knight failed to return alive")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("balcony", "sigillum", "stone", "returned", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Farwil and Bremman cross the upper balcony and enter the Sigillum together.")
