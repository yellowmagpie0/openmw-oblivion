"""Verify that Orthe and Eldamil finish the authored inspection on their own."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require, verify_events
from verify_paradise_bands import PARADISE


def check_inspection(state, log):
    actors = (form(0x3CD1F), form(0x3C808))
    lines = (0x3EAAA, 0x3EAB5, 0x3EAB6, 0x3EAB7, 0x3EAB8, 0x3EABA, 0x3EABC, 0x3EABD)
    events = []
    for index, line in enumerate(lines):
        result = f"event=__result unit={form(line)}@"
        voice = f"package-conversation info={form(line)} ref={actors[index % 2]}"
        if index == len(lines) - 1:
            events.extend([voice, result, f"setstage quest={PARADISE} stage=58"])
        else:
            events.append(result)
            if index == 0:
                events.append(f"setstage quest={PARADISE} stage=57")
            events.append(voice)
    verify_events(log, events)
    quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
    require(quest['stage'] == 58 and quest['completed_stages'][-3:] == [56, 57, 58], 'Missing inspection stages')
    require(set(map(form, lines)).issubset(state['spoken_dialogue_infos']), 'Missing spoken INFO history')
    require(state['player']['cell'] == form(0x3AF13), 'Wrong grotto')


def verify(save, log):
    check_inspection(load_save(save), log)
    print("Verified all eight voiced turns and their quest results.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    verify(args.save, args.log)
