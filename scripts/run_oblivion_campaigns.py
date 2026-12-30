#!/usr/bin/env python3
"""Play earned campaign checkpoints under Xvfb and inspect fresh saves."""
import argparse
import json
import os
from pathlib import Path
import sys
from functools import partial

from oblivion_compat import run_scenario

from verify_isles_roundtrip import verify, check_ending
from verify_imperial_dragon_armor import HEAVY, LIGHT, QUEST
from verify_dark_listener import MOTHER, SANCTUARY, WHISPERS
from verify_noon_inscription import form, count, require

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'scripts/data/oblivion_compat'
REPLAY = 'bruma-integration/replay/'
SEEDS = {
    'main': 'mq-dec16/fire04/user/saves/Bendu_Olo/Autosave.omwsave',
    'brotherhood': REPLAY + 'db17-41/user/saves/Bendu_Olo/Return.omwsave',
    'isles-623': REPLAY + 'isles-issmi-final-623/user/saves/Bendu_Olo/ShiveringIslesColdEnding623.omwsave',
    'isles-624': REPLAY + 'isles-issmi-final-624/user/saves/Bendu_Olo/ShiveringIslesColdEnding624.omwsave',
}


def check_main(state, *, finished):
    quests = {q['quest']: q for q in state['quests']}
    finale, armor = quests[form(0x2A38F)], quests[QUEST]
    require(finale['stage'] == 100 and not finale['running'], 'Missing completed Dragonfires')
    require(armor['stage'] == (30 if finished else 20) and armor['running'] != finished,
            'Wrong Imperial Dragon Armor stage')
    player = state['player']
    if finished:
        require(player['cell'] == form(0x2C17B), 'Expected armory')
    require(all(count(player, item) == int(finished) for item in HEAVY)
            and not any(count(player, item) for item in LIGHT), 'Incorrect armor inventory')


def check_brotherhood(state, *, finished):
    quests = {q['quest']: q for q in state['quests']}
    mother, whispers = quests[MOTHER], quests[WHISPERS]
    require(mother['stage'] == (100 if finished else 60) and mother['running'] != finished,
            'Wrong Honor Thy Mother stage')
    require(whispers['stage'] == (10 if finished else 0) and whispers['running'] == finished,
            'Wrong Whispers of Death stage')
    player = state['player']
    require(player['cell'] == SANCTUARY and count(player, 0x918FF) == 1 and not count(player, 0x22BA8),
            'Expected Listener in Sanctuary with enchanted blade')
    require((form(0x9C7C) in state['spoken_dialogue_infos']) == finished, 'Unexpected Arquen guidance')


def wait(pattern):
    return dict(type='wait_log', pattern=pattern, timeout_seconds=150, abort_on_failure=True)


