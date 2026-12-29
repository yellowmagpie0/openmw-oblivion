#!/usr/bin/env python3
"""Audit installed VFS path families, winning record paths and INFO voice candidates."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re

import oblivion_assets as assets
from oblivion_coverage import MANIFEST, ROOT, compat, reader, string
from oblivion_features import Official, report

BOOT = ROOT / 'games/oblivion/boot/resourcepaths.cpp'
VOICES = ROOT / 'games/oblivion/rules/dialoguevoices.hpp'
INDEX = ROOT / 'games/oblivion/scripts/oblivionscriptmanager.cpp'
EXCEPTIONS = MANIFEST.parent / 'oblivion_m10_asset_exceptions.json'
ENVIRONMENT = {
    'CLMT': dict(FNAM='SunTexture', GNAM='SunGlareTexture', MODL='Model'),
    'WTHR': dict(CNAM='LowerCloudTexture', DNAM='UpperCloudTexture', MODL='Model'),
    'WATR': dict(TNAM='Texture'), 'SOUN': dict(FNAM='SoundFile'),
}
ITEMS = set('ALCH AMMO APPA ARMO BOOK CLOT INGR KEYM LIGH MGEF MISC QUST SGST SLGM WEAP'.split())
STATIC_ITEMS = set('STAT MSTT ACTI DOOR CONT FLOR FURN BOOK MISC ALCH APPA INGR KEYM LIGH SLGM SGST '
                   'WEAP AMMO SCRL ARMO CLOT'.split())
MEDIA_FIELDS = {'MODL', 'MOD2', 'MOD3', 'MOD4', 'ICON', 'ICO2'}


def family(path):
    root = path.partition('/')[0]
    ext = Path(path).suffix
    if root == 'sound':
        return {'.mp3': 'voice', '.lip': 'lip', '.wav': 'fx'}.get(ext, 'other')
    if root == 'meshes':
        return {'.nif': 'model', '.kf': 'animation', '.tri': 'face', '.egm': 'face',
                '.egt': 'face'}.get(ext, 'other')
    if root == 'textures':
        return 'texture' if ext == '.dds' else 'other'
    return root if root in {'distantlod', 'trees', 'menus', 'music', 'shaders', 'fonts', 'video'} else 'other'


def candidates(tag, field, raw):
    """Use the field's own search root. A regular texture cannot satisfy a menu icon."""
    normalized = compat.normalize_vfs_path(raw)
    if not normalized:
        return []
    if tag in ENVIRONMENT:
        return compat.m10_resource_candidates(raw, *compat.M10_RECORD_FIELDS[tag][ENVIRONMENT[tag][field]])
    if field.startswith('MOD'):
        root = 'trees/' if tag == 'TREE' else 'meshes/'
        return [root + normalized.removeprefix(root)]
    dds = str(Path(normalized).with_suffix('.dds'))
    if tag in ITEMS:
        return [f"textures/{size}/icons/{dds.removeprefix('icons/')}" for size in ('menus', 'menus80', 'menus50')]
    root = {'LTEX': 'textures/landscape/', 'TREE': 'textures/trees/leaves/'}.get(tag, 'textures/')
    return [root + dds.removeprefix(root)]


def lookup(tag, field, raw, paths, fx):
    options = candidates(tag, field, raw)
    if not options:
        return 'empty', '', 0
    if tag == 'IDLE' and not options[0].endswith('.kf'):
        return 'group', options[0], 0
    if options[0].endswith('/'):
        count = sum(path.startswith(options[0]) for path in fx)
        return ('directory' if count else 'absent'), options[0], count
    for i, path in enumerate(options):
        if path in paths:
            if tag == 'SOUN' and path.endswith(compat.normalize_vfs_path(raw)):
                return 'original', path, 1
            return ('direct' if not i else 'alternative'), path, 1
    return 'absent', options[0], 0


