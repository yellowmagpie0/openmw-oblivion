"""Isolated rendered campaigns with chained saves and runtime evidence."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile
import time
import traceback

from verify_isles_roundtrip import digest
from run_oblivion_campaigns import ROOT, DATA, manifest
from oblivion_compat import expand_value

DRIVER = DATA / 'brotherhood'
FORM = 'content:oblivion.esm:'


def write(path, line):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(line + '\n')
    tmp.replace(path)


def setup(out, data, build, difficulty=-100):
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
                       f'framerate limit = 30\nvsync = false\n[Game]\ndifficulty = {difficulty}\n'
                       '[Models]\nload unsupported nif files = true\n')
        path.write_text(content)
    for name in ('menu', 'player'):
        (out / f'observer/scripts/bruma_{name}.lua').write_bytes((DRIVER / f'{name}.lua').read_bytes())
    for name in ('course', 'save'):
        (out / f'observer/{name}.txt').touch()


class RetryableAction(RuntimeError):
    """A player action can be attempted again from the verified input."""


class Game:
    def __init__(self, out, process):
        self.out = out
        self.process = process
        self.log = out / 'process.log'
        self.serial = 0
        self.protected_actor = None
        self.checked_until = 0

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
            # Failures can occur between actions, including while a menu is
            # closing. Only success must come after this action's byte offset.
            start = min(self.checked_until, pos)
            with self.log.open('rb') as stream:
                stream.seek(start)
                data = stream.read()
            lines = data.decode(errors='replace')
            failure = re.search(r'Failed to load saved game|onFrame failed|native death callback: .*actor=dynamic:player', lines)
            if failure:
                if failure.group().startswith('native death callback:'):
                    raise RetryableAction(failure.group())
                raise RuntimeError(failure.group())
            if self.protected_actor and re.search(r'native death callback: .*actor='
                    + re.escape(self.protected_actor) + ' ', lines):
                raise RetryableAction(f'Lost companion {self.protected_actor}')
            # Recheck any partial line on the next poll.
            self.checked_until = start + data.rfind(b'\n') + 1
            if start < pos:
                lines = data[pos - start:].decode(errors='replace')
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
        window = subprocess.check_output(['xdotool', 'search', '--onlyvisible', '--name', 'OpenMW'], text=True, timeout=10).splitlines()[-1]
        subprocess.run(['import', '-window', window, self.out / (name + '.png')], check=True, timeout=15)

    def move(self, command, timeout=18, *, interrupt=None):
        self.serial += 1
        line = f'{self.serial} {command}'
        pos = self.mark()
        print(line, flush=True)
        request = self.out / 'observer/course.txt'
        write(request, line)
        pattern = r'Course (arrived|unavailable) ' + re.escape(line) + r'(?=\s|$)'
        if interrupt:
            pattern += '|' + interrupt.pattern
        event = self.wait(pos, pattern, timeout)
        if event[1] is None:
            if event.group().startswith('Native dialogue menu:'):
                # Player Lua pauses until the forced conversation closes.
                self.serial += 1
                write(self.out / 'observer/course.txt', f'{self.serial} idle')
            else:
                self.move('idle')
            return pos
        # Player Lua forgets its latest acknowledgement on load.
        write(request, '')
        if event[1] != 'arrived':
            raise RetryableAction(line)
        return pos

    def walk(self, points):
        for coords in points:
            self.move('step ' + ' '.join(map(str, coords)))

    def rest(self, hours, *, optional=False):
        pos = self.mark()
        self.key('t')
        flags = int(self.wait(pos, r'native wait eligibility: flags=(\d+)')[1])
        if optional and flags & 4:  # Rest_EnemiesAreNearby prevents the wait menu opening.
            return
        time.sleep(.55)
        if hours > 1:
            self.x('key', '--repeat', hours - 1, '--delay', 120, 'Up')
        self.click(662, 408)
        self.wait(pos, f'completed={hours} total={hours}\\b', 150)
        time.sleep(1)

    def save(self, name):
        pos = self.mark()
        request = self.out / 'observer/save.txt'
        write(request, name)
        try:
            result = self.wait(pos, rf"'{re.escape(name)}' is saved in |Failed to save game: [^\n]+", 60)
            if result[0].startswith('Failed to save game:'):
                raise RuntimeError(result[0])
        finally:
            # The menu script starts fresh after an in-game load. Clear the
            # request so loading another slot cannot overwrite this save.
            write(request, '')
        print('Saved', name, flush=True)

    def kill(self, ref, height, attempts=16, *, reach=None, counter=False):
        pos = self.mark()
        death = f'actor={FORM}{ref} killer=dynamic:player'
        for attempt in range(attempts):
            if death in self.since(pos):
                return
            if attempt == 1 and 'melee selection: actor=dynamic:player' not in self.since(pos):
                # Being staggered also prevents an attack. Keep the dagger out in that case.
                stance = self.move('stance')
                if self.wait(stance, r'Course drawn (true|false)')[1] == 'false':
                    self.key('f')
                    time.sleep(1)
            distance = reach or (125 if ref in ('003461', '025001') else 96)
            if reach and attempt >= 2:
                distance = min(distance, 82)
            command = f'focus {ref} {height} {distance}'
            if counter:
                # A rock can stop us just short of the preferred distance
                # while the opponent is already landing blows.
                hit = re.compile('melee hit committed: actor=' + FORM + ref + ' .*victim=dynamic:player')
                start = self.move(command, interrupt=hit)
                if hit.search(self.since(start)):
                    self.move(f'aim {ref} {height}')
            else:
                self.move(command)
            if ref == '031002' and attempt == 0:
                time.sleep(.35)
                self.shot('sibylla')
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


def snapshot_bytes(path):
    if path.exists():
        return path.read_bytes()
    with gzip.open(path.with_suffix('.json.gz'), 'rb') as stream:
        return stream.read()


def compress_snapshots(directory):
    # The game has exited and verification has finished. Leave the original
    # in place until the on-disk archive round-trips byte for byte.
    for path in sorted(directory.glob('live-*.json')):
        if not re.fullmatch(r'live-\d+-\d+\.json', path.name) or path.is_symlink():
            continue
        archive = path.with_suffix('.json.gz')
        data = path.read_bytes()
        with gzip.open(archive, 'xb', compresslevel=1) as stream:
            stream.write(data)
        with gzip.open(archive, 'rb') as stream:
            if stream.read() != data:
                raise ValueError(f'Snapshot compression failed for {path}')
        path.unlink()


def verified_states(out, seed, names):
    """Yield input and saves only after checking sequence, hashes and live snapshots."""
    from verify_noon_inscription import load_save, require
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
        live = snapshot_bytes(out / e['live'])
        require(e['save_sha256'] == digest(path) and e['live_sha256'] == hashlib.sha256(live).hexdigest(),
                'Evidence hash mismatch')
        state = load_save(path)
        if e in saves:
            require(state == json.loads(live), 'Disk and runtime states disagree')
        del live
        yield path, state, e in saves
        del state


def play(out, seed, build, action, campaign):
    env = dict(os.environ, OPENMW_LOGLEVEL='VERBOSE', OPENMW_M15_EVENTS=str(out / 'events.jsonl'), OPENMW_M15_EPOCH='1',
               OPENMW_M15_RUN_ID=campaign, OPENMW_SUPPRESS_ERROR_DIALOG='1',
               SDL_VIDEODRIVER='x11', ALSOFT_DRIVERS='null', XDG_DATA_HOME=str(out / 'data'),
               XDG_CONFIG_HOME=str(out / 'config'), XDG_CACHE_HOME=str(out / 'cache'))
    with (out / 'process.log').open('wb') as log:
        process = subprocess.Popen([build / 'openmw', '--replace=config', '--config', out / 'config',
                                    '--game-profile=oblivion', '--no-grab', '--load-savegame', seed],
                                   cwd=build, env=env, stdout=log, stderr=subprocess.STDOUT)
        g = Game(out, process)
        try:
            action(g)
        except Exception as error:
            traceback.print_exc()
            # The diagnostic must not replace the chapter failure or its retry policy.
            try:
                g.shot('failure')
            except (subprocess.SubprocessError, OSError, IndexError):
                traceback.print_exc()
            if isinstance(error, (RetryableAction, TimeoutError)) and process.poll() is None:
                write(out / 'retryable.txt', str(error))
            raise
        finally:
            write(out / 'observer/save.txt', 'quit')
            try:
                process.wait(15)
            except subprocess.TimeoutExpired:
                # A modal prompt (including player death) can pause Lua quit polling.
                # Only preserve a retry that the driver already requested before cleanup.
                process.kill()
                process.wait()
                if process.returncode != -signal.SIGKILL:
                    (out / 'retryable.txt').unlink(missing_ok=True)
            else:
                if process.returncode:
                    (out / 'retryable.txt').unlink(missing_ok=True)
        if process.returncode:
            raise RuntimeError(f'Engine exit {process.returncode}')
    write(out / 'finished.txt', 'completed')


def continuation(directory, chapters):
    info = json.loads((directory / 'verified.json').read_text())
    chapter = info['chapter']
    seed = (directory / info['save']).resolve(strict=True)
    if (not seed.is_relative_to(directory / 'userdata')
            or seed.stem != chapters[chapter][1][-1] or digest(seed) != info['sha256']):
        raise ValueError('Resume save has changed since verification')
    return list(chapters).index(chapter) + 1, seed


def run_course(script, description, campaign, title, chapters, verify_run, default_seed, difficulty, *, difficulty_overrides=None,
               timeout_overrides=None, subtitle_chapters=()):
    p = argparse.ArgumentParser(description=description)
    outputs = p.add_mutually_exclusive_group(required=True)
    outputs.add_argument('--output', type=Path)
    outputs.add_argument('--output-parent', type=Path, help='Create a unique job directory here')
    p.add_argument('--seed', type=Path, default=default_seed)
    p.add_argument('--build', type=Path, default=ROOT / 'build')
    p.add_argument('--data', type=Path, default=Path.home() / '.local/share/Steam/steamapps/common/Oblivion/Data')
    p.add_argument('--through', choices=chapters, default=list(chapters)[-1])
    p.add_argument('--resume', type=Path, help='Directory of the preceding verified chapter')
    p.add_argument('--retries', type=int, default=0, help='Extra attempts per stalled action or death')
    p.add_argument('--rewinds', type=int, default=os.getenv('OPENMW_CAMPAIGN_REWINDS', '0'),
                   help='Maximum times to replay the preceding chapter after exhausting action retries')
    p.add_argument('--compress-live', action='store_true',
                   default=os.getenv('OPENMW_CAMPAIGN_COMPRESS_LIVE') == '1',
                   help='Gzip live JSON snapshots after each verified chapter')
    p.add_argument('--chapter-timeout', type=int, help='Override the wall time limit per game in seconds')
    p.add_argument('--inside', action='store_true', help=argparse.SUPPRESS)
    args = p.parse_args()
    build = args.build.resolve()
    seed = args.seed.resolve()
    if args.retries < 0 or args.rewinds < 0 or (args.chapter_timeout is not None and args.chapter_timeout < 1):
        p.error('Retries and rewinds must be nonnegative and the chapter timeout must be positive')
    if os.getenv('OPENMW_OBSCRIPT_EVENTS'):
        p.error('Unset OPENMW_OBSCRIPT_EVENTS')
    if args.inside:
        if not args.output:
            p.error('The internal game process needs an existing output directory')
        if args.through in subtitle_chapters:
            with (args.output / 'config/settings.cfg').open('a') as settings:
                settings.write('[GUI]\nsubtitles = true\n')
        return play(args.output.resolve(), seed, build, chapters[args.through][0], campaign)
    if args.output_parent:
        parent = args.output_parent.resolve()
        parent.mkdir(parents=True, exist_ok=True)
        out = Path(tempfile.mkdtemp(prefix=campaign + '-', dir=parent))
    else:
        out = args.output.resolve()
        out.mkdir(parents=True)
    print(f'Campaign output {out}', flush=True)
    steps = list(chapters)
    start = 0
    if args.resume:
        start, seed = continuation(args.resume.resolve(), chapters)
    seed = seed.resolve(strict=True)
    if start > steps.index(args.through):
        p.error('Already past requested chapter')
    selected = {name: chapters[name][1] for name in steps[start:steps.index(args.through) + 1]}

    def attempt(directory, checkpoint, chapter):
        level = (difficulty_overrides or {}).get(chapter, difficulty)
        timeout = args.chapter_timeout or (timeout_overrides or {}).get(chapter, 1800)
        result = run_chapter(directory, checkpoint, build, args.data.resolve(), chapter,
                             script, selected[chapter], verify_run, level, timeout)
        if args.compress_live:
            compress_snapshots(directory)
        return result

    run_selection(out, seed, selected, attempt, args.retries, title, rewinds=args.rewinds)


def run_selection(out, seed, selected, attempt, retries, title, *, rewinds=0):
    from oblivion_campaign_report import publish
    source = seed
    chapters = list(selected)
    checkpoints = [(seed, digest(seed))]
    replayed = set()
    attempts = dict.fromkeys(chapters, 0)
    progress = dict(passed=False, status='running', completed=[], failures=[])
    try:
        while len(progress['completed']) < len(chapters):
            chapter = chapters[len(progress['completed'])]
            seed, previous = checkpoints[-1]
            for retry in range(retries + 1):
                attempts[chapter] += 1
                number = attempts[chapter]
                progress.update(chapter=chapter, attempt=number, input_sha256=previous)
                write(out / 'progress.json', json.dumps(progress))
                if digest(seed) != previous:
                    raise ValueError(f'Input changed before {chapter}')
                directory = out / chapter
                print(f'{chapter} attempt {number}', flush=True)
                try:
                    result = attempt(directory, seed, chapter)
                except RetryableAction as error:
                    failed = out / 'failed' / chapter / str(number)
                    failed.parent.mkdir(parents=True, exist_ok=True)
                    directory.rename(failed)
                    failure = dict(chapter=chapter, attempt=number, reason=str(error),
                                   evidence=str(failed.relative_to(out)))
                    progress['failures'].append(failure)
                    if retry < retries:
                        continue
                    # A nearby actor may be stuck in the same place on every
                    # reload. Re-earn the preceding save once for this stall.
                    if not progress['completed'] or chapter in replayed or len(replayed) >= rewinds:
                        raise
                    if digest(seed) != previous:
                        raise ValueError(f'Input changed before replaying {chapter}')
                    prior = progress['completed'][-1]
                    archive = failed / 'superseded' / prior
                    archive.parent.mkdir()
                    (out / prior).rename(archive)
                    failure.update(replay=prior, superseded=str(archive.relative_to(out)), input_sha256=previous)
                    replayed.add(chapter)
                    checkpoints.pop()
                    progress['completed'].pop()
                    print(f'Replaying {prior} after {chapter} stalled', flush=True)
                    break
                info = json.loads((directory / 'verified.json').read_text())
                if info['input_sha256'] != previous or digest(result) != info['sha256']:
                    raise ValueError(f'Broken checkpoint at {chapter}')
                checkpoints.append((result, info['sha256']))
                progress['completed'].append(chapter)
                break
        publish(out, selected, source, title=title, failures=progress['failures'])
    except Exception as error:
        progress.update(status='failed', error=str(error))
        write(out / 'results.json', json.dumps(progress, indent=2))
        raise
    else:
        progress.update(status='passed', passed=True)
    finally:
        write(out / 'progress.json', json.dumps(progress))


def run_chapter(out, seed, build, data, chapter, script, names, verify_run, difficulty, timeout):
    out.mkdir()
    setup(out, data, build, difficulty)
    with (out / 'display.log').open('wb') as log:
        command = ['gamescope', '--backend', 'headless', '-W', '1280', '-H', '720', '-w', '1280',
                        '-h', '720', '-r', '30', '--', sys.executable, Path(script).resolve(), '--output', out, '--build', build,
                        '--seed', seed, '--through', chapter, '--inside']
        with subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True) as display:
            try:
                status = display.wait(timeout)
            except BaseException:
                os.killpg(display.pid, signal.SIGKILL)
                raise
    if (out / 'retryable.txt').exists():
        raise RetryableAction((out / 'retryable.txt').read_text().strip())
    if status or not (out / 'finished.txt').exists():
        raise RuntimeError(f'See {out}/display.log')
    result = verify_run(out, seed, names)
    write(out / 'verified.json', json.dumps(dict(chapter=chapter, difficulty=difficulty, input_sha256=digest(seed),
          save=str(result.relative_to(out)), sha256=digest(result))))
    return result
