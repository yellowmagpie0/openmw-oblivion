"""Shared table and evidence checks for the offline Oblivion feature inventories."""
from __future__ import annotations

from collections import Counter
from pathlib import Path
import subprocess

from oblivion_coverage import DOCS, MANIFEST, ROOT, compat, read_table, write_table


def reviews(family):
    """A row may address several space-separated features with the same disposition."""
    result = {}
    for row in read_table(MANIFEST / f'{family}.tsv'):
        if None in row or None in row.values() or not all(row.values()):
            raise ValueError(f'{family}: malformed row {row}')
        reference = row['reference']
        if reference != '-' and not (DOCS / reference.split('#')[0]).is_file():
            raise ValueError(f'{family}: missing evidence {reference}')
        if row['evidence'] != 'unknown' and reference == '-':
            raise ValueError(f'{family}: evidence needs a source')
        for feature in row.pop('features').split():
            if feature in result:
                raise ValueError(f'{family}: duplicate review {feature}')
            result[feature] = row
    return result


def summarize(rows):
    result = {'distinct': len(rows), 'uses': sum(r['uses'] for r in rows)}
    for column in ('implementation', 'evidence', 'priority'):
        counts, uses = Counter(), Counter()
        for row in rows:
            counts[row[column]] += 1
            uses[row[column]] += row['uses']
        result[column] = dict(counts)
        result[column + '_uses'] = dict(uses)
    return result


def report(output, family, rows, metadata, *, sources, tables=None):
    """Write one row per distinct feature. Leave unreviewed behavior explicitly unknown."""
    reviewed = reviews(family)
    rows.sort(key=lambda r: r['feature'])
    if not rows or len({row['feature'] for row in rows}) != len(rows):
        raise ValueError(f'{family}: empty or duplicate feature inventory')
    for row in rows:
        if row['uses'] < 0:
            raise ValueError(f'{family}: negative usage')
        row.setdefault('priority', 'P2')
        row.setdefault('next', 'H9')
        row.setdefault('evidence', 'unknown')
        row.setdefault('reference', '-')
        row.setdefault('note', 'Verify reachable behavior and persistence')
        review = reviewed.pop(row['feature'], {})
        if review.get('implementation') == 'missing' and row['implementation'] != 'missing':
            raise ValueError(f"{family}: review stale for {row['feature']}")
        row.update(review)
    if reviewed:
        raise ValueError(f'{family}: orphan reviews {sorted(reviewed)}')
    files = [Path(__file__), ROOT / 'scripts/oblivion_coverage.py', MANIFEST / f'{family}.tsv', *sources]
    summary = dict(family=family, revision=subprocess.check_output(
        ['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
        source_sha256={str(path.resolve().relative_to(ROOT)): compat.sha256(path) for path in files},
        **metadata, **summarize(rows))
    output.mkdir(parents=True)
    write_table(output / f'{family}.tsv', rows)
    for name, table in (tables or {}).items():
        if table:
            write_table(output / f'{name}.tsv', table)
    compat.write_json(output / 'summary.json', summary)
    print(family, summarize(rows))
    return summary
