#!/usr/bin/env python3
"""Reconcile logical TES4 subrecords, esmtool skip telemetry and engine store registration."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re

from oblivion_coverage import MANIFEST, ROOT, compat, reader, records
from oblivion_features import Official, report, reviews

TOOL = ROOT / 'apps/esmtool/tes4.cpp'
STORE = ROOT / 'apps/openmw/mwworld/esmstore.hpp'
ALLOW = MANIFEST.parent / 'tes4_skipped_subrecords.json'


# Initial consumer to check for fields without a narrower reviewed task.
OWNERS = {tag: owner for owner, tags in {
    'F1': 'DIAL INFO PACK PGRD ROAD SBSP', 'F4': 'CONT FLOR KEYM LVLI MISC',
    'F5': 'ACHR ACRE ACTI CELL DOOR REFR', 'D3': 'FACT', 'D6': 'QUST SCPT',
    'E1': 'AMMO ARMO CREA CSTY NPC_ WEAP', 'E2': 'LVLC', 'E3': 'LVSP MGEF SPEL',
    'E4': 'ALCH APPA ENCH INGR SGST SLGM', 'E5': 'SKIL', 'E6': 'BSGN CLAS RACE',
    'G1': 'ANIO FURN IDLE', 'G2': 'CLOT EYES HAIR', 'G3': 'CLMT LIGH WTHR',
    'G4': 'EFSH WATR', 'G5': 'GRAS LAND LTEX REGN STAT TREE WRLD', 'G6': 'SOUN',
    'G7': 'BOOK LSCR', 'H9': 'GLOB GMST TES4',
}.items() for tag in tags.split()}


def registration(tags, tool, stores):
    # Where both are present the first template is the TES4 branch. LSCR uses
    # a raw tool decoder but a distinct typed loader in the runtime.
    registered = set(re.findall(r'Store<ESM4::(\w+)>', stores))
    result = {'TES4': ('header', 'header')}
    for tag in tags - {'TES4'}:
        case = tool.split('case ESM4::REC_' + tag + ':', 1)[1].split('case ESM4::REC_', 1)[0]
        decoder = re.search(r'readTypedRecord<ESM4::(\w+)>', case)[1]
        runtime = 'LoadScreen' if tag == 'LSCR' else decoder
        result[tag] = (decoder, runtime if runtime in registered else '-')
    return result


def field_status(store, count, size, skipped, skipped_size):
    if skipped > count or skipped_size > size:
        raise ValueError('more skipped than authored')
    if store == '-':
        return 'no-store'
    if skipped:
        return 'skipped' if (count, size) == (skipped, skipped_size) else 'partial'
    return 'header' if store == 'header' else 'reader'


def audit(official, esmtool):
    counts, calls, sizes = Counter(), Counter(), Counter()
    for plugin in official.plugins:
        result = compat.audit_plugin(esmtool, official.data / plugin, ROOT, True)
        census = result.get('census')
        if not result['parse_passed'] or not census or census['exit_code'] or census['unsupported_records']:
            raise ValueError(f'{plugin}: failed independent reader census')
        for name, count in census['parsed_record_counts'].items():
            counts[plugin, name] = count
        for feature, stats in census['skipped_subrecord_counts'].items():
            calls[feature] += stats['calls']
            sizes[feature] += stats['bytes']
    return counts, calls, sizes


def run(data, esmtool, output):
    official = Official(data)
    independent, calls, sizes = audit(official, esmtool)
    allowed = {r['record'] + '/' + r['subrecord']: r['reason'] for r in json.loads(ALLOW.read_text())['allowed']}
    revisions, winning, deleted, headers = Counter(), Counter(), Counter(), Counter()
    fields, active, byte_count = Counter(), Counter(), Counter()
    examples, variants = {}, defaultdict(Counter)
    discarded = []

    def collect(tag, key, plugin, subs, live):
        for field in subs:
            pair = tag + '/' + field['name']
            size = len(field['payload'])
            fields[pair] += 1
            byte_count[pair] += size
            if live:
                active[pair] += 1
                if pair == 'LVLC/LVLO' and size == 8:
                    discarded.append(dict(feature=pair, key=key, plugin=plugin, size=size, next='E2'))
                if pair in calls:
                    variants[pair][size] += 1
                if pair not in examples:
                    examples[pair] = f'{key} {plugin}'

    for plugin in official.plugins:
        header = next(records((data / plugin).read_bytes(), plugin, {'TES4'}))
        collect('TES4', 'header', plugin, header[-1], True)
        headers['TES4'] += 1
    for tag, key, plugin, _, subs, flags, latest in official.records(history=True):
        revisions[plugin, tag] += 1
        headers[tag] += 1
        if latest:
            winning[tag] += 1
            deleted[tag] += bool(flags & reader.DELETED_FLAG)
        collect(tag, key, plugin, subs, latest and not flags & reader.DELETED_FLAG)
    if revisions != independent:
        raise ValueError(f'header census mismatch: {revisions-independent} / {independent-revisions}')
    if calls.keys() - fields.keys():
        raise ValueError('skip telemetry outside the field inventory')
    decoder = registration(headers.keys(), TOOL.read_text(), STORE.read_text())
    reviewed = reviews('fields')
    records_table = [dict(tag=tag, revisions=total, winning=winning[tag], tombstones=deleted[tag],
                          active=winning[tag]-deleted[tag], esmtool=decoder[tag][0], store=decoder[tag][1],
                          pairs=sum(k.startswith(tag + '/') for k in fields), next=OWNERS[tag])
                     for tag, total in sorted(headers.items()) if tag != 'TES4']
    rows = []
    for pair, n in fields.items():
        tag = pair.split('/')[0]
        tool, store = decoder[tag]
        status = field_status(store, n, byte_count[pair], calls[pair], sizes[pair])
        if pair == 'LVLC/LVLO' and discarded:
            status = 'partial'
        if pair in reviewed and reviewed[pair]['implementation'] != status:
            raise ValueError(f'{pair} review disagrees with loader: {status}')
        bounds = status == 'skipped' and pair.split('/')[1].startswith('MO')
        rows.append(dict(feature=pair, uses=active[pair], all_revisions=n,
                         priority='P3' if bounds else 'P2', next='G2' if bounds else OWNERS[tag], all_bytes=byte_count[pair],
                         skip_calls=calls[pair], skip_bytes=sizes[pair], implementation=status,
                         esmtool=tool, store=store, example=examples.get(pair, '-'),
                         note=allowed.get(pair, 'Unlisted skip') if calls[pair] else
                         'Verify downstream use. Loader or store presence alone establishes no semantics.'))
    lengths = [dict(feature=k, payload_size=size, active=count)
               for k, v in sorted(variants.items()) for size, count in sorted(v.items())]
    metadata = dict(plugins=official.plugins, esmtool_sha256=compat.sha256(esmtool),
                    families=len(records_table), record_revisions=sum(revisions.values()),
                    record_keys=sum(winning.values()), deleted=sum(deleted.values()),
                    header_fields=sum(n for k, n in active.items() if k.startswith('TES4/')),
                    all_fields=sum(fields.values()), skips=sum(calls.values()), skip_bytes=sum(sizes.values()),
                    skipped_pairs=len(calls), discarded=len(discarded), allowed_without_skip=sorted(allowed.keys()-calls.keys()),
                    unlisted=sorted(calls.keys()-allowed.keys()))
    return report(output, 'fields', rows, metadata,
                  sources=[Path(__file__), TOOL, STORE, STORE.with_suffix('.cpp'), ALLOW, Path(reader.__file__),
                           Path(compat.__file__), *sorted((ROOT / 'components/esm4').glob('load*.cpp'))],
                  tables={'records': records_table, 'skip-payload-sizes': lengths, 'discarded': discarded})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.data, args.esmtool, args.output)
