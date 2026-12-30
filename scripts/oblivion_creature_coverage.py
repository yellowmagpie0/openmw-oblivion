#!/usr/bin/env python3
"""Cross-check actor spells, creature families and animation groups against installed content."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re

import oblivion_assets as assets
from oblivion_coverage import ROOT, compat, read_table, reader, string
from oblivion_features import Official, report
from oblivion_magic_coverage import KINDS, PROBE, parse_effects, read_probe
from oblivion_script_coverage import campaign_logs
import tes4_m15_audit as m15

GAME = ROOT / 'games/oblivion'
normalize = compat.normalize_vfs_path


def catalog(paths):
    """Mirror catalog.cpp: one lazy source per stem, shorter path wins over a nested file."""
    groups = {}
    for path in sorted(paths):
        stem = Path(path).stem
        if stem not in groups or len(path) < len(groups[stem]):
            groups[stem] = path
    return groups


def death_clip(groups):
    return next((g for g in ('death1', 'death', 'deathidle', 'stagger') if g in groups), '-')


def weapon_sound(key, creatures):
    """Static precondition in creatureUsesDefaultWeaponHitSound, separate from spell resolution."""
    visited = set()
    while key != 'null':
        if key in visited or key not in creatures:
            return 'unresolved'
        visited.add(key)
        record = creatures[key]
        key = record['sound_base']
        if record['flags'] & 0x100:
            if key != 'null':
                return 'mixed'
            return 'weapon' if any(s['type'] == 9 for s in record['sounds']) else 'default'
        if record['sounds']:
            return 'mixed'
    return 'default'


def read_actors(official, paths):
    actors, creatures, spells, idles, animations = {}, {}, {}, [], []
    lists = {}
    refs, entries, templates = defaultdict(list), Counter(), Counter()
    for tag, key, plugin, _, fields in official.records(
            {'CREA', 'NPC_', 'ACRE', 'LVLC', 'LVSP', 'SPEL', 'IDLE'}):
        masters = official.masters[plugin]

        def target(field, offset=0):
            return reader._stable_key(plugin, reader._u32(field['payload'], offset), masters)

        if tag == 'ACRE':
            refs[target(reader._first(fields, 'NAME'))].append(key)
        elif tag == 'LVLC':
            templates.update(target(f) for f in reader._all(fields, 'TNAM'))
            values = reader._all(fields, 'LVLO')
            entries.update(target(f, 4) for f in values)
            # The eight-byte variant is discarded by the engine loader.
            lists[key] = {target(f, 4) for f in values if len(f['payload']) == 12}
        elif tag == 'LVSP':
            spells[key] = ('leveled', False)
        elif tag == 'SPEL':
            kind = KINDS['SPEL'][reader._u32(reader._first(fields, 'SPIT')['payload'], 0)]
            aimed = any(effect['delivery'] in ('target', 'touch') for effect in parse_effects(fields))
            spells[key] = (kind, aimed)
        else:
            editor = string(fields, 'EDID')
            model = normalize(string(fields, 'MODL'))
            directory = str(Path('meshes/' + model).parent)
            if tag == 'IDLE':
                path = 'meshes/' + model
                status = 'branch' if not path.endswith('.kf') else 'file' if path in paths else 'absent'
                idles.append(dict(key=key, plugin=plugin, editor=editor, path=path, status=status, next='G1'))
                continue
            actors[key] = dict(key=key, plugin=plugin, type=tag, editor=editor, directory=directory,
                               links=[target(f) for f in reader._all(fields, 'SPLO')])
            for field in reader._all(fields, 'KFFZ'):
                for raw in filter(None, field['payload'].split(b'\0')):
                    name = normalize(raw.decode('cp1252', 'replace'))
                    animations.append(dict(key=key, actor=tag, directory=directory, name=name))
            if tag == 'CREA':
                record = m15._creature(dict(subrecords=fields, plugin=plugin, masters=masters))
                record['flags'] = reader._u32(reader._first(fields, 'ACBS')['payload'], 0)
                creatures[key] = record
    if refs.keys() - creatures.keys():
        raise ValueError('unresolved ACRE')
    for actor in actors.values():
        links = actor.pop('links')
        counts = Counter(spells[s][0] for s in links)
        direct = [s for s in links if spells[s][0] in ('spell', 'power', 'lesser-power')]
        aimed = [s for s in direct if spells[s][1]]
        actor.update(links=len(links), spell=counts['spell'], power=counts['power'],
                     lesser=counts['lesser-power'], ability=counts['ability'], disease=counts['disease'],
                     leveled=counts['leveled'], direct=len(direct), touch_or_target=len(aimed),
                     first_aimed=next(iter(aimed), '-'), next='E1')
    return actors, creatures, refs, entries, templates, idles, animations, lists


def contact_exposure(encounters, lists, rejected):
    """Set of possible leaves, independent of player level, chance, draw and actor life state."""
    leaves = {}
    for r in encounters:
        if r['type'] not in ('CREA', 'LVLC'):
            continue
        base = r['base']
        if base not in leaves:
            seen, pending = set(), {base}
            while pending:
                child = pending.pop()
                seen.add(child)
                pending.update(lists.get(child, set()) - seen)
            leaves[base] = seen - lists.keys()
        unsafe = leaves[base] & rejected
        if unsafe:
            yield dict(key=r['key'], cell=r['cell'], location=r['location'], base=base, editor=r['editor'],
                       type=r['type'], disabled=r['disabled'], parent=r['parent'], limits=r['limits'],
                       leaves=len(leaves[base]), rejected=len(unsafe), creatures=' '.join(sorted(unsafe)),
                       next='E1' if r['limits'] == '-' else 'F8')


def actor_counts(actors, tag):
    rows = [r for r in actors if r['type'] == tag]
    return dict(actors=len(rows), **{k: dict(links=sum(a[k] for a in rows), actors=sum(bool(a[k]) for a in rows))
                for k in ('links', 'direct', 'touch_or_target', 'ability', 'disease', 'leveled')})


def animation_inventory(inventory, idles, animations):
    clips = inventory['actor_animations'] + inventory['creature_animations']
    roots = {str(Path(p).parent) for p in inventory['actor_skeletons'] + inventory['creature_skeletons']}
    groups = {d: catalog(p for p in clips if p.startswith(d + '/')) for d in sorted(roots)}
    paths = defaultdict(list)
    for clip in clips:
        paths[Path(clip).stem].append(clip)
    chosen = Counter(p for stems in groups.values() for p in stems.values())
    outside = {p for p in clips if not any(p.startswith(d + '/') for d in roots)}
    for row in animations:
        path = groups[row['directory']].get(Path(row['name']).stem, '-')
        row.update(by_stem=path, status='unmatched' if path == '-' else 'catalog', next='G1')
    by_idle = Counter(i['path'] for i in idles if i['status'] == 'file')
    by_kffz = Counter(a['by_stem'] for a in animations)
    sources = [dict(path=p, group=Path(p).stem, chosen=chosen[p], outside=p in outside, idles=by_idle[p],
                    kffz=by_kffz[p], next='G1') for p in sorted(clips)]
    rows = []
    for stem, files in paths.items():
        status = 'catalog' if any(chosen[p] for p in files) else 'outside-actor'
        rows.append(dict(feature=stem, uses=len(files), implementation=status,
                         actor=sum(p.startswith('meshes/characters/') for p in files),
                         creature=sum(p.startswith('meshes/creatures/') for p in files),
                         shadowed=sum(not chosen[p] and p not in outside for p in files),
                         idles=sum(by_idle[p] for p in files), kffz=sum(by_kffz[p] for p in files),
                         example=min(files), next='G1', note='Verify binding, playback, transitions and restart'))
    return groups, rows, sources


def animation_traces(logs, paths):
    """Binding names a file. Playback names a requested group, which may be an alias."""
    chapters, traces = [], []
    for receipt, log in logs:
        chapters.append(receipt)
        by_group = {}
        with log.open('rb') as stream:
            for i, line in enumerate(stream, 1):
                if b'] M11 animation ' not in line:
                    continue
                msg = line.partition(b'] M11 animation ')[2].decode().strip()
                loaded = re.fullmatch(r'loaded: ref=.+ group=(.+) source=(.+) controllers=(\d+) skipped_tracks=(\d+)', msg)
                playing = re.fullmatch(r'playing: ref=.+ group=(.+) start=\S+ stop=\S+ bound_controllers=(\d+)', msg)
                if loaded:
                    name, path, bound, skipped = loaded.groups()
                    path = normalize(path)
                    if path not in paths:
                        raise ValueError(f'{log}:{i} unknown KF {path}')
                elif playing:
                    name, bound = playing.groups()
                    path, skipped = '-', '0'
                else:
                    raise ValueError(f'{log}:{i} unexpected M11 animation event')
                group = name.casefold()
                row = by_group.setdefault((group, path), dict(journal=receipt['journal'], chapter=receipt['chapter'],
                    line=i, requested=group, path=path, event='loaded' if loaded else 'playing',
                    uses=0, with_controllers=0, with_skips=0, next='G1'))
                row['uses'] += 1
                row['with_controllers'] += int(bound) > 0
                row['with_skips'] += int(skipped) > 0
        traces.extend(by_group.values())
    bound = {t['path'] for t in traces if t['event'] == 'loaded' and t['with_controllers']}
    return dict(chapters=chapters, traces=traces), dict(
        events={event: sum(t['uses'] for t in traces if t['event'] == event)
                for event in ('loaded', 'playing')},
        bound_paths=len(bound), bound_stems=len({Path(p).stem for p in bound}),
        playing_names=len({t['requested'] for t in traces if t['event'] == 'playing'}),
        with_skips=sum(t['with_skips'] for t in traces),
        zero_controllers=sum(t['uses'] - t['with_controllers'] for t in traces))


def run(data, bsatool, evidence, output, placements=None, campaigns=None):
    official = Official(data)
    paths, inventory, metadata = assets.resources(data, bsatool)
    actors, creatures, refs, entries, templates, idles, animations, lists = read_actors(official, paths)
    groups, clips, sources = animation_inventory(inventory, idles, animations)
    probe, provenance = read_probe(evidence, 'creature_inputs')
    if probe.keys() != creatures.keys():
        raise ValueError('winning CREA and probe keys disagree')
    families = defaultdict(list)
    details, absent = [], []
    for key, creature in creatures.items():
        actor = actors[key]
        directory = actor['directory']
        family = Path(directory).name.replace(' ', '_') if creature['model'] else 'no-model'
        group = groups.get(directory, {})
        if creature['model'] and ('meshes/' + normalize(creature['model']) not in paths or not group):
            raise ValueError(f'missing creature skeleton or KF directory {directory}')
        missing = [directory + '/' + normalize(m) for m in creature['meshes']
                   if directory + '/' + normalize(m) not in paths]
        absent.extend(dict(key=key, part=p, next='G2') for p in missing)
        cast, passive, contact = probe[key]
        flags = creature['flags']
        row = dict(key=key, plugin=actor['plugin'], editor=actor['editor'], family=family,
                   placed=len(refs.get(key, [])), example=next(iter(refs.get(key, [])), '-'),
                   list_entries=entries[key], templates=templates[key], kind=creature['type'],
                   reach=creature['reach'], flags=f'0x{flags:08x}', fly=bool(flags & 32),
                   swim=bool(flags & 17), walk=bool(flags & 65), parts=len(creature['meshes']),
                   absent_parts=len(missing), sound=weapon_sound(key, creatures),
                   **{k: actor[k] for k in ('links', 'direct', 'touch_or_target', 'leveled')},
                   cast=cast, passive=passive, contact=contact, next='E1')
        details.append(row)
        families[family].append(row)
    rows = []
    for family, members in families.items():
        sample = min(members, key=lambda r: (not r['placed'], not r['list_entries'], r['key']))
        directory = actors[sample['key']]['directory']
        files = groups.get(directory, {})
        rejected = sum(m['contact'] == '-' for m in members)
        status = 'partial' if rejected or any(m['touch_or_target'] and m['cast'] == '-' for m in members) else 'assembly'
        rows.append(dict(feature=family, uses=len(members), implementation=status if files else 'unknown',
                         directory=directory, groups=len(files), idle='idle' in files,
                         death=death_clip(files), attacks=sum('attack' in group for group in files),
                         cast_target='casttarget' in files or 'casttarget_a' in files,
                         placed=sum(m['placed'] for m in members), absent_parts=sum(m['absent_parts'] for m in members),
                         direct=sum(bool(m['direct']) for m in members), casts=sum(m['cast'] != '-' for m in members),
                         contact_rejected=rejected,
                         example=f"{sample['key']} {sample['editor']} {sample['example']}",
                         priority='P1' if rejected else 'P2', next='E1',
                         note='Check a live encounter, movement and attack. Inspect the individual probe columns.'))
    shared = [Path(__file__), Path(assets.__file__), assets.M11, Path(compat.__file__),
              GAME / 'scene/catalog.cpp', GAME / 'scene/oblivionnpcanimation.cpp']
    metadata.update(plugins=official.plugins)
    unused = sorted(set(groups) - {a['directory'] for a in actors.values()} - {'meshes/characters/_1stperson'})
    tables = {'definitions': details, 'actor-spells': list(actors.values()), 'absent-parts': absent}
    exposure = {}
    if placements:
        inputs = json.loads((placements / 'summary.json').read_text())
        if inputs['plugins'] != official.plugins or inputs['probe']['xml'] != provenance['xml']:
            raise ValueError('placement inventory and creature inputs differ')
        file = placements / 'encounters.tsv'
        encounters = list(read_table(file))
        if len(encounters) != inputs['encounter_references'] or len({r['key'] for r in encounters}) != len(encounters):
            raise ValueError('incomplete or duplicate placement keys')
        rejected = {r['key'] for r in details if r['contact'] == '-'}
        risks = tables['contact-risk'] = list(contact_exposure(encounters, lists, rejected))
        exposure = dict(sha256=compat.sha256(file), references=Counter(r['type'] for r in risks),
                        cells=len({r['cell'] for r in risks}), spawn_limits=sum(r['limits'] != '-' for r in risks),
                        all_leaves=sum(r['type'] == 'LVLC' and r['leaves'] == r['rejected'] for r in risks))
    summary = report(output, 'creatures', rows, dict(metadata, probe=provenance, unused_roots=unused,
        contact_exposure=exposure,
        placements=sum(map(len, refs.values())), placed=len(refs), actor_spells={
            tag: actor_counts(actors.values(), tag) for tag in ('CREA', 'NPC_')},
        casts=Counter(r['cast'] for r in details), passive_rejected=sum(r['passive'] == '-' for r in details),
        contact_rejected=sum(r['contact'] == '-' for r in details), sound=Counter(r['sound'] for r in details),
        parts=sum(r['parts'] for r in details), absent_parts=len(absent),
        absent_paths=len({a['part'] for a in absent})), sources=[
            *shared, Path(m15.__file__), PROBE, ROOT / 'scripts/oblivion_magic_coverage.py',
            GAME / 'world/oblivionactorstats.cpp', GAME / 'mechanics/effects.cpp',
            GAME / 'mechanics/combatselection.cpp', GAME / 'mechanics/playback.cpp', GAME / 'mechanics/melee.cpp'],
        tables=tables)
    tables = {'paths': sources, 'idles': idles, 'kffz': animations}
    if campaigns:
        logs, metadata['bindings'] = animation_traces(campaign_logs(campaigns), {r['path'] for r in sources})
        tables.update(logs)
        shared.extend([ROOT / 'apps/openmw/mwrender/animation.cpp', ROOT / 'scripts/oblivion_script_coverage.py'])
    report(output / 'animation', 'groups', clips, dict(metadata,
        idles=Counter(i['status'] for i in idles), kffz=Counter(a['status'] for a in animations),
        kffz_actors=Counter(a['actor'] for a in animations), shadowed=sum(r['shadowed'] for r in clips),
        outside_actor=sum(s['outside'] for s in sources),
        animations={k: len(v) for k, v in inventory.items() if k.endswith('_animations')}),
        sources=[*shared, GAME / 'scene/idleresources.cpp', ROOT / 'components/esm4/nativeidle.cpp'],
        tables=tables)
    return summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--bsatool', type=Path, default=ROOT / 'build/bsatool')
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--placements', type=Path, help='matching activation inventory for potential contact sites')
    parser.add_argument('--campaigns', type=Path, help='retained campaign journals for M11 controller traces')
    args = parser.parse_args()
    run(args.data, args.bsatool, args.evidence, args.output, args.placements, args.campaigns)
