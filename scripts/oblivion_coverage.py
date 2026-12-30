#!/usr/bin/env python3
"""Offline official Oblivion inventory. Keep the joined reports under build/."""
from __future__ import annotations

import argparse
import csv
import hashlib
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

import oblivion_compat as compat
import tes4_m14_audit as reader

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / 'scripts/data/oblivion_compat/coverage'
DOCS = ROOT / 'docs/oblivion'
CATEGORIES = ('playable', 'helper', 'internal', 'deleted', 'unknown')
EVIDENCE = ('outcome', 'progress', 'observed', 'unknown')
REVIEW = ('key', 'editor', 'category', 'reason', 'evidence', 'reference', 'result', 'gap', 'next')


def records(data, plugin, tags=None, start=0, end=None, cell=None, headers=False):
    """Walk TES4 like the M14 reader, retaining flags and skipping unwanted payloads."""
    end = len(data) if end is None else end
    while start < end:
        if end - start < reader.RECORD_HEADER_SIZE:
            raise ValueError(f'{plugin} truncated header at {start}')
        name, size, flags, raw, _ = struct.unpack_from('<4sIIII', data, start)
        tag = sys.intern(name.decode('ascii'))
        body = start + reader.RECORD_HEADER_SIZE
        finish = start + size if tag == 'GRUP' else body + size
        if finish > end or finish < body:
            raise ValueError(f'{plugin} invalid {tag} bounds at {start}')
        if tag == 'GRUP':
            # In a group header the flag and ID slots are the label and group type.
            parent = flags if raw in reader.CELL_CHILD_GROUPS else cell
            yield from records(data, plugin, tags, body, finish, parent, headers)
        elif tags is None or tag in tags:
            payload = reader._payload(data, body, size, flags, plugin, tag)
            yield tag, raw, flags, cell, reader._subrecords(payload, plugin, tag)
        elif headers:
            yield tag, raw, flags, cell, None
        start = finish


def string(fields, tag):
    sub = reader._first(fields, tag)
    return sub['payload'].split(b'\0', 1)[0].decode('cp1252', 'replace') if sub else ''


def quest(key, plugin, flags, fields):
    stages, completion = [], []
    for sub in fields:
        if sub['name'] == 'INDX':
            stages.append(int.from_bytes(sub['payload'], 'little'))
        if sub['name'] == 'QSDT' and sub['payload'][0] & 1:
            completion.append(stages[-1])
    return dict(key=key, winner=plugin, editor=string(fields, 'EDID'), deleted=bool(flags & reader.DELETED_FLAG),
                named=bool(string(fields, 'FULL')), script=bool(reader._first(fields, 'SCRI')),
                stages=' '.join(map(str, stages)), complete_entries=' '.join(map(str, completion)),
                journals=sum(bool(sub['payload'].rstrip(b'\0')) for sub in reader._all(fields, 'CNAM')),
                targets=len(reader._all(fields, 'QSTA')))


def owner_for(tag, raw, source, masters, definitions):
    """Mirror FormKeyIndex::resolveRecordHeader, including ESP index-zero locals."""
    index, local = raw >> 24, raw & 0xffffff
    if not local:
        raise ValueError(f'invalid {source} {tag} ID {raw:x}')
    if index < len(masters) and definitions[masters[index]].get(local) == tag:
        return masters[index]
    return source


