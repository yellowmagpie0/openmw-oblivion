#!/usr/bin/env python3
"""Offline official Oblivion inventory. Keep the joined reports under build/."""
from __future__ import annotations

import argparse
import csv
import hashlib
import struct
import subprocess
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


def records(data, plugin, tags=None, start=0, end=None, cell=None):
    """Walk TES4 like the M14 reader, retaining flags and skipping unwanted payloads."""
    end = len(data) if end is None else end
    while start < end:
        if end - start < reader.RECORD_HEADER_SIZE:
            raise ValueError(f'{plugin} truncated header at {start}')
        name, size, flags, raw, _ = struct.unpack_from('<4sIIII', data, start)
        tag = name.decode('ascii')
        body = start + reader.RECORD_HEADER_SIZE
        finish = start + size if tag == 'GRUP' else body + size
        if finish > end or finish < body:
            raise ValueError(f'{plugin} invalid {tag} bounds at {start}')
        if tag == 'GRUP':
            # In a group header the flag and ID slots are the label and group type.
            parent = flags if raw in reader.CELL_CHILD_GROUPS else cell
            yield from records(data, plugin, tags, body, finish, parent)
        elif tags is None or tag in tags:
            payload = reader._payload(data, body, size, flags, plugin, tag)
            yield tag, raw, flags, cell, reader._subrecords(payload, plugin, tag)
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


def load_base(path):
    data = path.read_bytes()
    if data[:4] != b'TES4':
        raise ValueError('missing TES4 header')
    rows = {}
    for tag, raw, flags, cell, fields in records(data, path.name, {'QUST'}):
        if not raw or raw >> 24:
            raise ValueError(f'invalid base quest ID {raw:x}')
        key = reader._stable_key(path.name, raw, [])
        if key in rows:
            raise ValueError(f'duplicate quest {key}')
        rows[key] = quest(key, path.name, flags, fields)
    return rows, dict(name=path.name, sha256=hashlib.sha256(data).hexdigest(), quests=len(rows))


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
    return dict(total=len(rows), unnamed=sum(not row['named'] for row in rows),
                no_editor=sum(not row['editor'] for row in rows), deleted=sum(row['deleted'] for row in rows),
                unreviewed=sum(row['reason'] == 'unreviewed' for row in rows), **counts)


def inventory(data, output):
    quests, source = load_base(data / 'Oblivion.esm')
    manifest = MANIFEST / 'Oblivion.esm.tsv'
    rows = join(quests, read_table(manifest))
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    summary = dict(revision=revision, tool_sha256=compat.sha256(Path(__file__)), manifest_sha256=compat.sha256(manifest),
                   plugins=[source], **totals(rows))
    output.mkdir(parents=True)
    write_table(output / 'quests.tsv', rows)
    compat.write_json(output / 'summary.json', summary)
    return summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True, help='installed Oblivion Data directory')
    parser.add_argument('--output', type=Path, required=True, help='new local evidence directory')
    args = parser.parse_args()
    print(inventory(args.data, args.output))
