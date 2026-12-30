#!/usr/bin/env python3
"""Join compiled official ObScript calls to the current host dispatch and reviewed evidence."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import subprocess
import tempfile

from oblivion_coverage import MANIFEST, ROOT, compat, read_table, scan_plugin
from oblivion_features import report, reviews

HOST = ROOT / 'games/oblivion/scripts/oblivionscriptmanager.cpp'
LOCK = MANIFEST.parent / 'm6_obscript_count_lock.json'
SITES = MANIFEST / 'command-sites.tsv'


def handlers(source):
    # The VM passes the lowered name through unchanged. The host also dispatches
    # four pairs of faction commands by suffix. Console and CTDA names do not count.
    begin = source.index('OblivionScriptManager::call(')
    end = source.index('throw ObScript::RuntimeError("OBSV100"', begin)
    dispatched = {}
    for match in re.finditer(r'\bname == "([a-z0-9_]+)"|\{"(pc\w+)", ESM4::FactionFlag', source[begin:end]):
        line = source.count('\n', 0, begin + match.start()) + 1
        for name in ([match[1]] if match[1] else ['get' + match[2], 'set' + match[2]]):
            dispatched.setdefault(name, line)
    return dispatched, source.count('\n', 0, end) + 1


def current(unit, overrides):
    _, owner, local = unit['owner'].split(':')
    return overrides.get((owner, int(local, 16)), owner) == unit['plugin'].casefold()


def unit_site(unit):
    return unit['id'] + (' ' + unit['editor_id'] if unit['editor_id'] else '')


def site_owners(corpus, overrides, dispatch, sites=SITES):
    """Route shared missing commands by the owning record when consequences differ."""
    missing = {(u['owner'], u['editor_id']) for u in corpus['units'] if current(u, overrides)
               and any(c['name'] not in dispatch for c in u['static_calls'])}
    result = {}
    for row in read_table(sites):
        key = row['key']
        if key in result or (key, row['editor']) not in missing or not row['reason']:
            raise ValueError(f'duplicate or stale missing command site {key}')
        result[key] = row['next']
    return result


def command_rows(corpus, overrides, source):
    dispatch, error = handlers(source)
    counts, sites = Counter(), defaultdict(list)
    missing = []
    for unit in corpus['units']:
        winning = current(unit, overrides)
        for call in unit['static_calls']:
            name = call['name'].lower()
            counts[name] += 1
            if not winning:
                continue
            site = f"{unit_site(unit)} {call['event']} L{call['line']}"
            sites[name].append(site)
            if name not in dispatch:
                # Lexical order, not a claim about which branch will execute.
                later = [other['name'] for other in unit['static_calls']
                         if other['line'] > call['line'] and other['entry_point'] == call['entry_point']]
                missing.append(dict(feature=name, site=site, later_calls=' '.join(later[:3]) or '-'))
    roles = {row['name']: row for row in corpus['coverage']}
    if counts != Counter({n: r['command_uses'] + r['condition_uses'] for n, r in roles.items()}):
        raise ValueError('static calls and compiler roles disagree')
    rows = []
    for name, role in roles.items():
        # Prefer a base call site, retaining revision, stage, ordinal, event and line.
        example = min(sites[name], key=lambda s: not s.startswith('content:oblivion.esm:'), default='-')
        rows.append(dict(feature=name, uses=len(sites[name]), all_revisions=counts[name],
                         all_command=role['command_uses'], all_condition=role['condition_uses'],
                         implementation='branch' if name in dispatch else 'missing',
                         source=f'{HOST.relative_to(ROOT)}:{dispatch.get(name, error)}', example=example))
    return rows, missing


def compile_corpus(data, esmtool):
    order = compat.OFFICIAL_PLUGIN_ORDER
    lock = json.loads(LOCK.read_text())
    definitions, overrides, plugins = {}, {}, {}
    for name, expected in zip(order, lock['plugins'], strict=True):
        _, source = scan_plugin(data / name, definitions, overrides)
        plugins[name] = source['sha256']
        if name != expected['name'] or expected['sha256'] != source['sha256']:
            raise ValueError(f'{name}: input differs from M6 fingerprint')
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / 'obscript.json'
        subprocess.run([esmtool, 'obscript', path, *(data / p for p in order)], check=True)
        corpus = json.loads(path.read_text())
    if (corpus['frontend_failures'] or corpus['corpus_fingerprint'] != lock['aggregate']['corpus_fingerprint']
            or corpus['unit_count'] != len(corpus['units'])
            or len({unit['id'] for unit in corpus['units']}) != corpus['unit_count']):
        raise ValueError('invalid or changed official script corpus')
    metadata = dict(plugins=plugins, esmtool_sha256=compat.sha256(esmtool),
                    corpus=corpus['corpus_fingerprint'], units=corpus['unit_count'],
                    winning_units=sum(current(u, overrides) for u in corpus['units']),
                    m6_registry_names=lock['aggregate']['coverage_entries'], registry_names=len(corpus['coverage']))
    return corpus, overrides, metadata


JOURNALS = ('main-journal-69', 'brotherhood-journal-20', 'fighters-journal-9')


def campaign_logs(root, journals=JOURNALS):
    """Only the successful chapter roots named in the frozen development journals."""
    for journal in journals:
        path = root / journal / 'results.json'
        result = json.loads(path.read_text())
        if not result['passed']:
            raise ValueError(f'{journal}: incomplete journal')
        fingerprint = compat.sha256(path)
        for chapter in result['chapters']:
            subdir = Path(chapter['run']) / chapter['chapter']
            candidates = [root / prefix / subdir for prefix in ('', 'ctest/campaign-tests', 'ctest-guilds/campaign-tests')]
            folder, = [p for p in candidates if (p / 'verified.json').is_file()]
            check = json.loads((folder / 'verified.json').read_text())
            if any(chapter[field] != check[field] for field in ('chapter', 'difficulty', 'input_sha256', 'sha256')):
                raise ValueError(f'{subdir}: journal and verification differ')
            log = folder / 'process.log'
            yield dict(journal=journal, journal_sha256=fingerprint, chapter=chapter['chapter'],
                       difficulty=chapter['difficulty'], log=str(log.relative_to(root)), log_sha256=compat.sha256(log)), log


def trace_lines(path):
    with path.open('rb') as stream:
        for i, line in enumerate(stream, 1):
            if b'] M7 ObScript: ' in line:
                yield i, line.partition(b'] M7 ObScript: ')[2].decode(errors='replace').strip()


def command_traces(logs, names):
    """A printed operation is weaker than a checked result. Do not include arbitrary text from logs."""
    chapters, traces, deferred = [], [], []
    for receipt, path in logs:
        chapters.append(receipt)
        counts, first = Counter(), {}
        for i, msg in trace_lines(path):
            name = msg.partition(' ')[0]
            if name in ('activate-script', 'activate-default'):
                name = 'activate'
            if name in names:
                counts[name] += 1
                first.setdefault(name, i)
            elif match := re.fullmatch(r'deferred command=(\w+) unit=(\S+)', msg):
                deferred.append(dict(feature=match[1], unit=match[2], log=receipt['log'], line=i))
        traces.extend(dict(feature=name, log=receipt['log'], first=first[name], labels=count)
                      for name, count in sorted(counts.items()))
    return dict(chapters=chapters, traces=traces, deferred=deferred)


def run(data, esmtool, output, campaigns=None):
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    rows, missing = command_rows(corpus, overrides, HOST.read_text())
    metadata.update(all_calls=sum(r['all_revisions'] for r in rows),
                    all_condition=sum(r['all_condition'] for r in rows),
                    all_command=sum(r['all_command'] for r in rows))
    reviewed = reviews('commands')
    for row in rows:
        name = row['feature']
        if name in reviewed and (reviewed[name]['implementation'] == 'missing') != (row['implementation'] == 'missing'):
            raise ValueError(f'{name}: command review disagrees with host')
    owners = site_owners(corpus, overrides, handlers(HOST.read_text())[0])
    for gap in missing:
        gap['next'] = owners.get(gap['site'].partition('@')[0], reviewed[gap['feature']]['next'])
    tables = {'missing-calls': missing}
    if campaigns:
        tables.update(command_traces(campaign_logs(campaigns), {r['feature'] for r in rows}))
        counts = Counter()
        for trace in tables['traces']:
            counts[trace['feature']] += trace['labels']
        known = {name for name, review in reviewed.items() if review['evidence'] != 'unknown'}
        metadata.update(chapters=len(tables['chapters']), labels=sum(counts.values()), traced=len(counts),
                        trace_only=len(counts.keys() - known), neither=len(rows) - len(counts.keys() | known),
                        deferred=Counter(r['feature'] for r in tables['deferred']))
        for row in rows:
            row['trace_labels'] = counts[row['feature']]
    return report(output, 'commands', rows, metadata, sources=[Path(__file__), HOST, LOCK, SITES], tables=tables)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--campaigns', type=Path, help='Optional private root of the three archived campaign journals')
    args = parser.parse_args()
    run(args.data, args.esmtool, args.output, args.campaigns)
