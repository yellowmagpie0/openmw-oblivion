"""Unattended, player-controlled Brotherhood course on an isolated Linux display."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import traceback

from run_oblivion_campaigns import ROOT, DATA, manifest
from oblivion_compat import expand_value

DRIVER = DATA / 'brotherhood'
FORM = 'content:oblivion.esm:'


def write(path, line):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(line + '\n')
    tmp.replace(path)


def setup(out, data, build):
    variables = dict(resources=str(build / 'resources'), output=str(out), oblivion_data=str(data),
                     observer_data=str(out / 'observer'))
    for item in expand_value(manifest('brotherhood')['files'], variables):
        path = out / item['path']
        if path.name not in ('openmw.cfg', 'settings.cfg', 'bruma.omwscripts',
                             'tutorial-passage-observer.omwscripts', 'tutorial_passage_observer.lua'):
            continue
        path.parent.mkdir(exist_ok=True, parents=True)
        content = item['content'].replace('content=campaign.omwscripts\n', '').replace('content=roundtrip.omwscripts\n', '')
        if path.name == 'settings.cfg':
            content = ('[Video]\nresolution x = 1280\nresolution y = 720\nfullscreen = false\n'
                       'framerate limit = 30\nvsync = false\n[Game]\ndifficulty = -100\n'
                       '[Models]\nload unsupported nif files = true\n')
        path.write_text(content)
    for name in ('menu', 'player'):
        (out / f'observer/scripts/bruma_{name}.lua').write_bytes((DRIVER / f'{name}.lua').read_bytes())
    for name in ('course', 'save'):
        (out / f'observer/{name}.txt').touch()


class Game:
    def __init__(self, out, process):
        self.out = out
        self.process = process
        self.log = out / 'process.log'
        self.serial = 0

    def mark(self):
        return self.log.stat().st_size

    def since(self, pos):
        with self.log.open('rb') as f:
            f.seek(pos)
            return f.read().decode(errors='replace')

    def wait(self, pos, pattern, timeout=30):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if self.process.poll() is not None:
                raise RuntimeError(f'Game exited during {pattern}')
            lines = self.since(pos)
            failure = re.search(r'Failed to load saved game|onFrame failed|native death callback: .*actor=dynamic:player', lines)
            if failure:
                raise RuntimeError(failure.group())
            found = re.search(pattern, lines)
            if found:
                return found
            time.sleep(.15)
        raise TimeoutError(pattern)

    def x(self, *args):
        subprocess.run(['xdotool', *map(str, args)], check=True, timeout=20)

    def key(self, key):
        self.x('keydown', key, 'sleep', '.18', 'keyup', key)
        time.sleep(.25)

    def click(self, x, y):
        self.x('mousemove', x, y, 'sleep', '.12', 'click', 1)
        time.sleep(.35)

    def shot(self, name):
        window = subprocess.check_output(['xdotool', 'search', '--onlyvisible', '--name', 'OpenMW'], text=True).splitlines()[-1]
        subprocess.run(['import', '-window', window, self.out / (name + '.png')], check=True, timeout=15)

    def move(self, command, timeout=18):
        self.serial += 1
        line = f'{self.serial} {command}'
        pos = self.mark()
        print(line, flush=True)
        write(self.out / 'observer/course.txt', line)
        event = self.wait(pos, r'Course (arrived|unavailable) ' + re.escape(line) + r'(?=\s|$)', timeout)
        if event[1] != 'arrived':
            raise RuntimeError(line)
        return pos

    def walk(self, points):
        for coords in points:
            self.move('step ' + ' '.join(map(str, coords)))

    def rest(self, hours):
        pos = self.mark()
        self.key('t')
        self.wait(pos, 'native wait eligibility')
        time.sleep(.55)
        if hours > 1:
            self.x('mousemove', 759, 379, 'click', '--repeat', hours - 1, '--delay', 120, 1)
        self.click(662, 408)
        self.wait(pos, f'completed={hours} total={hours}\\b', 150)
        time.sleep(1)

    def save(self, name):
        pos = self.mark()
        write(self.out / 'observer/save.txt', name)
        self.wait(pos, 'Course saved ' + name, 60)
        print('Saved', name, flush=True)

    def kill(self, ref, height, attempts=16):
        pos = self.mark()
        death = f'actor={FORM}{ref} killer=dynamic:player'
        for attempt in range(attempts):
            if death in self.since(pos):
                return
            if attempt == 1 and 'melee selection: actor=dynamic:player' not in self.since(pos):
                self.key('f')
                time.sleep(1)
            self.move(f'focus {ref} {height} ' + ('125' if ref == '003461' else '96'))
            self.x('mousedown', 1, 'sleep', '.62', 'mouseup', 1, 'sleep', '.65')
        self.wait(pos, death, 3)

    def dialogue(self, pos, info):
        self.wait(pos, 'Native dialogue menu: .*info=' + FORM + info, 60)
        time.sleep(.55)

    def bed(self, ref, info):
        pos = self.move('use ' + ref)
        self.wait(pos, 'native bed rest: .*opened=true')
        time.sleep(.7)
        self.key('Return')
        event = self.wait(pos, r'Native dialogue menu: |Playing "music/special/success.mp3"', 45)
        if event.group().startswith('Playing'):
            time.sleep(1)
            self.shot('level-' + ref)
            for x, y in ((506, 458), (702, 458), (702, 479), (825, 551)):
                self.click(x, y)
        self.dialogue(pos, info)


def recruit(g):
    g.wait(0, 'Course player BrumaMagesGuildBasement', 180)
    time.sleep(1)
    g.rest(21)
    g.walk([(166,239,-128), (164,78,-128), (166,-21,-128), (14,-13,-128),
            (-296,-11,-128), (-458,-8,-128), (-443,-84,-128)])
    pos = g.move('use 04d4a7')
    g.wait(pos, 'result=animated ref=' + FORM + '04d4a7')
    time.sleep(2)
    g.walk([(-439,-283,-128)])
    g.move('sneak')
    g.key('f')
    time.sleep(.8)
    g.move('focus 003461 42 133')
    g.shot('selena')
    g.kill('003461', 42)
    g.move('stand')
    g.key('f')
    time.sleep(2)
    g.save('Observed')
    g.walk([(-439,-283,-128), (-268,-594,-128), (-275,-620,-128)])
    g.bed('04fa41', '022502')
    g.shot('visitor')
    for choice, info in zip('331', ('022ba1', '022ba4', '022ba5')):
        pos = g.mark()
        g.key(choice)
        g.dialogue(pos, info)
    g.click(988,655)
    g.save('Knife')


def verify_run(out, seed, names):
    """Only accept saves newly earned in this process, in order."""
    from verify_isles_roundtrip import digest
    from verify_noon_inscription import load_save, require, form, count
    from verify_dark_recruitment import verify as recruited
    events = [json.loads(line) for line in (out / 'events.jsonl').read_text().splitlines()]
    loads = [e for e in events if e['event'] == 'load-complete']
    require(len(loads) == 1 and loads[0]['save_sha256'] == digest(seed), 'Incorrect source or extra load')
    saves = [e for e in events if e['event'] == 'save-complete' and Path(e['save']).stem != 'Autosave']
    require([Path(e['save']).stem for e in saves] == names, 'Unexpected checkpoints')
    previous = -1
    for e in loads + saves:
        path = Path(e['save'])
        require(e['pid'] == loads[0]['pid'] and e['tick'] > previous and e['result'] == 'committed',
                'Invalid event sequence')
        previous = e['tick']
        if e in saves:
            require(path.resolve().is_relative_to(out / 'userdata'), 'Unexpected save location')
        live = out / e['live']
        require(e['save_sha256'] == digest(path) and e['live_sha256'] == digest(live), 'Evidence hash mismatch')
        state = load_save(path)
        if e in saves:
            require(state == json.loads(live.read_text()), 'Disk and runtime states disagree')
        if e in loads and names[0] == 'Observed':
            recruited(state, False)
        elif path.stem == 'Observed':
            recruited(state, True)
        elif path.stem == 'Knife':
            knife = next(q for q in state['quests'] if q['quest'] == form(0x224EB))
            require(knife['running'] and knife['stage'] == 10 and count(state['player'], 0x22BA8) == 1,
                    'Missing contract or Blade of Woe')
        print('Verified', path.name, flush=True)
        del state
    return Path(saves[-1]['save'])


def play(out, seed, build):
    env = dict(os.environ, OPENMW_M15_EVENTS=str(out / 'events.jsonl'), OPENMW_M15_EPOCH='1',
               OPENMW_M15_RUN_ID='brotherhood', OPENMW_SUPPRESS_ERROR_DIALOG='1',
               SDL_VIDEODRIVER='x11', ALSOFT_DRIVERS='null', XDG_DATA_HOME=str(out / 'data'),
               XDG_CONFIG_HOME=str(out / 'config'), XDG_CACHE_HOME=str(out / 'cache'))
    with (out / 'process.log').open('wb') as log:
        process = subprocess.Popen([build / 'openmw', '--replace=config', '--config', out / 'config',
                                    '--game-profile=oblivion', '--no-grab', '--load-savegame', seed],
                                   cwd=build, env=env, stdout=log, stderr=subprocess.STDOUT)
        g = Game(out, process)
        try:
            recruit(g)
        except Exception:
            traceback.print_exc()
            g.shot('failure')
            raise
        finally:
            write(out / 'observer/save.txt', 'quit')
            try:
                process.wait(15)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        if process.returncode:
            raise RuntimeError(f'Engine exit {process.returncode}')
    write(out / 'finished.txt', 'completed')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--seed', type=Path, default=ROOT / 'build/db-dec17/Start.omwsave')
    p.add_argument('--build', type=Path, default=ROOT / 'build')
    p.add_argument('--data', type=Path, default=Path.home() / '.local/share/Steam/steamapps/common/Oblivion/Data')
    p.add_argument('--inside', action='store_true', help=argparse.SUPPRESS)
    args = p.parse_args()
    out, seed, build = args.output.resolve(), args.seed.resolve(strict=True), args.build.resolve()
    if os.getenv('OPENMW_OBSCRIPT_EVENTS'):
        p.error('Unset OPENMW_OBSCRIPT_EVENTS')
    if args.inside:
        return play(out, seed, build)
    out.mkdir(parents=True)
    setup(out, args.data.resolve(), build)
    with (out / 'display.log').open('wb') as log:
        subprocess.run(['gamescope', '--backend', 'headless', '-W', '1280', '-H', '720', '-w', '1280',
                        '-h', '720', '-r', '30', '--', sys.executable, Path(__file__).resolve(), *sys.argv[1:], '--inside'],
                       stdout=log, stderr=subprocess.STDOUT, check=True)
    if not (out / 'finished.txt').exists():
        raise RuntimeError(f'See {out}/display.log')
    verify_run(out, seed, ['Observed', 'Knife'])


if __name__ == '__main__':
    main()
