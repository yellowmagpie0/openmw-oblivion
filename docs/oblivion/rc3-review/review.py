"""Render a local, read-only review of the fork's merge with the pinned RC3 commit.

Run from the repository root. No checkout, index, branch or working file is changed.
The conflict labels are human judgements for two snapshots, never resolution rules.
"""
import argparse
import re
import subprocess
from html import escape
from pathlib import Path

BEFORE = 'a38a26a8efd95254c5ba46ea2784704bce47466d'
REVIEWED = '954652ee2285c2d23ccbd979e6f17ee7a05927b7'
RC3 = 'e1f80dc736788f1c8443705168f4ae11a1327800'
HERE = Path(__file__).resolve().parent
MARKERS = re.compile(r'^<<<<<<< [^\n]*\n(.*?)^=======\n(.*?)^>>>>>>> [^\n]*$', re.M | re.S)


def git(*args):
    return subprocess.check_output(['git', *args], text=True)


def trial(revision):
    result = subprocess.run(['git', '-c', 'merge.conflictStyle=merge', 'merge-tree',
                             '--write-tree', '--name-only', revision, RC3], capture_output=True, text=True)
    if result.returncode not in (0, 1) or not result.stdout.strip():
        raise RuntimeError(result.stderr or 'No merge tree returned')
    tree, *files = result.stdout.partition('\n\n')[0].splitlines()
    if result.returncode and not files:
        raise ValueError('Expected a list of unmerged paths')
    conflicts = {}
    for path in files:
        content = git('show', tree + ':' + path)
        sides = MARKERS.findall(content)
        if not sides or len(sides) != content.count('<<<<<<< '):
            raise ValueError(f'Inspect unsupported conflict manually in {path}')
        conflicts[path] = sides
    return conflicts


def annotations(lines, before, reviewed):
    decisions = {}
    for line in lines:
        path, old, new, *note = line.split('\t')
        if path in decisions or len(note) > 1:
            raise ValueError(path)
        for labels, snapshot in ((old, before), (new, reviewed)):
            expected = len(snapshot.get(path, []))
            if not (re.fullmatch('[MR]{%d}' % expected, labels) if expected else labels == '-'):
                raise ValueError(f'Check labels for {path}')
        if 'R' in old + new and not note:
            raise ValueError(f'Missing review note for {path}')
        decisions[path] = (old.strip('-'), new.strip('-'), ''.join(note))
    if set(decisions) != set(before) | set(reviewed):
        raise ValueError('Conflict inventory differs from the pinned review')
    return decisions


def classify(path, sides, reviewed, decisions):
    # Ordinal labels are valid only if every conflict in this file still matches.
    if not sides:
        return "", decisions.get(path, ("", "", ""))[2]
    if sides != reviewed.get(path, []):
        return '?' * len(sides), 'The conflict text changed. Review this file again.'
    _, labels, note = decisions.get(path, ('', '', ''))
    return labels, note


def stats(conflicts, labels):
    sizes = [sum(side.count('\n') for side in pair) for pairs in conflicts.values() for pair in pairs]
    return [sum('R' in flags or '?' in flags for flags in labels.values()),
            sum(len(flags) - flags.count('M') for flags in labels.values()),
            len(conflicts), len(sizes), sum(sizes), max(sizes, default=0), sum(n > 100 for n in sizes)]


def comparison(label, old, new):
    width = 100 * new / max(old, new, 1)
    return f'''<div class="metric">{label}<strong>{old:,} → {new:,}</strong>
        <div class="track"><div style="width:{width:.2f}%"></div></div></div>'''


def file_row(path, sides, previous, labels, note):
    count = len(labels) - labels.count('M')
    badge = f'{count} to review' if count else ('Mechanical' if sides else 'Cleared')
    parts = [f'<details data-count="{count}" data-path="{escape(path)}">',
             f'<summary><b>{escape(path)}</b> <span>{previous} → {len(sides)}</span> <em>{badge}</em></summary>',
             f'<p>{escape(note)}</p>' if note else '']
    for n, ((ours, theirs), label) in enumerate(zip(sides, labels, strict=True), 1):
        tag = {'R': 'Review', 'M': 'Mechanical', '?': 'Unreviewed'}[label]
        parts.append(f'<section class="{label}"><h4>Block {n} · {tag}</h4><div class="pair">')
        for name, code in [('Fork', ours), ('RC3', theirs)]:
            parts.append(f'<div><small>{name}</small><pre>{escape(code) or "∅"}</pre></div>')
        parts.append('</div></section>')
    return ''.join(parts) + '</details>'


def render(before, reviewed, current, decisions, revision):
    labels = {path: classify(path, sides, reviewed, decisions)[0] for path, sides in current.items()}
    orig = stats(before, {p: record[0] for p, record in decisions.items()})
    now = stats(current, labels)
    names = ['Files needing review', 'Blocks needing review', 'All files', 'All blocks',
             'Lines on both sides', 'Largest block in lines', 'Blocks over 100 lines']
    metrics = ''.join(comparison(*row) for row in zip(names, orig, now, strict=True))
    paths = sorted(set(before) | set(current), key=lambda p: (-len(labels.get(p, '').replace('M', '')), p))
    rows = ''.join(file_row(p, current.get(p, []), len(before.get(p, [])),
                            *classify(p, current.get(p, []), reviewed, decisions)) for p in paths)
    template = (HERE / 'template.html').read_text()
    return template.replace('@@REV@@', revision[:10]).replace('@@METRICS@@', metrics).replace('@@ROWS@@', rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--revision', default='HEAD')
    args = parser.parse_args()
    revision = git('rev-parse', '--verify', '--end-of-options', args.revision + '^{commit}').strip()
    before, reviewed = trial(BEFORE), trial(REVIEWED)
    decisions = annotations((HERE / 'review.tsv').read_text().splitlines(), before, reviewed)
    current = reviewed if revision == REVIEWED else trial(revision)
    args.output.write_text(render(before, reviewed, current, decisions, revision))


if __name__ == '__main__':
    main()