def voice_index(audio):
    index, unindexed = defaultdict(lambda: defaultdict(dict)), []
    for path in sorted(audio):
        match = re.fullmatch(r'sound/voice/([^/]+)/([^/]+/[mf])/[^/]*_([0-9a-f]{8})_([0-9]+)\.mp3', path)
        if not match or match[4] != str(int(match[4])):
            unindexed.append(path)
            continue
        key = f'content:{match[1]}:{int(match[3], 16):06x}'
        # dialogueVoiceFiles takes the first sorted match for each suffix.
        index[key][match[2]].setdefault(int(match[4]), path)
    return index, unindexed


def direct_subject(fields):
    """Only a single subject GetIsID == 1 outside OR chains, with a literal comparison."""
    subjects = set()
    previous_or = False
    for field in fields:
        if field['name'] not in ('CTDA', 'CTDT'):
            continue
        b = field['payload']
        if not previous_or and not b[0] and reader._u32(b, 8) & 0xffff == 72 and reader._f32(b, 4) == 1:
            subjects.add(reader._u32(b, 12))
        previous_or = bool(b[0] & 1)
    return subjects.pop() if len(subjects) == 1 else 0


def voice_folder(npc, races):
    if not npc:
        return ''
    race, female = npc
    seen = set()
    while race in races and race not in seen:
        seen.add(race)
        name, links = races[race]
        race = links[female]
        if race == 'null' and name:
            return name + ('/f' if female else '/m')
    return ''


def voice_rows(infos, npcs, races, index, paths):
    for key, (plugin, quest, subject, numbers) in sorted(infos.items()):
        folder = voice_folder(npcs.get(subject), races)
        tracks = index.get(key, {})
        full = sorted(name for name, audio in tracks.items() if numbers and set(numbers) <= audio.keys())
        status = 'complete' if full else 'partial' if tracks else 'absent'
        match = 'match' if folder in full else 'gap' if folder else 'unknown'
        lips = '-'
        if match == 'match':
            lips = sum(tracks[folder][n][:-4] + '.lip' in paths for n in numbers)
        yield dict(info=key, plugin=plugin, quest=quest, subject=subject, folder=folder, responses=len(numbers),
                   numbers=','.join(map(str, numbers)), any_folder=status if numbers else 'empty',
                   complete_folders=','.join(full), subject_match=match if numbers else 'empty',
                   matched_lips=lips, next='G6' if match != 'match' else 'G2')


def scan(official, paths, fx):
    references, infos, npcs, races, placements = [], {}, {}, {}, Counter()
    examples = {}
    # All record families that carry MODL/MOD2-4/ICON/ICO2 plus M10, voice and placement inputs.
    tags = set().union(*(types.values() for types in official.definitions.values()))
    for tag, key, plugin, cell, fields in official.records(tags - {'LAND', 'PGRD'}):
        def link(raw):
            return reader._stable_key(plugin, raw, official.masters[plugin])

        def value(name):
            part = reader._first(fields, name)
            return reader._u32(part['payload'], 0) if part else 0

        if tag in ('REFR', 'ACRE', 'ACHR'):
            base = link(value('NAME'))
            placements[base] += 1
            examples.setdefault(base, (key, link(cell or 0)))
            continue
        if tag == 'INFO':
            numbers = [part['payload'][12] for part in reader._all(fields, 'TRDT')]
            if len(numbers) != len(reader._all(fields, 'NAM1')):
                raise ValueError(f'unbalanced responses {key}')
            infos[key] = plugin, link(value('QSTI')), link(direct_subject(fields)), numbers
            continue
        if tag == 'NPC_':
            npcs[key] = link(value('RNAM')), value('ACBS') & 1
        if tag == 'RACE':
            vnam = reader._first(fields, 'VNAM')
            links = [link(reader._u32(vnam['payload'], i)) for i in (0, 4)] if vnam else ['null', 'null']
            races[key] = string(fields, 'FULL').casefold(), links
        for i, part in enumerate(fields):
            field = part['name']
            if field not in MEDIA_FIELDS and field not in ENVIRONMENT.get(tag, {}):
                continue
            raw = string([part], field)
            status, target, count = lookup(tag, field, raw, paths, fx)
            owner = dict(SOUN='G6', WATR='G4', WTHR='G3', CLMT='G3', IDLE='G1', EFSH='G4').get(tag)
            if not owner:
                owner = ('G7' if field.startswith('ICO') and tag in ITEMS else
                         'G2' if tag in {'NPC_', 'RACE', 'HAIR', 'EYES', 'ARMO', 'CLOT'} else 'G5')
            references.append(dict(key=key, plugin=plugin, tag=tag, editor_id=string(fields, 'EDID'),
                                   ordinal=i, field=field, raw=raw, status=status, target=target,
                                   matches=count, next=owner))
    for row in references:
        row['placements'] = placements[row['key']]
        row['example'], row['cell'] = examples.get(row['key'], ('-', '-'))
    return references, infos, npcs, races


