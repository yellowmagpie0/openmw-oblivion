"""Build the offline Oblivion content review from its Markdown register and baseline Git tree."""

from functools import cache
import json
from pathlib import Path
import re
import subprocess


ROOT = Path(__file__).resolve().parents[1]
BASE = '80f4e31dc5'


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT, text=True, encoding='utf-8')


@cache
def source(path):
    return git('show', f'{BASE}:{path}').splitlines()


@cache
def history(commit):
    if not re.fullmatch('[0-9a-f]{10}', commit):
        raise ValueError(commit)
    return git('show', '-s', '--format=%as %s', commit).strip()


def locations(field):
    for path, ranges in re.findall(r'`([^:]+):([0-9,-]+)`', field):
        lines = source(path)
        for span in ranges.split(','):
            start, _, end = span.partition('-')
            first, last = int(start), int(end or start)
            if not 1 <= first <= last <= len(lines):
                raise ValueError(f'{path}:{span}')
            yield path, span, '\n'.join(line.strip() for line in lines[first - 1:last])


def cases(register):
    for section in register.split('\n### ')[1:]:
        heading, body = section.split('\n', 1)
        number, title = heading.split(' · ', 1)
        fields = dict(re.findall(r'^- (\w+) — (.+)$', body, re.MULTILINE))
        commits = re.findall(r'`([^`]+)`', fields['History'])
        entry = dict(id=number, title=title, course=fields['Area'], status=fields['Type'],
                     why=fields['Finding'], fix=fields['Approach'], check=fields['Replay'],
                     src=list(locations(fields['Source'])), hist={h: history(h) for h in commits})
        if not entry['src'] or not entry['hist']:
            raise ValueError(f'Missing evidence for {number}')
        if 'Evidence' in fields:
            entry['evidence'] = fields['Evidence']
        yield entry


def main():
    register = (ROOT / 'docs/oblivion/CONTENT-DEPENDENCIES.md').read_text(encoding='utf-8')
    template = (ROOT / 'scripts/data/oblivion_compat/content_review.html.in').read_text(encoding='utf-8')
    rows = list(cases(register))
    if not rows or len({row['id'] for row in rows}) != len(rows):
        raise ValueError('Missing or duplicate case IDs')
    data = json.dumps(rows, ensure_ascii=False).replace('<', r'\u003c')
    page = template.replace('BASE_HERE', BASE).replace('DATA_HERE', data)
    output = ROOT / 'build/content-audit/review.html'
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(page, encoding='utf-8')
    print(output)


if __name__ == '__main__':
    main()
