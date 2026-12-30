#!/usr/bin/env python3
"""Join installed menu names to M19 states and optionally recheck the private pc68 sweep."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re

from oblivion_coverage import DOCS, ROOT, compat
from oblivion_features import report
from oblivion_script_coverage import LOCK, compile_corpus, current
import oblivion_ui_coverage as ui

PLAN = DOCS / 'M19-UI-COMPLETION-PLAN.md'
UI = ROOT / 'games/oblivion/ui'
GUI = ROOT / 'apps/openmw/mwgui'
SIZES = {'wide': '1280x720', 'standard': '960x720', 'scaled': '1024x640'}
PC68 = '94a0398bf1f050edb440f414e81b603f806cecee90df8d6edf91fe62d8a4f601'
EVIDENCE = 'M19-UI-EVIDENCE.md#frozen-m19-integration'


def checklist(text):
    section = text.split('## Layout and interaction checklist')[1].split('### Playstyle')[0]
    result = {}
    for line in section.splitlines():
        if not line.startswith('| `'):
            continue
        layout, examples, files, checks = [s.strip() for s in line.split('|')[1:-1]]
        layout = layout.strip('`')
        if layout in result:
            raise ValueError(f'duplicate layout {layout}')
        result[layout] = (re.findall('`([^`]+)`', examples), re.findall('`([^`]+)`', files), checks)
    return result


def action_counts(visit, path):
    if not visit['passed'] or not visit['actions_complete'] or not visit['actions']:
        raise ValueError(f'incomplete visit {path}')
    actions, captures, devices = Counter(), {}, set()
    for action in visit['actions']:
        if not action['passed']:
            raise ValueError(f'failed action in {path}')
        kind = action['type']
        actions[kind] += 1
        if kind.startswith(('key', 'mouse_', 'gamepad_')) or kind == 'type':
            devices.add('mouse' if kind.startswith('mouse_') else 'controller' if kind.startswith('gamepad_') else 'keyboard')
        if kind == 'screenshot':
            image = action['image_inspection']
            name = Path(image['path']).name
            if not image['passed'] or not (path / name).is_file() or name in captures:
                raise ValueError(f'unverified screenshot in {path}')
            captures[name] = '+'.join(sorted(devices)) or 'none'
            devices.clear()
    return actions, captures


def capture_inventory(root, inputs):
    """Keep all driver labels, without equating a screenshot with a verified layout or a distinct state."""
    groups = defaultdict(dict)
    for path, devices in inputs.items():
        content, size, route, filename = path.relative_to(root).parts
        groups[route + '/' + Path(filename).stem][content, size] = devices
    for name, profiles in sorted(groups.items()):
        yield dict(capture=name, visits=len(profiles),
                   base=' '.join(size for size in SIZES if ('replay1705', size) in profiles) or '-',
                   addons=' '.join(size for size in SIZES if ('dlc1705', size) in profiles) or '-',
                   preceding_inputs=' '.join(sorted(set(profiles.values()))), next='G7')


def visual_reference(root, entry):
    source = entry.get('retained_reference') or entry['reference']
    if not source:
        return 'none', '-', '-'
    if not (root / source).is_file():
        raise ValueError(f'missing PC reference {source}')
    return 'retained' if entry.get('retained_reference') else 'original', source, compat.sha256(root / source)


def review_archive(root, plugins, master, layouts):
    visits, logs, views, receipts, metadata = [], [], [], defaultdict(Counter), {}
    inputs = {}
    for name in ('replay1705', 'dlc1705'):
        path = root / name
        summary = json.loads((path / 'verification.json').read_text())
        audit = json.loads((root / f'{name}-audit.json').read_text())
        expected = {k.casefold(): 'sha256:' + v for k, v in plugins.items()
                    if name == 'dlc1705' or k == 'Oblivion.esm'}
        addons = sorted(plugins.keys() - {'Oblivion.esm'}) if name == 'dlc1705' else []
        if (not summary['passed'] or summary['executable'] != PC68 or summary['content'] != expected
                or summary['master'] != plugins['Oblivion.esm'] or sorted(summary['plugins']) != addons
                or not audit['passed'] or audit['master_sha256'] != master or set(audit['inventory']) != layouts):
            raise ValueError(f'{name}: profile, installed content or menu master differs from pc68')
        totals, coverage, seen = Counter(), defaultdict(set), set()
        for file, previous in sorted(audit['logs'].items()):
            profile, route, filename = Path(file).parts[-3:]
            folder = path / profile / route
            canvas = SIZES[profile]
            log = ui.scan(folder / filename)
            if log != previous or log['problems'] or (profile, route) in seen:
                raise ValueError(f'{folder}: duplicate visit, changed log or diagnostics')
            seen.add((profile, route))
            result = json.loads((folder / 'scenario.json').read_text())
            counts, captures = action_counts(result, folder)
            inputs.update({folder / image: devices for image, devices in captures.items()})
            totals.update(counts)
            visible = log['layouts'].get(canvas, {})
            for menu, receipt in visible.items():
                coverage[profile].add(menu)
                receipts[menu][name, profile] += 1
                logs.append(dict(content=name, profile=profile, route=route, layout=menu, **receipt))
            visits.append(dict(content=name, profile=profile, canvas=canvas, route=route, layouts=len(visible),
                               actions=counts.total(), screenshots=counts['screenshot'],
                               keyboard=sum(counts[k] for k in ('key', 'key_down', 'key_up', 'type')),
                               mouse=sum(v for k, v in counts.items() if k.startswith('mouse_')),
                               controller=sum(v for k, v in counts.items() if k.startswith('gamepad_')),
                               command=counts['command'], sha256=log['sha256'],
                               scenario_sha256=compat.sha256(folder / 'scenario.json'), next='G7'))
        routes = {route for _, route in seen}
        if (any(layouts - coverage[profile] for profile in SIZES) or len(seen) != len(routes) * len(SIZES)
                or any(any(summary['runs'][p]['reload_difference'].values()) for p in SIZES)):
            raise ValueError(f'{name}: incomplete sweep or changed reload comparison')
        metadata[name] = dict(plugins=summary['plugins'], routes=len(routes), visits=len(seen),
                              actions=totals.total(), action_types=totals, audit=compat.sha256(root / f'{name}-audit.json'),
                              verification=compat.sha256(path / 'verification.json'))
    for profile in SIZES:
        path = root / 'visual1705/replay1705' / profile
        for entry in json.loads((path / 'index.json').read_text()):
            if not (root / entry['target']).is_file() or not (path / entry['image']).is_file():
                raise ValueError(f'{profile}: missing indexed comparison file')
            example = entry['target'].split(f'/{profile}/', 1)[1].removesuffix('.png')
            original, reference, fingerprint = visual_reference(root, entry)
            views.append(dict(profile=profile, layout=entry['layout'], state=example,
                              original=original, source=reference, source_sha256=fingerprint,
                              target_sha256=compat.sha256(root / entry['target']), image=entry['image'], next='G7'))
    attempts = {}
    for run in ('escape1705', 'escape1712', 'escape1713'):
        check = json.loads((root / run / 'verification.json').read_text())
        if check['executable'] != PC68 or not check['with_sound']:
            raise ValueError(f'{run}: changed title course')
        attempts[run] = dict(passed=check['passed'], manifest=check['manifest'],
                             actions=[check[k]['actions'] for k in ('new', 'continue')] if check['passed'] else [])
    metadata.update(attempts=attempts, executable=PC68, visual=Counter(v['original'] for v in views))
    captures = list(capture_inventory(root, inputs))
    metadata['capture_multiplicity'] = Counter(c['visits'] for c in captures)
    return metadata, receipts, dict(visits=visits, receipts=logs, comparisons=views, captures=captures), inputs


def state_examples(layouts):
    # The visual index has two additional Message states absent from the checklist.
    return {(menu, example) for menu, (examples, _, _) in layouts.items() for example in examples} | {
        ('messagemenu', 'pockets/denied'), ('messagemenu', 'vampire/alternate')}


def run(data, bsatool, esmtool, uiwork, output):
    master = ui.read_master(data, bsatool)
    names = ui.inventory(master)
    layouts = checklist(PLAN.read_text())
    if layouts.keys() != names:
        raise ValueError(f'menu checklist mismatch {names ^ layouts.keys()}')
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    calls = Counter(c['argument_count'] for u in corpus['units'] if current(u, overrides)
                    for c in u['static_calls'] if c['name'] == 'messagebox')
    metadata.update(master=hashlib.sha256(master).hexdigest(), bsatool_sha256=compat.sha256(bsatool),
                    messagebox_arguments=calls, archive='unavailable', runtime_revision='d2a5d4bec9',
                    evidence_revision='be0d15fb0a', checklist_examples=sum(len(r[0]) for r in layouts.values()))
    pairs = state_examples(layouts)
    receipts, tables, reviewed = defaultdict(Counter), {}, defaultdict(dict)
    if uiwork:
        archive, receipts, tables, inputs = review_archive(uiwork, metadata['plugins'], metadata['master'], names)
        metadata['archive'] = archive
        samples = {example for _, example in pairs}
        for capture in tables['captures']:
            capture['in_sample'] = capture['capture'] in samples
        for view in tables['comparisons']:
            pair = (view['layout'], view['state'])
            if pair not in pairs or view['profile'] in reviewed[pair]:
                raise ValueError(f'unexpected or duplicate comparison {pair}')
            reviewed[pair][view['profile']] = view['original']
    states, rows = [], []
    for menu, example in sorted(pairs):
        comparison = reviewed[menu, example]
        if comparison and (set(comparison) != SIZES.keys() or len(set(comparison.values())) != 1):
            raise ValueError(f'{menu} {example}: visual sets differ between sizes')
        captures, contexts = [], Counter()
        if uiwork:
            for content in ('replay1705', 'dlc1705'):
                for profile in SIZES:
                    path = uiwork / content / profile / (example + '.png')
                    if menu == 'loadingmenu':
                        path = uiwork / 'slides1705' / path.relative_to(uiwork)
                    if path.is_file():
                        captures.append(f'{content}/{profile}')
                        contexts[inputs.get(path, 'unlinked')] += 1
        states.append(dict(layout=menu, state=example, checklist=example in layouts[menu][0],
                           captures=len(captures) if uiwork else '?', paths=' '.join(captures) or '-',
                           pc_reference=comparison.get('wide', 'unindexed' if uiwork else 'unknown'),
                           preceding_inputs=' '.join(f'{k}={v}' for k, v in sorted(contexts.items())) or '-',
                           matched_input='unknown', next='G7'))
    for menu, (examples, files, checks) in layouts.items():
        if not files or not all(any((p / name).exists() for p in (UI, GUI.parent, ROOT)) for name in files):
            raise ValueError(f'{menu}: stale checklist source paths')
        group = [s for s in states if s['layout'] == menu]
        counts = receipts[menu]
        rows.append(dict(feature=menu, uses=len(group), implementation='rendered', example=examples[0],
                         receipts=counts.total() if uiwork else '?', profiles=len(counts) if uiwork else '?',
                         pc_pairs=sum(s['pc_reference'] in ('original', 'retained') for s in group) if uiwork else '?',
                         sources=' '.join(files), check=checks, next='G7', evidence='sweep', reference=EVIDENCE,
                         note='Check remaining states and corresponding input before accepting'))
    metadata.update(pc_references=Counter(s['pc_reference'] for s in states), private_visits=len(tables.get('visits', [])))
    return report(output, 'menus', rows, metadata, sources=[
        Path(__file__), Path(ui.__file__), PLAN, DOCS / 'M19-UI-EVIDENCE.md', LOCK, ROOT / 'scripts/oblivion_script_coverage.py',
        UI / 'modewindow.cpp', UI / 'dialogs.cpp', UI.parent / 'boot/session.cpp',
        GUI / 'messagebox.cpp', GUI / 'mainmenu.cpp'], tables=dict(states=states, **tables))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--bsatool', type=Path, default=ROOT / 'build/bsatool')
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--uiwork', type=Path, help='Optional private pc68 archive root, normally build/uiwork')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.data, args.bsatool, args.esmtool, args.uiwork, args.output)
