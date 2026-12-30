#!/usr/bin/env python3
"""Join official placed objects, including encounter references, to activation and spawn paths."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from pathlib import Path
import struct

from oblivion_coverage import MANIFEST, ROOT, owner_for, reader, string
from oblivion_event_coverage import entries
from oblivion_features import Official, report, reviews
from oblivion_magic_coverage import PROBE, read_probe
from oblivion_script_coverage import HOST, LOCK, SITES, compile_corpus, current, handlers, site_owners

GAME = ROOT / 'games/oblivion'
CLASSES = GAME / 'classes/classes.cpp'
INTERACTION = GAME / 'world/oblivioninteraction.cpp'
TAKE = dict(ALCH='Potion', AMMO='Ammunition', APPA='Apparatus', ARMO='Armor', CLOT='Clothing',
            INGR='Ingredient', KEYM='Key', MISC='MiscItem', SGST='SigilStone', SLGM='SoulGem', WEAP='Weapon')
DIRECT = dict(ACTI='ESM4Activator', BOOK='ESM4Book', CONT='ESM4Container', CREA='ESM4Creature',
              DOOR='ESM4Door', FLOR='ESM4Flora', FURN='ESM4Furniture', LIGH='OblivionLight', NPC_='OblivionNpc')
SCENE = {'STAT', 'TREE', 'SOUN', 'SBSP'}
ENCOUNTERS = {'ACTI', 'CONT', 'CREA', 'DOOR', 'FURN', 'LVLC', 'NPC_'}
REFERENCES = {'REFR', 'ACHR', 'ACRE'}
LEVELS = (1, 5, 10, 20, 30, 50)


def variant(tag, fields, events):
    def field(name):
        sub = reader._first(fields, name)
        return sub['payload'] if sub else b''

    if tag == 'ACTI':
        if 'onactivate' in events:
            return 'activate'
        if any(e.startswith('ontrigger') for e in events):
            return 'trigger'
        return 'named-default' if string(fields, 'FULL') else 'unnamed-default'
    if tag == 'CONT':
        return 'respawn' if field('DATA')[0] & 2 else 'persistent-stock'
    if tag == 'LIGH':
        return 'carry' if reader._u32(field('DATA'), 12) & 2 else 'fixed'
    if tag == 'FURN':
        flags = reader._u32(field('MNAM'), 0)
        return 'bed' if flags & (1 << 31) else 'chair' if flags & (1 << 30) else 'null'
    if tag == 'FLOR':
        return 'harvest' if field('PFIG') and reader._u32(field('PFIG'), 0) else 'empty'
    if tag == 'DOOR':
        flags = field('FNAM')[0]
        return 'gate' if flags & 1 else 'automatic' if flags & 2 else 'door'
    if tag == 'BOOK':
        flags = field('DATA')[0]
        return 'scroll' if flags & 1 else 'no-take' if flags & 2 else 'book'
    if tag in ('CREA', 'NPC_'):
        return 'respawn' if reader._u32(field('ACBS'), 0) & 8 else 'actor'
    if tag in TAKE:
        return 'take'
    return 'spawn' if tag == 'LVLC' else 'scene'


def object_scripts(corpus, overrides):
    dispatch = handlers(HOST.read_text())[0]
    commands = reviews('commands')
    owners = site_owners(corpus, overrides, dispatch)
    scripts = {}
    for unit in corpus['units']:
        if unit['context'] != 'object' or not current(unit, overrides):
            continue
        events = {e for e, _, _ in entries(unit)}
        missing = [c for c in unit['static_calls'] if c['name'] not in dispatch]
        names = {c['name'] for c in missing}
        sites = {c['event'].lower() for c in missing}
        routes = {owners.get(unit['owner'], commands[name]['next']) for name in names}
        if unit['owner'] in scripts:
            raise ValueError('duplicate object script')
        scripts[unit['owner']] = (events, ' '.join(sorted(names)) or '-', ' '.join(sorted(sites)) or '-',
                                  ' '.join(sorted(routes)) or '-')
    return scripts


def describe_cell(fields):
    coords = reader._first(fields, 'XCLC')
    grid = ','.join(map(str, struct.unpack_from('<ii', coords['payload']))) if coords else ''
    return ' '.join(filter(None, [string(fields, 'EDID'), grid])) or '-'


def reference_grid(fields):
    # Persistent exterior references can be stored in the world's 0,0 cell.
    position = reader._first(fields, 'DATA')
    if not position:
        return '-'
    return ','.join(str(int(v // 4096)) for v in struct.unpack_from('<ff', position['payload']))


def rejected_levels(mask):
    if set(mask) - {'Y', 'N', 'C'} or len(mask) != len(LEVELS):
        raise ValueError(f'unrecognized placement results {mask}')
    return ' '.join(str(n) for n, supported in zip(LEVELS, mask) if supported != 'Y') or '-'


def list_choices(fields):
    # loadlvlc.cpp reads and discards the short form. Preserve its count in the audit.
    raw = [x['payload'] for x in reader._all(fields, 'LVLO')]
    if any(len(item) not in (8, 12) for item in raw):
        raise ValueError('unrecognized LVLC entry')
    return [item for item in raw if len(item) == 12], sum(len(item) == 8 for item in raw)


def list_limits(record, bases):
    """Identify structural candidates for a measured rejection without simulating a draw."""
    reasons = set()
    if 'C' in record['level_mask']:
        reasons.add('cycle-or-depth')
    if record['multiple']:
        reasons.add('entry-count')
    for key in record['nested'].split():
        if key == '-':
            continue
        child = bases[key]
        if child['template'] not in ('null', record['template']):
            reasons.add('nested-template')
        if child['script'] != 'null':
            reasons.add('nested-script')
        if 'N' in child['level_mask']:
            reasons.add('unsupported-child')
    return ' '.join(sorted(reasons)) or 'unknown'


def bases_and_cells(official, scripts, probe):
    cells, bases = {}, {}
    base_tags = set(TAKE) | set(DIRECT) | SCENE | {'LVLC'}
    for tag, key, plugin, _, fields in official.records(base_tags | {'CELL'}):
        if tag == 'CELL':
            cells[key] = describe_cell(fields), bool(reader._first(fields, 'XCLC'))
            continue
        attached = reader._first(fields, 'SCRI')
        sid = reader._stable_key(plugin, reader._u32(attached['payload'], 0),
                                 official.masters[plugin]) if attached else 'null'
        events, missing, sites, routes = scripts.get(sid, (set(), '-', '-', '-'))
        variant_name = variant(tag, fields, events)
        row = dict(key=key, plugin=plugin, editor=string(fields, 'EDID'), type=tag, variant=variant_name,
                   named=bool(string(fields, 'FULL')), script=sid, indexed=sid in scripts,
                   activate='onactivate' in events, reset='onreset' in events,
                   trigger=any(e.startswith('ontrigger') for e in events), missing_commands=missing,
                   missing_events=sites, command_next=routes,
                   level_mask='-', unsupported_levels='-', nested='-', template='null', multiple=0,
                   limits='-', discarded=0, placed=0, disabled=0,
                   parent=0, locks=0, owned=0, teleport=0, example='-', cell='-', location='-')
        if tag == 'LVLC':
            mask, = probe[key]
            row.update(level_mask=mask, unsupported_levels=rejected_levels(mask))
            template = reader._first(fields, 'TNAM')
            if template:
                row['template'] = reader._stable_key(plugin, reader._u32(template['payload'], 0), official.masters[plugin])
            choices, row['discarded'] = list_choices(fields)
            row['multiple'] = sum(reader._u16(x, 8) != 1 for x in choices)
            links = {reader._stable_key(plugin, reader._u32(x, 4), official.masters[plugin])
                     for x in choices}
            row['nested'] = ' '.join(sorted(links & probe.keys())) or '-'
        bases[key] = row
    if probe.keys() != {k for k, r in bases.items() if r['type'] == 'LVLC'}:
        raise ValueError('placement probe and LVLC keys disagree')
    for row in bases.values():
        if row['unsupported_levels'] != '-':
            row['limits'] = list_limits(row, bases)
    return bases, cells


def placements(official, bases, cells):
    visits, counts, contexts = [], Counter(), Counter()
    for tag, key, plugin, cell, fields, flags, winning in official.records(REFERENCES, history=True):
        if not winning or flags & reader.DELETED_FLAG:
            continue
        masters = official.masters[plugin]
        owner = owner_for('CELL', cell, plugin.casefold(), masters, official.definitions)
        location = f'content:{owner}:{cell & 0xffffff:06x}'
        base = reader._stable_key(plugin, reader._u32(reader._first(fields, 'NAME')['payload'], 0), masters)
        row = bases[base]
        kinds = {s['name'] for s in fields}
        disabled = bool(flags & 0x800)
        parent = 'XESP' in kinds
        counts[tag] += 1
        row['placed'] += 1
        row['disabled'] += disabled
        row['parent'] += parent
        row['locks'] += 'XLOC' in kinds
        row['owned'] += 'XOWN' in kinds
        row['teleport'] += 'XTEL' in kinds
        if location not in cells:
            raise ValueError(f'{key}: unresolved cell {location}')
        label, exterior = cells[location]
        if row['example'] == '-' or (row['placed'] - row['disabled'] == 1 and not disabled):
            row.update(example=key, cell=location, location=label)
        if row['type'] in ENCOUNTERS or row['script'] != 'null' or 'XMRK' in kinds:
            contexts[location] += 1
            visits.append(dict(key=key, plugin=plugin, cell=location, location=label, base=base,
                               reference_grid=reference_grid(fields) if exterior else '-',
                               type=row['type'], variant=row['variant'], editor=row['editor'],
                               disabled=disabled, parent=parent, lock='XLOC' in kinds, map_marker='XMRK' in kinds,
                               level_modifier='XLCM' in kinds, script=row['script'], limits=row['limits'],
                               missing_commands=row['missing_commands'], missing_events=row['missing_events'],
                               next=row['command_next'] if row['command_next'] != '-' else 'F8'))
    return visits, counts, len(contexts)


def totals(rows):
    sample = min(rows, key=lambda r: (not r['placed'], r['disabled'] == r['placed'], not r['named'], r['key']))
    return dict(uses=sum(r['placed'] for r in rows), bases=len(rows), placed_bases=sum(bool(r['placed']) for r in rows),
                **{k: sum(r[k] for r in rows) for k in ('disabled', 'parent', 'locks', 'owned', 'teleport')},
                scripted=sum(r['placed'] for r in rows if r['script'] != 'null'),
                **{k: sum(r['placed'] for r in rows if r[k]) for k in ('named', 'activate', 'reset', 'trigger')},
                script_risk=sum(r['placed'] for r in rows if r['missing_commands'] != '-'),
                example=sample['example'], base=sample['key'], editor=sample['editor'], cell=sample['cell'])


def stock_sources(official, bases):
    """Structural check for opening containers, before any level, draw, count or reset decisions."""
    stock = {}
    for tag, key, plugin, _, fields in official.records({'CONT', 'LVLI'}):
        offset = 0 if tag == 'CONT' else 4
        entries = [f['payload'] for f in reader._all(fields, 'CNTO' if tag == 'CONT' else 'LVLO')]
        links = [reader._stable_key(plugin, reader._u32(data, offset), official.masters[plugin]) for data in entries]
        stock[key] = dict(key=key, plugin=plugin, editor=string(fields, 'EDID'), type=tag,
                          placed=bases[key]['placed'] if tag == 'CONT' else 0, entries=len(entries),
                          short=sum(len(data) == 8 for data in entries) if tag == 'LVLI' else 0, links=links)
    items = {k for k, r in bases.items() if r['type'] in TAKE or r['type'] == 'BOOK' or r['variant'] == 'carry'}
    lists = {k for k, r in stock.items() if r['type'] == 'LVLI'}
    for row in stock.values():
        links = row['links']
        row.update(list_links=sum(k in lists for k in links),
                   unmatched=' '.join(sorted(set(links) - lists - items)) or '-', next='F4')
        row['links'] = set(links) & lists
    for row in stock.values():
        seen, pending = set(), row['links'].copy()
        while pending:
            child = pending.pop()
            seen.add(child)
            pending.update(stock[child]['links'] - seen)
        row['cycle'] = row['key'] in seen
    for row in stock.values():
        del row['links']
    return list(stock.values())


def stock_totals(rows):
    return dict(records=len(rows), entries=sum(r['entries'] for r in rows),
                placements=sum(r['placed'] for r in rows),
                with_list=sum(r['placed'] for r in rows if r['list_links']),
                list_links=sum(r['list_links'] for r in rows), short=sum(r['short'] for r in rows),
                cycles=sum(r['cycle'] for r in rows), unmatched=sum(r['unmatched'] != '-' for r in rows))


def run(data, esmtool, evidence, output):
    official = Official(data)
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    if official.plugins != metadata['plugins']:
        raise ValueError('inputs changed during scan')
    scripts = object_scripts(corpus, overrides)
    probe, provenance = read_probe(evidence, 'placement_inputs')
    bases, cells = bases_and_cells(official, scripts, probe)
    visits, counts, locations = placements(official, bases, cells)
    stock = stock_sources(official, bases)
    if sum(r['placed'] for r in stock) != sum(r['type'] == 'CONT' for r in visits):
        raise ValueError('stock sources and container placements disagree')
    by_type, variants, unresolved, list_checks = defaultdict(list), defaultdict(list), [], Counter()
    for r in bases.values():
        by_type[r['type']].append(r)
        variants[r['type'], r['variant']].append(r)
        if r['script'] != 'null' and not r['indexed']:
            unresolved.append(r['key'])
        if r['type'] == 'LVLC':
            list_checks[r['level_mask']] += 1
    registered = CLASSES.read_text()
    rows = []
    for tag, group in sorted(by_type.items()):
        cls = f'ESM4Takeable<ESM4::{TAKE[tag]}>' if tag in TAKE else DIRECT.get(tag, '-')
        if tag in SCENE:
            status = 'scene'
        elif tag == 'LVLC':
            status = 'spawn'
        elif f'{cls}::registerSelf()' in registered:
            status = 'registered'
        else:
            status = 'missing'
        rows.append(dict(feature=tag, implementation=status, handler=cls, **totals(group)))
    if sum(r['uses'] for r in rows) != counts.total():
        raise ValueError('placement totals disagree')
    rejected = [v for v in visits if v['limits'] != '-']
    metadata.update(probe=provenance, placement_levels=LEVELS, support=list_checks, references=counts,
                    rejected_placements=Counter(v['limits'] for v in rejected),
                    rejected_cells=len({v['cell'] for v in rejected}),
                    rejected_with_parent=sum(v['parent'] for v in rejected),
                    cells=len(cells), encounter_references=len(visits), encounter_cells=locations,
                    unresolved_scripts=unresolved, placed_bases=sum(r['placed_bases'] for r in rows),
                    bases=len(bases), missing_command_placements=sum(r['script_risk'] for r in rows),
                    missing_events=Counter(e for v in visits for e in v['missing_events'].split() if e != '-'),
                    stock={tag: stock_totals([r for r in stock if r['type'] == tag]) for tag in ('LVLI', 'CONT')})
    return report(output, 'activation', rows, metadata, sources=[
        Path(__file__), PROBE, HOST, LOCK, SITES, MANIFEST / 'commands.tsv', CLASSES, INTERACTION,
        ROOT / 'scripts/oblivion_script_coverage.py', ROOT / 'components/misc/constants.hpp',
        ROOT / 'scripts/oblivion_event_coverage.py', ROOT / 'scripts/oblivion_magic_coverage.py',
        GAME / 'classes/esm4interactive.cpp', GAME / 'classes/esm4interactive.hpp', GAME / 'classes/esm4furniture.cpp',
        GAME / 'classes/oblivionlight.cpp', GAME / 'world/oblivionlevelled.cpp', GAME / 'world/phases.cpp',
        ROOT / 'components/esm4/loadlvlc.cpp', ROOT / 'components/esm4/loadlvli.cpp',
        GAME / 'world/oblivionprofileservices.cpp'],
        tables={'bases': list(bases.values()), 'encounters': visits, 'stock': stock,
                'variants': [dict(type=t, variant=v, **totals(group)) for (t, v), group in sorted(variants.items())]})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.data, args.esmtool, args.evidence, args.output)
