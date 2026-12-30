#!/usr/bin/env python3
"""Join installed magic resolver checks to official effects, sources and deliveries."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import struct
import xml.etree.ElementTree as ET

from oblivion_coverage import ROOT, compat, reader, string
from oblivion_features import Official, report

KINDS = {'SPEL': ('spell', 'disease', 'power', 'lesser-power', 'ability'),
         'ENCH': ('scroll-enchantment', 'staff-enchantment', 'strike', 'apparel')}
ITEMS = {'ALCH': 'mixture', 'INGR': 'ingredient', 'SGST': 'sigil'}
PROBE = ROOT / 'apps/openmw_tests/mwworld/testoblivioninstalledmagic.cpp'


def read_probe(path, property_name='magic_inputs'):
    verification = json.loads((path / 'verification.json').read_text())
    run = verification['results']['engine']
    xml = path / 'engine.xml'
    if not verification['passed'] or not run['inventory_matches'] or run['xml_sha256'] != compat.sha256(xml):
        raise ValueError('expected verified, unmodified resolver results')
    props = {p.get('name'): p.get('value') for p in ET.parse(xml).iter('property')}
    if props['plugins'].split() != list(compat.OFFICIAL_PLUGIN_ORDER):
        raise ValueError('probe plugin order differs')
    result = {}
    for pair in props[property_name].split():
        key, value = pair.split('=')
        if key in result:
            raise ValueError(f'duplicate probe key {key}')
        result[key] = value.split('/')
    return result, dict(source=verification['source_before'], xml=run['xml_sha256'], binary=run['binary_sha256'])


def parse_effects(fields):
    effects = []
    pending = None
    for sub in fields:
        tag, data = sub['name'], sub['payload']
        if tag == 'EFID':
            if pending or len(data) != 4:
                raise ValueError('unpaired EFID')
            pending = data
        if tag == 'EFIT':
            code, _, area, duration, delivery, _ = struct.unpack('<4s5I', data)
            if code != pending:
                raise ValueError('EFIT code mismatch')
            effects.append(dict(code=code.decode('ascii'), delivery=('self', 'touch', 'target')[delivery],
                                area=bool(area), timed=bool(duration), scripted=False, script_id=None))
            pending = None
        if tag == 'SCIT':
            if pending or not effects or effects[-1]['scripted']:
                raise ValueError('orphan script effect')
            effects[-1]['scripted'] = True
            effects[-1]['script_id'] = reader._u32(data, 0)
    if pending:
        raise ValueError('missing EFIT')
    return effects


def melee_candidate(codes, soul_trap):
    """Necessary code combinations in prepareWeaponEnchantment. Magnitudes etc. can narrow these."""
    elements = {'FIDG', 'FRDG', 'SHDG'}
    if soul_trap:
        return True
    if len(codes) == 1:
        return codes[0] in elements
    if len(codes) in (2, 3) and 'SEFF' in codes:
        return bool(elements.intersection(codes)) and (len(codes) == 2 or bool({'ABHE', 'ABSP'}.intersection(codes)))
    return len(codes) == 2 and set(codes) in (
        {'DGHE', 'WKMA'}, {'FIDG', 'TURN'}, {'FIDG', 'DGSP'}, {'ABSK', 'SLNC'})


def script_binding(script, scripts, definitions):
    if script in ('-', 'null'):
        return script
    if script in scripts:
        return 'record'
    _, owner, local = script.split(':')
    tag = definitions[owner].get(int(local, 16))
    if tag and tag != 'SCPT':
        return f'wrong-type-{tag}'
    return 'deleted' if tag else 'unresolved'


def inventory(official, probe):
    definitions, items, links, offers = {}, {}, {}, set()
    scripts = set()
    tags = set(KINDS) | set(ITEMS) | {'MGEF', 'NPC_', 'BOOK', 'WEAP', 'AMMO', 'ARMO', 'CLOT', 'SCPT'}
    for tag, key, plugin, _, fields in official.records(tags):
        def ref(field):
            return reader._stable_key(plugin, reader._u32(field['payload'], 0), official.masters[plugin])

        if tag == 'SCPT':
            scripts.add(key)
            continue
        editor = string(fields, 'EDID')
        if tag == 'MGEF':
            if editor in definitions:
                raise ValueError(f'duplicate effect definition {editor}')
            definitions[editor] = key
            continue
        if tag == 'NPC_':
            ai = reader._first(fields, 'AIDT')
            if ai and reader._u32(ai['payload'], 4) & 0x800:  # ESM::NPC::Spells
                offers.update(ref(s) for s in reader._all(fields, 'SPLO'))
            continue
        if tag in ('BOOK', 'WEAP', 'AMMO', 'ARMO', 'CLOT'):
            enchant = reader._first(fields, 'ENAM')
            link = ref(enchant) if enchant else 'null'
            data = reader._first(fields, 'DATA')['payload']
            if tag == 'WEAP':
                weapon_type = reader._u32(data, 0)
                kind = {4: 'staff', 5: 'bow'}.get(weapon_type, 'melee')
            elif tag == 'BOOK':
                if not data[0] & 1:
                    continue
                kind = 'scroll'
            else:
                kind = {'AMMO': 'ammo', 'ARMO': 'armor', 'CLOT': 'clothing'}[tag]
            if kind != 'staff' and link == 'null':
                continue
            links[key] = link if link != 'null' else '-'
        elif tag in KINDS:
            header = reader._first(fields, 'SPIT' if tag == 'SPEL' else 'ENIT')
            kind = KINDS[tag][reader._u32(header['payload'], 0)]
        else:
            kind = ITEMS[tag]
        effects = parse_effects(fields)
        if kind in ('ammo', 'melee', 'armor', 'clothing'):
            result, operations = 'unprobed', ''
        else:
            result, operations = probe.pop(key)
        if len(operations) != len(effects) or set(operations) - set('TI-'):
            raise ValueError(f'{key}: typed effect inventory disagrees with independent reader')
        items[key] = dict(key=key, plugin=plugin, editor=editor, kind=kind, named=bool(string(fields, 'FULL')),
                          script=bool(reader._first(fields, 'SCRI')), result=result, effects=effects, ops=operations)
    if probe:
        raise ValueError(f'orphan probe keys {len(probe)}')
    uses, samples, paths = Counter(), {}, Counter()
    items_table, counts, sites = [], defaultdict(Counter), []
    for item in items.values():
        item['codes'] = ' '.join(effect['code'] for effect in item['effects'])
    for key, item in sorted(items.items()):
        kind, result = item['kind'], item['result']
        effects = item.pop('effects')
        item['merchant'] = kind == 'spell' and key in offers and item['named'] and bool(effects)
        link = item['enchantment'] = links.get(key, '-')
        if link in items:
            target = items[link]
            item['codes'] = target['codes']
            if kind == 'melee':
                candidate = melee_candidate(item['codes'].split(), target['result'] == 'soul-trap')
                result = item['result'] = 'candidate' if candidate else 'outside-profile'
            elif kind == 'ammo':
                result = item['result'] = 'excluded-by-playback'
            elif kind in ('armor', 'clothing'):
                result = item['result'] = target['result']
        item['method'] = ('source' if kind in ('ammo', 'melee') else
                          'linked-enchantment' if kind in ('armor', 'clothing') else
                          'operations-only' if result == 'unprobed' else 'resolver')
        item['next'] = ('E1' if kind in ('staff', 'ammo', 'bow', 'melee', 'strike', 'staff-enchantment') else
                        'E4' if kind in ('apparel', 'clothing', 'armor', 'mixture', 'ingredient', 'sigil') else
                        'E7' if kind == 'disease' else 'E3')
        if item['plugin'] == 'DLCSpellTomes.esp' and result == 'no-delivery':
            item['next'] = 'C2'
        items_table.append(item)
        counts[kind][result] += 1
        for effect, op in zip(effects, item['ops'], strict=True):
            raw = effect.pop('script_id')
            script = '-' if raw is None else reader._stable_key(item['plugin'], raw, official.masters[item['plugin']])
            binding = script_binding(script, scripts, official.definitions)
            code = effect['code']
            samples.setdefault(code, key + ' ' + item['editor'])
            uses[code, op] += 1
            paths[code, kind, effect['delivery'], op] += 1
            sites.append(dict(key=key, kind=kind, operation=op, **effect, script=script, binding=binding))
    rows = []
    for code in sorted(set(definitions) | set(samples)):
        total = sum(uses[code, op] for op in 'TI-')
        status = 'operation' if uses[code, 'T'] else 'instant' if uses[code, 'I'] else 'unmatched' if total else 'unused'
        if code in ('REAN', 'LOCK'):
            status = 'missing'
        rows.append(dict(feature=code, uses=total, implementation=status, definition=definitions.get(code, '-'),
                         shared=uses[code, 'T'], instant=uses[code, 'I'], outside_both=uses[code, '-'],
                         example=samples.get(code, '-'), next='E3',
                         note='Check delivery, recipients, stacking, expiry and persistence'))
    delivery = [dict(code=c, kind=k, delivery=d, operation=op, uses=n)
                for (c, k, d, op), n in sorted(paths.items())]
    staves = Counter()
    for item in items_table:
        if item['kind'] == 'staff' and item['result'] == 'no-staff':
            staves['unenchanted' if not item['codes'] else 'script-context' if item['script']
                   or 'SEFF' in item['codes'] else 'unscripted'] += 1
    metadata = dict(staff_rejections=staves, unresolved_links=sum(v != '-' and v not in items for v in links.values()),
                    script_bindings=Counter(s['binding'] for s in sites if s['scripted']),
                    script_records=len({s['script'] for s in sites if s['binding'] == 'record'}),
                    plugins=official.plugins, by_kind=counts, definitions=len(definitions), used_codes=len(samples),
                    without_definition=sorted(samples.keys()-definitions.keys()),
                    scripted=sum(s['scripted'] for s in sites), area=sum(s['area'] for s in sites),
                    operations=Counter(s['operation'] for s in sites),
                    delivery=Counter(s['delivery'] for s in sites),
                    merchant=Counter(i['result'] for i in items_table if i['merchant']))
    return rows, metadata, {'sources': items_table, 'delivery': delivery, 'entries': sites}


def run(data, output, evidence):
    probe, provenance = read_probe(evidence)
    rows, metadata, tables = inventory(Official(data), probe)
    metadata['probe'] = provenance
    return report(output, 'effects', rows, metadata, sources=[Path(__file__), PROBE,
        ROOT / 'games/oblivion/rules/magicapplication.cpp', ROOT / 'games/oblivion/world/altarcasting.cpp',
        ROOT / 'games/oblivion/mechanics/effects.cpp', ROOT / 'games/oblivion/world/magicitems.cpp',
        ROOT / 'games/oblivion/mechanics/melee.cpp', ROOT / 'games/oblivion/mechanics/playback.cpp',
        ROOT / 'games/oblivion/world/oblivioncombatdata.cpp'], tables=tables)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--evidence', type=Path, required=True, help='verified InstalledOblivionResolvers directory')
    args = parser.parse_args()
    run(args.data, args.output, args.evidence)
