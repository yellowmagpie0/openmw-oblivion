"""Check a Niben Bay ending across one or more independent game processes."""

import argparse
import hashlib
import json
from pathlib import Path

from tes4_runtime_state import _save_records, load_save


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_tracking(path, expected):
    data = path.read_bytes()
    records = [subs for _, _, tag, subs in _save_records(data) if tag == b'TQST']
    assert len(records) == 1, f'{path} contains {len(records)} tracked quest records'
    [(name, start, end)] = records[0]
    assert name == b'ID__' and data[start + 8:end] == expected.encode('ascii'), path


def check_ending(state):
    prefix = 'content:oblivion.esm:'
    assert state['player']['cell'] == prefix + '006622'
    quests = {quest['quest']: quest for quest in state['quests']}
    order = quests[prefix + '015641']
    assert order['stage'] == 255 and not order['running']
    assert {100, 195, 200, 255} <= set(order['completed_stages'])
    assert quests[prefix + '03b819']['stage'] == 6
    for spell in ('04bd29', '05dd22'):
        assert state['player_spell_overrides'][prefix + spell]
    staff = prefix + '04fd09'
    assert sum(item['count'] for item in state['player']['inventory'] if item['base'] == staff) == 1


def verify(run, expected_input):
    report = json.loads((run / 'scenario.json').read_text())
    assert report['passed'] and report['actions_complete'] and report['exit_code'] == 0
    events = [json.loads(line) for line in (run / 'events.jsonl').read_text().splitlines()]
    loaded, saved = [row for row in events if row['event'] in ('load-complete', 'save-complete')]
    assert loaded['event'] == 'load-complete' and saved['event'] == 'save-complete'
    assert saved['tick'] > loaded['tick']
    assert loaded['pid'] == saved['pid'] == events[0]['pid']
    assert loaded['save_sha256'] == digest(expected_input)
    for event in (loaded, saved):
        assert event['result'] == 'committed'
        path = Path(event['save'])
        live_path = run / event['live']
        assert digest(path) == event['save_sha256'] and digest(live_path) == event['live_sha256']
        live = json.loads(live_path.read_text())
        disk = load_save(path)
        check_ending(live)
        check_ending(disk)
        if event is saved:
            assert path.resolve().is_relative_to((run / 'userdata').resolve())
            assert disk == live, 'Saved snapshot differs from authoritative runtime state'
    return saved['pid'], Path(saved['save'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tracked-quest', help='Require this FormKey in every output save, including cold restarts')
    parser.add_argument('initial', type=Path)
    parser.add_argument('runs', type=Path, nargs='+')
    args = parser.parse_args()
    previous = args.initial
    processes = set()
    for run in args.runs:
        pid, previous = verify(run, previous)
        assert pid not in processes, 'Expected a fresh game process'
        if args.tracked_quest:
            check_tracking(previous, args.tracked_quest)
        processes.add(pid)
        print(run, pid, digest(previous))


if __name__ == '__main__':
    main()
