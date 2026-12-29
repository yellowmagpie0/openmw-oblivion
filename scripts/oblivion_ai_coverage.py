#!/usr/bin/env python3
"""Count winning authored AI, assignments and the distinct native query tables."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re

from oblivion_coverage import MANIFEST, ROOT, reader, string
from oblivion_features import Official, report
from oblivion_script_coverage import LOCK, compile_corpus, current, unit_site

M14 = MANIFEST.parent / 'oblivion_m14_data_counts.json'
GAME = ROOT / 'games/oblivion'
PHASE = GAME / 'rules/aiphase.cpp'
QUERIES = GAME / 'rules/native_package_queries.inc'
CONDITIONS = GAME / 'rules/aiconditions.cpp'
FLAGS = ROOT / 'components/esm4/aipackagedata.hpp'


def script_packages(unit):
    lines = unit['source'].replace('\r\n', '\n').split('\n')
    for call in unit['static_calls']:
        if call['name'].lower() == 'addscriptpackage':
            match = re.search(r'(?i)\baddscriptpackage\s+(\w+)', lines[call['line'] - 1].split(';')[0])
            if not match:
                raise ValueError(f'unresolved package argument in {unit["id"]}')
            yield match[1].casefold(), f"{unit_site(unit)} {call['event']} L{call['line']}"


def procedure_rows(source, candidates):
    # These are positions in the original procedure arrays. A PACK has no cursor field.
    public = [int(v) for v in source.split('nativePublicProcedures{{')[1].split('}}')[0].split(',')]
    arrays = {}
    for raw, length, index in re.findall(r'\{\{([\d, ]+)\}, (\d+)\}, // (\d+)', source):
        values = [int(v) for v in raw.split(',')]
        if (len(values) != int(length) or values[-1] != 44 or int(index) != len(arrays)
                or any(v >= len(public) for v in values)):
            raise ValueError(f'invalid native procedure array {index}')
        arrays[int(index)] = values
    if len(public) != 45 or len(arrays) != 40 or sum(map(len, arrays.values())) != 119:
        raise ValueError('native procedure table differs from M15')
    for code, value in enumerate(public):
        indices = [i for i, entries in arrays.items() if code in entries]
        yield dict(raw=code, public=value, arrays=' '.join(map(str, indices)) or '-',
                   positions=sum(a.count(code) for a in arrays.values()),
                   candidate_packs=sum(candidates[i] for i in indices),
                   role='terminal' if code == 44 else 'query mapping', execution='unknown', next='F1')


def flag_rows(packs, sources):
    flags = FLAGS.read_text().split('enum class PackageFlag :')[1].split('};')[0]
    names = {int(mask, 16): name for name, mask in re.findall(r'(\w+) = (0x[0-9a-fA-F]+)', flags)}
    seen = 0
    for mask, name in names.items():
        selected = [p for p in packs if int(p['flags'], 16) & mask]
        if not selected:
            continue
        seen |= mask
        paths = [str(path.relative_to(GAME)) for path in sources if f'Flag::{name}' in path.read_text()]
        status = 'reserved' if name.startswith('Reserved') else 'reference' if paths else 'unmatched'
        yield dict(flag=name, bit=f'0x{mask:08x}', packs=len(selected), status=status,
                   sources=' '.join(paths) or '-', example=selected[0]['key'], next='F6' if name == 'UseHorse' else 'F1')
    if any(int(p['flags'], 16) & ~seen for p in packs):
        raise ValueError('unlisted PKDT flags')


def run(data, esmtool, output):
    official = Official(data)
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    if official.plugins != metadata['plugins']:
        raise ValueError('inputs changed during scan')
    packs, names, actors, scripts = {}, {}, defaultdict(list), defaultdict(list)
    total = empty = 0
    for tag, key, plugin, _, fields in official.records({'PACK', 'NPC_', 'CREA'}):
        masters = official.masters[plugin]
        editor = string(fields, 'EDID')
        if tag == 'PACK':
            packs[key] = reader._parse_pack(dict(key=key, plugin=plugin), fields, masters)
            packs[key]['editor'] = editor
            if editor:
                if editor.casefold() in names:
                    raise ValueError(f'ambiguous package {editor}')
                names[editor.casefold()] = key
        else:
            total += 1
            ids = reader._all(fields, 'PKID')
            empty += not ids
            for field in ids:
                actors[reader._stable_key(plugin, reader._u32(field['payload'], 0), masters)].append(
                    f'{key} {editor}'.strip())
    for unit in corpus['units']:
        if current(unit, overrides):
            for name, site in script_packages(unit):
                scripts[names[name]].append(site)
    if actors.keys() - packs.keys():
        raise ValueError('unresolved actor package')
    expected = json.loads(M14.read_text())['expected']
    if (Counter(p['package_type'] for p in packs.values()) != expected['package_type_distribution']
            or Counter(p['flags_hex'] for p in packs.values()) != expected['package_flag_distribution']
            or empty != expected['actors_without_packages']):
        raise ValueError('authored packages disagree with M14')
    phases = dict(re.findall(r'case AIPackageType::(\w+):\s+return PackageProcedure::(\w+);', PHASE.read_text()))
    query_lists = {name: int(index) for name, index in re.findall(r'(\w+)List = (\d+)', CONDITIONS.read_text())}
    grouped = defaultdict(list)
    details, candidates = [], Counter()
    for key, pack in packs.items():
        kind = pack['package_type']
        target = pack['target']
        # Only possible arrays in nativeAuthoredPackageQueryView. Follow requires
        # the live target to agree with the package, something this scan cannot prove.
        index = query_lists.get('FollowReference' if kind == 'Follow' else kind)
        if kind == 'Follow' and target['reference'] == 'null':
            index = None
        if index is not None:
            candidates[index] += 1
        row = dict(key=key, plugin=pack['plugin'], editor=pack['editor'], kind=kind,
                   location=pack['location']['kind'], target=target['kind'], object_filter=target['object_type'],
                   flags=pack['flags_hex'], **pack['schedule'], conditions=len(pack['conditions']),
                   candidate_array=index if index is not None else '-', actor_links=len(actors.get(key, [])),
                   script_sites=len(scripts.get(key, [])), actor=next(iter(actors.get(key, [])), '-'),
                   script=next(iter(scripts.get(key, [])), '-'))
        details.append(row)
        grouped[kind].append(row)
    rows = []
    for kind, entries in grouped.items():
        first = min(entries, key=lambda p: (not p['actor_links'], not p['script_sites']))
        rows.append(dict(feature=kind, uses=len(entries), procedure=phases.get(kind, '-'),
                         implementation='branch' if kind in phases else 'missing',
                         actor_links=sum(p['actor_links'] for p in entries),
                         script_sites=sum(p['script_sites'] for p in entries),
                         unlinked=sum(not p['actor_links'] and not p['script_sites'] for p in entries),
                         conditions=sum(p['conditions'] for p in entries),
                         example=f"{first['key']} {first['editor']} {first['actor']}".strip(), next='F1'))
    sources = sorted(p for p in GAME.rglob('*') if p.suffix in {'.hpp', '.cpp', '.inc'}
                     and re.search(r'(?:PackageFlag|Flag)::', p.read_text()))
    flags = list(flag_rows(details, sources))
    procedures = list(procedure_rows(QUERIES.read_text(), candidates))
    metadata.update(actors=total, no_package=empty, actor_links=sum(map(len, actors.values())),
                    actor_packages=len(actors), script_sites=sum(map(len, scripts.values())),
                    script_packages=len(scripts), unlinked=len(packs.keys() - actors.keys() - scripts.keys()),
                    conditions=sum(p['conditions'] for p in details), possible_arrays=dict(candidates),
                    flags=dict(Counter(r['status'] for r in flags)), procedures=len(procedures),
                    positions=sum(p['positions'] for p in procedures))
    return report(output, 'packages', rows, metadata, sources=[
        Path(__file__), M14, LOCK, PHASE, CONDITIONS, QUERIES, FLAGS, Path(reader.__file__),
        ROOT / 'scripts/oblivion_script_coverage.py', *sources],
        tables={'definitions': details, 'procedures': procedures, 'flags': flags})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.data, args.esmtool, args.output)