def scan_plugin(path, definitions, overrides):
    data = path.read_bytes()
    if data[:4] != b'TES4':
        raise ValueError(f'{path.name} missing TES4 header')
    source = path.name.casefold()
    stream = records(data, path.name, {'TES4', 'QUST'}, headers=True)
    header = next(stream)[-1]
    masters = [reader._decode_string(m['payload']).casefold() for m in reader._all(header, 'MAST')]
    if source in definitions or len(masters) != len(set(masters)) or not set(masters) <= definitions.keys():
        raise ValueError(f'{source} duplicate plugin or missing/duplicate master: {masters}')
    local_types = definitions[source] = {}
    counts, replaced, deleted = Counter(), Counter(), Counter()
    quests = {}
    for tag, raw, flags, cell, fields in stream:
        local = raw & 0xffffff
        owner = owner_for(tag, raw, source, masters, definitions)
        counts[tag] += 1
        if flags & reader.DELETED_FLAG:
            deleted[tag] += 1
        if owner == source:
            if local in local_types:
                raise ValueError(f'duplicate local form {source}:{local:06x}')
            local_types[local] = tag
        else:
            if overrides.get((owner, local)) == source:
                raise ValueError(f'duplicate override {source}:{local:06x}')
            overrides[owner, local] = source
            replaced[tag] += 1
        if tag == 'QUST':
            key = f'content:{owner}:{local:06x}'
            quests[key] = quest(key, path.name, flags, fields)
    if len(local_types) + sum(replaced.values()) != sum(counts.values()):
        raise ValueError(f'{source} record count mismatch')
    return quests, dict(name=path.name, sha256=hashlib.sha256(data).hexdigest(), masters=masters,
                        records=sum(counts.values()), new=len(local_types), overrides=sum(replaced.values()),
                        deleted=sum(deleted.values()), by_type=counts, overrides_by_type=replaced,
                        deleted_by_type=deleted, quests=len(quests), overridden_quests=replaced['QUST'])


def read_table(path):
    with path.open(encoding='utf-8', newline='') as stream:
        yield from csv.DictReader(stream, delimiter='\t')


