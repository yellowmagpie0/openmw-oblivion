#!/usr/bin/env python3
"""Compare official ObScript entry blocks with production event senders."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re

import obscript_reference as reference
from oblivion_features import ROOT, report, reviews
from oblivion_script_coverage import HOST, LOCK, campaign_logs, compile_corpus, current, trace_lines, unit_site

GAME = ROOT / 'games/oblivion'
PHASE = GAME / 'scripts/phase.cpp'
AI = GAME / 'mechanics/oblivionai.cpp'

# Require a producer, not an entry-point lookup or a scheduled test input.
# Each anchor represents one path. Additional senders may exist.
PRODUCERS = {
    'object/gamemode': (PHASE, 'dispatchObjectEvent(ptr, frameEvent)'),
    'object/menumode': (PHASE, 'dispatchObjectEvent(ptr, frameEvent)'),
    'quest/gamemode': (PHASE, 'dispatchQuestScripts(frameEvent)'),
    'quest/menumode': (PHASE, 'dispatchQuestScripts("menumode", menu)'),
    'object/onactivate': (HOST, 'dispatchObjectEvent(self, "onactivate"'),
    'object/onadd': (HOST, 'dispatchInventoryEvent(actor, item, "onadd"'),
    'object/ondeath': (PHASE, 'event->mActor, "ondeath"'),
    'object/ondrop': (HOST, 'dispatchInventoryEvent(player, item, "ondrop"'),
    'object/onequip': (HOST, 'dispatchInventoryEvent(actor, item, "onequip"'),
    'object/onunequip': (HOST, 'execute(program, owner, owner, "onunequip"'),
    'object/onhit': (HOST, 'dispatchObjectEvent(target, "onhit"'),
    'object/onhitwith': (HOST, 'dispatchObjectEvent(target, "onhitwith"'),
    'object/onload': (PHASE, 'dispatchObjectEvent(ptr, "onload"'),
    'object/onmagiceffecthit': (GAME / 'mechanics/spellcasting.cpp', 'hit.mTarget, "onmagiceffecthit"'),
    'object/onactorequip': (AI, 'dispatchObjectEvent(expected.mActor, "onactorequip"'),
    'object/onpackagechange': (AI, '? "onpackagechange"'),
    'object/onpackagestart': (AI, ': "onpackagestart"'),
    'object/onpackagedone': (AI, '? "onpackagedone"'),
    'object/onreset': (GAME / 'scripts/gate.cpp', 'dispatchObjectEvent(key, "onreset"'),
    'object/onstartcombat': (GAME / 'scripts/worldcommands.cpp', 'dispatchObjectEvent(owner, "onstartcombat"'),
    'object/ontrigger': (PHASE, '{ "ontrigger", "ontriggeractor" }'),
    'object/ontriggeractor': (PHASE, '{ "ontrigger", "ontriggeractor" }'),
    'quest-result/__result': (HOST, 'execute(program, quest, quest, "__result"'),
    'dialogue-result/__result': (HOST, 'execute(program, info, keyFor(actor), "__result"'),
    **{'effect/scripteffect' + suffix.lower(): (HOST, 'execute(program, key.mContext, key.mContext, sScriptEffect' + suffix)
       for suffix in ('Start', 'Update', 'Finish')},
}


def entries(unit):
    ast = reference.Parser(reference.tokenize(unit['source'])).parse()
    events = [block['event'].lower() for block in ast['blocks']]
    if events != re.findall(r'(?m)^\s*begin\s+(\w+)', unit['source'].lower()):
        raise ValueError(f"{unit['id']}: block declarations disagree")
    for event, block in zip(events, ast['blocks']):
        yield event, len(block['arguments']), bool(block['body'])
    if ast['stray']:
        yield '__result', 0, True


def event_traces(logs):
    # The host intentionally omits per-frame GameMode, MenuMode and ScriptEffectUpdate.
    chapters, traces, totals = [], [], Counter()
    for receipt, path in logs:
        chapters.append(receipt)
        counts, first = Counter(), {}
        for i, msg in trace_lines(path):
            if not msg.startswith('dispatch '):
                continue
            match = re.search(r' event=(\w+) unit=(\S+) ', msg)
            if not match:
                raise ValueError(f'unknown dispatch trace at {path}:{i}')
            event, unit = match.groups()
            key = (unit, event)
            counts[key] += 1
            first.setdefault(key, i)
        traces.extend(dict(unit=unit, event=event, log=receipt['log'], first=first[unit, event], dispatches=n)
                      for (unit, event), n in sorted(counts.items()))
        totals.update(counts)
    return dict(chapters=chapters, traces=traces), totals


def event_rows(units, overrides, traces=None, bindings=None):
    files = {p: p.read_text() for p, _ in PRODUCERS.values()}
    if ('? "onpackagedone" : event' not in files[HOST]
            or 'gameMode ? "gamemode" : "menumode"' not in files[PHASE]):
        raise ValueError('review changed event dispatch')
    sites, counts, empty, unmatched = defaultdict(list), Counter(), Counter(), []
    for unit in units:
        blocks = list(entries(unit))
        winning = current(unit, overrides)
        if winning and not blocks:
            empty[unit['context']] += 1
        for ordinal, (event, args, body) in enumerate(blocks):
            feature = unit['context'] + '/' + ('onpackagedone' if event == 'onpackageend' else event)
            counts[feature] += 1
            if bindings is not None:
                bindings[unit['id'], feature.split('/')[1]] = 'winner' if winning else 'superseded'
            if winning:
                site = dict(feature=feature, event=event, unit=unit_site(unit), ordinal=ordinal, args=args, body=body)
                sites[feature].append(site)
                if feature not in PRODUCERS:
                    unmatched.append(site)
    rows = []
    for feature, n in sorted(counts.items()):
        records = sites[feature]
        source = '-'
        if feature in PRODUCERS:
            path, anchor = PRODUCERS[feature]
            line = files[path].count('\n', 0, files[path].index(anchor)) + 1
            source = f'{path.relative_to(ROOT)}:{line}'
        keys = {(r['unit'].split()[0], feature.split('/')[1]) for r in records}
        coverage = {'units': len(keys)}
        if traces is not None:
            coverage.update(traced_units=len(keys & traces.keys()), dispatches=sum(traces[k] for k in keys))
        status = 'branch' if source != '-' else 'unmatched'
        if feature in {'object/onalarm', 'object/onsell', 'object/ontriggermob'}:
            status = 'missing'
        rows.append(dict(feature=feature, uses=len(records), all_revisions=n,
                         filtered=sum(r['args'] > 0 for r in records), multiple=sum(r['args'] > 1 for r in records),
                         empty_body=sum(not r['body'] for r in records),
                         end_alias=sum(r['event'] == 'onpackageend' for r in records),
                         implementation=status, source=source,
                         example=records[0]['unit'] if records else '-', **coverage))
    return rows, empty, unmatched


def run(data, esmtool, output, campaigns=None):
    corpus, overrides, metadata = compile_corpus(data, esmtool)
    tables, traces = event_traces(campaign_logs(campaigns)) if campaigns else ({}, None)
    bindings = {}
    rows, empty, unmatched = event_rows(corpus['units'], overrides, traces, bindings)
    reviewed = reviews('events')
    for site in unmatched:
        site['next'] = reviewed[site['feature']]['next']
    tables['unmatched'] = unmatched
    if traces is not None:
        history = Counter()
        for trace in tables['traces']:
            trace['combined'] = bindings.get((trace['unit'], trace['event']), 'unknown')
            history[trace['combined']] += trace['dispatches']
        if history['winner'] != sum(r['dispatches'] for r in rows):
            raise ValueError('event trace join mismatch')
        metadata.update(trace_pairs=sum(bool(r['traced_units']) for r in rows),
                        event_units=sum(r['units'] for r in rows), traced_event_units=sum(r['traced_units'] for r in rows),
                        dispatches=sum(traces.values()),
                        dispatch_bindings=history)
    metadata.update(no_entries=empty, all_entries=sum(r['all_revisions'] for r in rows),
                    explicit_blocks=sum(r['uses'] for r in rows if '/__result' not in r['feature']),
                    normalized_events=len({r['feature'].split('/')[1] for r in rows}))
    files = sorted({p for p, _ in PRODUCERS.values()})
    return report(output, 'events', rows, metadata, tables=tables,
                  sources=[Path(__file__), Path(reference.__file__), ROOT / 'scripts/oblivion_script_coverage.py',
                           LOCK, *files])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--esmtool', type=Path, default=ROOT / 'build/esmtool')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--campaigns', type=Path, help='Optional private campaign journal root')
    args = parser.parse_args()
    run(args.data, args.esmtool, args.output, args.campaigns)
