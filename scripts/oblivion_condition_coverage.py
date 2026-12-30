#!/usr/bin/env python3
"""Count binary TES4 conditions by function and evaluation path in the official load."""
from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path
import re

from oblivion_coverage import ROOT, reader, string
from oblivion_features import Official, report, reviews
import oblivion_script_coverage as scripts

GAME = ROOT / 'games/oblivion'
ESM = ROOT / 'components/esm4'
AI = GAME / 'mechanics/oblivionai.cpp'
QUEST = GAME / 'mechanics/oblivionquestguidance.cpp'
TARGET = GAME / 'ui/questguidance.cpp'
NATIVE = GAME / 'rules/native_condition_functions.inc'
LOOKUP = ESM / 'oblivioncondition.hpp'
ENUM = ESM / 'script.hpp'
FACTION = GAME / 'rules/factionrules.hpp'
PATHS = {'INFO': ('dialogue',), 'QUST-dialogue': ('dialogue',), 'QUST-entry': ('journal',),
         'QUST-target': ('marker',), 'PACK': ('loaded', 'unloaded'), 'IDLE': ('dialogue', 'native-idle')}


def conditions(tag, fields):
    context = 'QUST-dialogue' if tag == 'QUST' else tag
    for sub in fields:
        name, data = sub['name'], sub['payload']
        if tag == 'QUST':
            context = {'INDX': 'unassigned', 'QSDT': 'QUST-entry', 'QSTA': 'QUST-target'}.get(name, context)
        if name in ('CTDA', 'CTDT'):
            if context not in PATHS or len(data) != (24 if name == 'CTDA' else 20):
                raise ValueError(f'unexpected {context} {name} {len(data)}')
            yield context, reader._u32(data, 8) & 0xffff, data[0], name


def between(text, start, end):
    offset = text.index(start)
    return text[offset:text.index(end, offset)]


def dispatch():
    names = LOOKUP.read_text()
    ids = {key: int(n) for key, n in re.findall(r'\b(\w+)\s*=\s*(\d+);?', ENUM.read_text() + names)}
    labels = {ids[key]: label for key, label in re.findall(r'{ (\w+), "([^"]+)"', names)}
    native = {int(n): (name, callback == 'true') for name, callback, n in re.findall(
        r'{"([^"]+)", (true|false), [^}]+}, // (\d+)', NATIVE.read_text())}

    def branches(text):
        direct = {ids[symbol] for symbol in re.findall(r'ESM4::(?:OblivionCondition::)?(FUN_\w+|\w+)', text)
                  if symbol in ids and (symbol.startswith('FUN_') or 'OblivionCondition::' + symbol in text)}
        matched = set(re.findall(r'function == "(\w+)"', text))
        return direct | {i for i, name in labels.items() if name in matched}

    ai = AI.read_text()
    flags = FACTION.read_text()
    loaded = branches(between(ai, 'OblivionAiService::conditionContext(', '::recordDailyCompletion(') + flags)
    unloaded = branches(between(ai, 'OblivionAiService::unloadedConditionContext(', 'OblivionAiService::now(') + flags)
    dialogue = loaded | branches(between(ai, '::evaluateDialogueConditions(', '::evaluateNativeIdleConditions('))
    idle = branches(between(ai, '::evaluateNativeIdleConditions(', '::playerRealmCondition('))
    idle.update(i for i in loaded if i in native and native[i][0] == labels.get(i))
    journal = branches(between(QUEST.read_text(), 'NativeConditionEvaluationContext questConditionContext(',
                               'return context;'))
    marker = journal | branches(between(TARGET.read_text(), 'const auto journalContext =', 'const auto inPlayerCell'))
    return native, labels, {'loaded': loaded, 'unloaded': unloaded, 'dialogue': dialogue,
                            'native-idle': idle, 'journal': journal | idle, 'marker': marker}