def write_table(path, rows):
    with path.open('w', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter='\t', lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def join(quests, reviews):
    reviewed = {}
    for review in reviews:
        key = review['key']
        if tuple(review) != REVIEW or None in review.values():
            raise ValueError(f'malformed review {key}')
        if key in reviewed or key not in quests or quests[key]['editor'] != review['editor']:
            raise ValueError(f'duplicate, orphan or stale review {key}')
        if review['category'] not in CATEGORIES or not review['reason'] or not review['next'] or not review['gap']:
            raise ValueError(f'incomplete classification {key}')
        if (review['category'] == 'deleted') != quests[key]['deleted']:
            raise ValueError(f'deletion mismatch {key}')
        known = review['evidence'] != 'unknown'
        if review['evidence'] not in EVIDENCE or known != bool(review['reference']) or known != bool(review['result']):
            raise ValueError(f'incomplete evidence {key}')
        if known and not (DOCS / review['reference'].split('#')[0]).is_file():
            raise ValueError(f'missing evidence {key}')
        reviewed[key] = review
    rows = []
    for key, record in sorted(quests.items()):
        review = reviewed.get(key, dict(category='unknown', reason='unreviewed', evidence='unknown',
                                        reference='', result='', gap='classification and route', next='A2'))
        rows.append(dict(record, **review, implementation='unknown' if review['evidence'] == 'unknown'
                         else 'observed scope only'))
    return rows


def totals(rows):
    counts = {}
    for field, options in [('category', CATEGORIES), ('evidence', EVIDENCE)]:
        values = Counter(row[field] for row in rows)
        counts[field] = {name: values[name] for name in options}
        if sum(counts[field].values()) != len(rows):
            raise ValueError(f'unaccounted {field}')
    playable = [r for r in rows if r['category'] == 'playable']
    return dict(total=len(rows), playable_evidence=Counter(r['evidence'] for r in playable),
                next_checkpoint=Counter(r['next'] for r in rows), unnamed=sum(not row['named'] for row in rows),
                no_editor=sum(not row['editor'] for row in rows), deleted=sum(row['deleted'] for row in rows),
                unreviewed=sum(row['reason'] == 'unreviewed' for row in rows), **counts)


def plugin_names(through):
    order = compat.OFFICIAL_PLUGIN_ORDER
    return order[:order.index(through) + 1]


def tome_rows(path, masters, definitions, overrides):
    """Spell Tomes has no quest. Join BOOK scripts to the referenced spell and direct distribution."""
    source = path.name.casefold()
    books, scripts, lists, containers = {}, {}, {}, {}
    tags = {'BOOK', 'SCPT', 'LVLI', 'CONT', 'NPC_', 'CREA'}
    for tag, raw, flags, _, fields in records(path.read_bytes(), path.name, tags):
        local = raw & 0xffffff
        owner = owner_for(tag, raw, source, masters, definitions)
        if flags & reader.DELETED_FLAG or overrides.get((owner, local), owner) != source:
            continue
        key = f'content:{owner}:{local:06x}'
        if tag == 'BOOK':
            script = reader._first(fields, 'SCRI')
            books[key] = string(fields, 'EDID'), reader._stable_key(path.name, reader._u32(script['payload'], 0), masters)
        elif tag == 'SCPT':
            spells = set()
            for link in reader._all(fields, 'SCRO'):
                ref = reader._u32(link['payload'], 0)
                plugin = masters[ref >> 24] if ref >> 24 < len(masters) else source
                if definitions[plugin].get(ref & 0xffffff) == 'SPEL':
                    spells.add(reader._stable_key(path.name, ref, masters))
            scripts[key] = spells
        else:
            table, field, offset = (lists, 'LVLO', 4) if tag == 'LVLI' else (containers, 'CNTO', 0)
            for part in reader._all(fields, field):
                target = reader._stable_key(path.name, reader._u32(part['payload'], offset), masters)
                table.setdefault(target, []).append(key)
    rows = []
    for key, (editor, script) in sorted(books.items()):
        if len(scripts.get(script, ())) != 1:
            raise ValueError(f'{key} expected one spell reference on {script}')
        spell, = scripts[script]
        rows.append(dict(key=key, editor=editor, script=script, spell=spell, list_uses=len(lists.get(key, ())),
                         lists=' '.join(lists.get(key, [])), inventories=' '.join(containers.get(key, [])), next='C1'))
    return rows


def inventory(data, output, through='Oblivion.esm'):
    definitions, overrides, winners, manifests = {}, {}, {}, {}
    sources = []
    for name in plugin_names(through):
        quests, source = scan_plugin(data / name, definitions, overrides)
        sources.append(source)
        manifest = MANIFEST / f'{name}.tsv'
        reviews = []
        if manifest.exists():
            manifests[name] = compat.sha256(manifest)
            reviews = read_table(manifest)
        for row in join(quests, reviews):
            key = row['key']
            earlier = winners.get(key)
            row['history'] = (earlier['history'] + ' > ' if earlier else '') + name
            winners[key] = row
    rows = [row for key, row in sorted(winners.items())]
    if len(rows) != sum(src['quests'] - src['overridden_quests'] for src in sources):
        raise ValueError('winning quest count mismatch')
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    summary = dict(revision=revision, tool_sha256=compat.sha256(Path(__file__)), manifest_sha256=manifests,
                   plugins=sources, record_keys=sum(map(len, definitions.values())),
                   record_revisions=sum(src['records'] for src in sources), **totals(rows))
    summary['by_winner'] = {src['name']: totals([r for r in rows if r['winner'] == src['name']])
                            for src in sources}
    tome_plugin = 'DLCSpellTomes.esp'
    tomes = []
    if tome_plugin.casefold() in definitions:
        masters = next(src['masters'] for src in sources if src['name'] == tome_plugin)
        tomes = tome_rows(data / tome_plugin, masters, definitions, overrides)
        summary['tomes'] = dict(books=len(tomes), spells=len({row['spell'] for row in tomes}),
                                listed=sum(bool(row['lists']) for row in tomes),
                                list_uses=sum(row['list_uses'] for row in tomes))
    output.mkdir(parents=True)
    if tomes:
        write_table(output / 'tomes.tsv', tomes)
    write_table(output / 'quests.tsv', rows)
    compat.write_json(output / 'summary.json', summary)
    return summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True, help='installed Oblivion Data directory')
    parser.add_argument('--output', type=Path, required=True, help='new local evidence directory')
    parser.add_argument('--through', choices=compat.OFFICIAL_PLUGIN_ORDER, default='Oblivion.esm',
                        help='stop at this plugin in the M2 order (default base only)')
    args = parser.parse_args()
    report = inventory(args.data, args.output, args.through)
    print({k: report[k] for k in ('record_keys', 'record_revisions', 'total', 'category', 'evidence', 'unreviewed')})