def generate(data, bsatool, output):
    official = Official(data)
    paths, inventory, resources = assets.resources(data, bsatool)
    groups = defaultdict(list)
    for path in sorted(paths):
        groups[family(path)].append(path)
    refs, infos, npcs, races = scan(official, paths, groups['fx'])
    environment = [r for r in refs if r['tag'] in ENVIRONMENT and r['status'] != 'empty']
    missing = [dict(r, record=r['tag'], field=ENVIRONMENT[r['tag']][r['field']])
               for r in environment if r['status'] == 'absent']
    exceptions = compat.validate_m10_asset_exceptions(missing, json.loads(EXCEPTIONS.read_text()))
    if not exceptions['passed']:
        raise ValueError(f'M10 exceptions changed: {exceptions}')
    index, unindexed = voice_index(inventory['voice_audio'])
    voice = list(voice_rows(infos, npcs, races, index, paths))
    orphan = sorted(index.keys() - infos.keys())
    aliases = [dict(source=a, target=b, source_present=a in paths, target_present=b in paths)
               for a, b in re.findall(r'std::pair\{\s*"(textures/[^"]+)",\s*"([^"]+)"\s*\}', BOOT.read_text())]
    if not aliases or not all(row['target_present'] for row in aliases):
        raise ValueError('Unresolved texture aliases')
    rows = [dict(feature=name, uses=len(group), first=group[0], implementation='unknown')
            for name, group in groups.items()]
    world = [r for r in refs if r['tag'] in STATIC_ITEMS and
             r['field'] in (('MOD2', 'MOD4') if r['tag'] in ('ARMO', 'CLOT') else ('MODL',))]
    models = dict(uses=len(world), absent=sum(r['status'] == 'absent' for r in world),
                  distinct={state: len({r['target'] for r in world if r['status'] == state})
                            for state in ('absent', 'direct')})
    metadata = dict(world_models=models, plugins=official.plugins, resources=resources, references=Counter(r['status'] for r in refs),
                    distinct_targets=len({r['target'] for r in refs if r['target']}),
                    environment=Counter(r['status'] for r in environment),
                    environment_matches=sum(r['matches'] for r in environment), exceptions=exceptions,
                    aliases=len(aliases), voice_keys=len(index), unindexed_audio=len(unindexed),
                    keys_without_info=len(orphan), responses=sum(r['responses'] for r in voice),
                    any_folder=Counter(r['any_folder'] for r in voice),
                    subject_match=Counter(r['subject_match'] for r in voice),
                    matched_without_lip=sum(r['responses'] - r['matched_lips'] for r in voice
                                            if r['subject_match'] == 'match'))
    return report(output, 'media', rows, metadata,
                  sources=[Path(__file__), Path(assets.__file__), assets.M11, Path(compat.__file__),
                           EXCEPTIONS, BOOT, VOICES, INDEX],
                  tables=dict(references=refs, voice=voice, aliases=aliases,
                              unindexed=[dict(path=p) for p in unindexed],
                              orphans=[dict(key=k) for k in orphan],
                              paths=[dict(family=family(p), path=p) for p in sorted(paths)]))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', required=True, type=Path)
    parser.add_argument('--bsatool', type=Path, default=ROOT / 'build/bsatool')
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    generate(args.data, args.bsatool, args.output)
