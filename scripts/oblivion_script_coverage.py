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

from oblivion_coverage import MANIFEST, ROOT, compat, scan_plugin
from oblivion_features import report

HOST = ROOT / 'games/oblivion/scripts/oblivionscriptmanager.cpp'
LOCK = MANIFEST.parent / 'm6_obscript_count_lock.json'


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
                missing.append(dict(feature=name, site=site))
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


def run(data, esmtool, output):
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    rows, missing = command_rows(corpus, overrides, HOST.read_text())
    metadata.update(all_calls=sum(r['all_revisions'] for r in rows),
                    all_condition=sum(r['all_condition'] for r in rows),
                    all_command=sum(r['all_command'] for r in rows))
    return report(output, 'commands', rows, metadata, sources=[Path(__file__), HOST, LOCK],
                  tables={'missing-calls': missing})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.data, args.esmtool, args.output)