def manifest(name):
    scenario = json.loads((DATA / 'oblivion_isles_save_roundtrip.json').read_text())
    scenario['name'] = 'Campaign checkpoint ' + name
    scenario['environment']['OPENMW_M15_RUN_ID'] = name
    scenario['environment'].update(XDG_CONFIG_HOME='{output}/xdg-config', XDG_DATA_HOME='{output}/xdg-data',
                                   XDG_CACHE_HOME='{output}/cache')
    files = {f['path']: f for f in scenario['files']}
    cfg = files['config/openmw.cfg']
    cfg['content'] += (ROOT / 'docs/oblivion/main-quest-goty-archives.cfg').read_text() + '\n'
    # Preserve the content names in the save with inert, self-contained observers.
    observers = {
        'bruma.omwscripts': 'PLAYER: scripts/bruma_player.lua\nMENU: scripts/bruma_menu.lua\n',
        'tutorial-passage-observer.omwscripts': 'PLAYER: scripts/tutorial_passage_observer.lua\n',
    }
    for script in ('bruma_player', 'bruma_menu', 'tutorial_passage_observer'):
        observers[f'scripts/{script}.lua'] = 'return {{engineHandlers={{}}}}\n'
    for path, content in observers.items():
        scenario['files'].append(dict(path='observer/' + path, content=content))
    # Explicit archives replace discovery. The expanded Oblivion.esm also selects
    # dialogue from the Isles archives on base-game routes such as Sheogorath.
    cfg['content'] += 'fallback-archive=DLCShiveringIsles - Sounds.bsa\nfallback-archive=DLCShiveringIsles - Voices.bsa\n'
    if name.startswith('isles-'):
        return scenario
    cfg['content'] = cfg['content'].replace('content=DLCShiveringIsles.esp\n', '')
    scenario['expected_log'].remove('Loading cell SETamrielGate')
    scenario['width'], scenario['height'] = 1280, 720
    settings = files['config/settings.cfg']
    settings['content'] = settings['content'].replace('896', '1280').replace('504', '720')
    if name == 'brotherhood':
        settings['content'] += '[Game]\ndifficulty = -100\n'
    cfg['content'] += 'content=campaign.omwscripts\n'
    scenario['files'].append(dict(path='observer/campaign.omwscripts', content='PLAYER: scripts/route.lua\n'))
    for dest, src in [('route', 'route'), ('campaign_steps', name)]:
        lua = (DATA / 'campaign' / (src + '.lua')).read_text()
        scenario['files'].append(dict(path=f'observer/scripts/{dest}.lua', content=lua.replace('{', '{{').replace('}', '}}')))
    actions = [wait('Campaign route complete')]
    if name == 'brotherhood':
        actions += [wait('Native dialogue menu: actor=content:oblivion.esm:003987 info=content:oblivion.esm:009c7c'),
                    dict(type='sleep', seconds=1), dict(type='screenshot', name='guidance.png'),
                    dict(type='mouse_move_absolute', x=988, y=655), dict(type='mouse_click', button=1)]
    actions += [dict(type='sleep', seconds=2), dict(type='screenshot', name='result.png')]
    # Dialogue can pause the game before the observer has counted 60 active frames.
    scenario["actions"][:2] = actions + [scenario["actions"][0]]
    return scenario


def run(name, seed, out, build, data):
    out.mkdir(parents=True)
    path = out / 'route.json'
    path.write_text(json.dumps(manifest(name), indent=2))
    variables = dict(openmw=str(build / 'openmw'), resources=str(build / 'resources'),
                     oblivion_data=str(data), observer_data=str(out / 'observer'), input_save=str(seed))
    result = run_scenario(path, out, variables)
    if not result['passed']:
        raise ValueError(f"See {out / 'scenario.json'}")
    check = {'main': check_main, 'brotherhood': check_brotherhood}.get(name)
    if check:
        verify(out, seed, partial(check, finished=True), check_input=partial(check, finished=False))
    else:
        verify(out, seed, check_ending)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--data', type=Path, default=Path.home() / '.local/share/Steam/steamapps/common/Oblivion/Data')
    parser.add_argument('--case', choices=SEEDS, action='append')
    parser.add_argument('--seed-dir', type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error('Save checks require Python assertions')
    if os.environ.get('OPENMW_OBSCRIPT_EVENTS'):
        parser.error('Unset OPENMW_OBSCRIPT_EVENTS before running campaigns')
    out = args.output.resolve()
    out.mkdir(parents=True)
    report = {}
    for name in args.case or SEEDS:
        seed = (args.seed_dir / (name + '.omwsave') if args.seed_dir else args.build / SEEDS[name]).resolve()
        print(name, seed, flush=True)
        try:
            if not seed.is_file():
                raise FileNotFoundError(seed)
            run(name, seed, out / name, args.build.resolve(), args.data.resolve())
            report[name] = dict(passed=True)
        except Exception as error:
            report[name] = dict(passed=False, error=repr(error))
        print(name, report[name], flush=True)
        (out / 'results.json').write_text(json.dumps(report, indent=2))
    return int(not all(case['passed'] for case in report.values()))


if __name__ == '__main__':
    sys.exit(main())
