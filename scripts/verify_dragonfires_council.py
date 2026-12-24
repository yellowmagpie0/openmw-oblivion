"""Check Ocato's recognition of Martin and the scripted interruption by the messenger."""
import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events

QUEST = form(0x2A38F)
LINES = (0x49812, 0x49816, 0x146F0, 0x146EE, 0x146F1, 0x146F2, 0x146EF)


def verify(save, log):
    check_audience(load_save(save))
    check_interruption(log)
    print("Verified the messenger's interruption, council subtitles and both attackers.")


def check_audience(state):
    quest = next(q for q in state["quests"] if q["quest"] == QUEST)
    require(state["player"]["cell"] == form(0x14684), "The player must be in the Elder Council Chamber")
    require(quest["stage"] == 21 and quest["running"]
            and {10, 14, 15, 16, 18, 19, 20, 21} <= set(quest["completed_stages"]), "Incomplete audience")


def check_interruption(log):
    verify_events(log, [f"setstage quest={QUEST} stage=14", "showdialogsubtitles enabled=1",
                        "setcrimegold ref=dynamic:player:0000000000000001 requested=0",
                        *(f"dialog-subtitle info={form(info)} response=0" for info in LINES),
                        "showdialogsubtitles enabled=0", f"startcombat actor={form(0x48931)}",
                        f"startcombat actor={form(0xB9832)}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    verify(args.save, args.log)