def inventory(official):
    native, labels, paths = dispatch()
    counts, layouts, modifiers, examples = Counter(), Counter(), Counter(), {}
    unmatched = []
    for tag, key, plugin, _, fields in official.records({'PACK', 'INFO', 'IDLE', 'QUST'}):
        for ordinal, (context, fn, flags, layout) in enumerate(conditions(tag, fields)):
            layouts[layout] += 1
            counts[fn, context] += 1
            for mask in (1, 2, 4):
                modifiers[fn, mask] += bool(flags & mask)
            if any(fn not in paths[path] for path in PATHS[context]):
                quest = reader._first(fields, 'QSTI')
                parent = reader._stable_key(plugin, reader._u32(quest['payload'], 0),
                                            official.masters[plugin]) if quest else '-'
                unmatched.append(dict(feature=native.get(fn, (str(fn),))[0], context=context, key=key,
                                      plugin=plugin, editor=string(fields, 'EDID'), ordinal=ordinal,
                                      flags=flags, dialogue_quest=parent))
            if (fn, context) not in examples:
                examples[fn, context] = f'{key} {plugin} {string(fields, "EDID")} #{ordinal}'
    rows, contexts = [], []
    for fn in sorted({i for i, _ in counts}):
        feature, callback = native.get(fn, (str(fn), None))
        sites = []
        for context, routes in PATHS.items():
            if not counts[fn, context]:
                continue
            missing = [path for path in routes if fn not in paths[path]]
            sites.append(dict(feature=feature, context=context, uses=counts[fn, context],
                              paths=' '.join(routes), unmatched=' '.join(missing) or '-',
                              example=examples[fn, context]))
        contexts.extend(sites)
        missing = sum(row['unmatched'] != '-' for row in sites)
        any_branch = any(fn in paths[path] for row in sites for path in PATHS[row['context']])
        status = 'branch' if not missing else 'partial' if any_branch else 'missing'
        rows.append(dict(feature=feature, code=fn, lookup=labels.get(fn, '-'), native_callback=callback,
                         uses=sum(site['uses'] for site in sites), implementation=status, contexts=len(sites),
                         unmatched=missing, or_flags=modifiers[fn, 1], target_flags=modifiers[fn, 2],
                         global_flags=modifiers[fn, 4], example=sites[0]['example']))
    return rows, contexts, layouts, unmatched


def dialogue_traces(logs, functions):
    statuses = ('value', 'missing-context', 'unsupported', 'failed')
    chapters, traces, skipped = [], [], []
    for receipt, path in logs:
        chapters.append(receipt)
        counts, examples = Counter(), {}
        with path.open('rb') as lines:
            for i, line in enumerate(lines, 1):
                if b'] Native dialogue condition: ' in line:
                    match = re.search(rb'function=(\d+) .*?status=(\d+)', line)
                    if not match:
                        raise ValueError(f'unknown dialogue trace at {path}:{i}')
                    key = functions[int(match[1])], statuses[int(match[2])]
                    counts[key] += 1
                    examples.setdefault(key, i)
                elif b'] Skipping native dialogue response with unresolved condition: ' in line:
                    skipped.append(dict(info=line.split()[-1].decode(), log=receipt['log'], line=i))
        traces.extend(dict(feature=name, status=status, log=receipt['log'], first=examples[name, status], labels=n)
                      for (name, status), n in sorted(counts.items()))
    return dict(chapters=chapters, traces=traces, skipped=skipped)


def run(data, output, campaigns=None):
    official = Official(data)
    rows, contexts, layouts, unmatched = inventory(official)
    by_context = Counter()
    for row in contexts:
        by_context[row['context']] += row['uses']
    metadata = dict(plugins=official.plugins, layouts=layouts, by_context=by_context, contexts=len(contexts), unmatched_sites=len(unmatched),
                    unmatched_contexts=sum(r['unmatched'] != '-' for r in contexts))
    reviewed = reviews('conditions')
    for site in unmatched:
        site['next'] = 'G1' if site['context'] == 'IDLE' else reviewed[site['feature']]['next']
    tables = {'contexts': contexts, 'unmatched': unmatched}
    if campaigns:
        tables.update(dialogue_traces(scripts.campaign_logs(campaigns), {r['code']: r['feature'] for r in rows}))
        values, errors = Counter(), Counter()
        for trace in tables['traces']:
            counts = values if trace['status'] == 'value' else errors
            counts[trace['feature']] += trace['labels']
        for row in rows:
            row.update(values=values[row['feature']], non_values=errors[row['feature']])
        known = {name for name, review in reviewed.items() if review['evidence'] != 'unknown'}
        metadata.update(value_functions=len(values), value_traces=sum(values.values()),
                        non_values=errors, skipped=len(tables['skipped']),
                        neither=len(rows) - len(known | values.keys() | errors.keys()))
    return report(output, 'conditions', rows, metadata,
                  sources=[Path(__file__), Path(scripts.__file__), ESM / 'aiconditions.hpp', AI, QUEST, TARGET, NATIVE, LOOKUP, ENUM, FACTION,
                           GAME / 'rules/aiconditions.cpp', ESM / 'loadqust.cpp'],
                  tables=tables)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--campaigns', type=Path, help='Optional private campaign journal root')
    args = parser.parse_args()
    run(args.data, args.output, args.campaigns)
