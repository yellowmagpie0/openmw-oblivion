"""Publish a local chapter index after rechecking the campaign's save chain."""
import base64
from html import escape
import json
from pathlib import Path

from verify_isles_roundtrip import digest

SCENES = {
    'shadowhunt': ('Shadowhunt', 'shadowhunt', 'Ocheeva awards the enchanted bow and hands over Roderick’s poison.'),
    'gardens': ('Elven Gardens', 'hard', 'Bendu picks the lock to Lorkmir’s house.'),
    'faelian': ('A private visit', 'faelian', 'Bendu waits for Faelian inside the house.'),
    'augusta': ('The innkeeper', 'clue-02f878', 'Voice of the Emperor persuades Augusta to share what she knows.'),
    'atraena': ('Atraena’s secret', 'clue-02f879', 'Atraena points Bendu toward Lorkmir’s house.'),
    'talos': ('The Tiber Septim Hotel', 'hotel', 'Bendu seeks information about Faelian.'),
    'payment': ('Eliminator', 'eliminator', 'Vicente awards Cruelty’s Heart. Bendu declines his offer of vampirism.'),
    'orders': ('Ocheeva’s orders', 'orders', 'The Lonely Wanderer begins.'),
    'antidote': ('The antidote', 'antidote', 'Motierre wakes in the undercroft and joins Bendu.'),
    'escort': ('Safe at the Gray Mare', 'safe', 'The two reach the inn alive.'),
    'witness': ('A convincing death', 'briefing', 'Hides-His-Heart witnesses the ruse and survives.'),
    'chorrol': ('The Assassinated Man', 'house', 'Bendu reaches Motierre’s house with the blade and antidote.'),
    'scales': ('The Scales of Pitiless Justice', 'scales', 'Vicente awards the Scales and sends Bendu to Chorrol.'),
    'prison': ('Past the guards', 'prison', 'The prison cells lie ahead.'),
    'dreth': ('An old acquaintance', 'dreth', 'Bendu kills Valen Dreth and escapes without killing a guard.'),
    'drain': ('The prison sewer', 'sewer', 'The sewer key opens the way back beneath the prison.'),
    'sewers': ('Behind the gate', 'gate', 'Bendu picks the lock on the sewer gate.'),
    'crossing': ('Into the dungeon', None, 'Bendu reaches the Imperial Prison.'),
    'sufferthorn': ('A promotion', 'sufferthorn', 'Bendu earns Sufferthorn, the rank of Slayer and a sewer key.'),
    'accident': ('Loose fastenings', 'fastenings', 'The mounted head falls. Gromm survives.'),
    'offer': ('Accidents Happen', 'accident', 'Vicente names Baenlin as the next target.'),
    'cellar': ('Back in Bruma', None, 'Bendu scouts the cellar entrance.'),
    'recruitment': ('A visitor in Bruma', 'visitor', 'Lucien offers the Blade of Woe.'),
    'road': ('Along the Green Road', None, 'From Bay Roan Stables to the Inn of Ill Omen on foot.'),
    'rufio': ('The second visit', 'password', 'After Rufio’s death Lucien reveals the password.'),
    'sanctuary': ('The color of night', 'riddle', 'The Black Door opens. Ocheeva welcomes Bendu to the family.'),
    'family': ('A Watery Grave', 'first-contract', 'Vicente offers the first Sanctuary contract.'),
    'boarding': ('Among the cargo', 'crate', 'Bendu hides in a crate bound for the Marie Elena.'),
    'captain': ('The captain’s cabin', 'captain', 'The journal records the captain’s death and Bendu escapes.'),
    'report': ('The Black Band', 'black-band', 'Vicente rewards the kill. Blood of the Damned begins.'),
}


def publish(out, chapters, source):
    previous = digest(source)
    rows = []
    scenes = []
    for name, expected in chapters.items():
        directory = out / name
        info = json.loads((directory / 'verified.json').read_text())
        if info['chapter'] != name or info['input_sha256'] != previous:
            raise ValueError(f'Broken input chain at {name}')
        events = [json.loads(line) for line in (directory / 'events.jsonl').read_text().splitlines()]
        saves = [e for e in events if e['event'] == 'save-complete' and Path(e['save']).stem != 'Autosave']
        if not expected or [Path(e['save']).stem for e in saves] != expected:
            raise ValueError(f'Unexpected saves at {name}')
        for event in saves:
            path = Path(event['save']).resolve()
            if not path.is_relative_to(directory / 'userdata') or digest(path) != event['save_sha256']:
                raise ValueError(f'Checkpoint changed at {name}')
        previous = info['sha256']
        if previous != saves[-1]['save_sha256'] or (directory / info['save']).resolve() != path:
            raise ValueError(f'Broken output chain at {name}')
        rows.append(dict(chapter=name, input_sha256=info['input_sha256'], sha256=previous, saves=expected))
        title, image, caption = SCENES[name]
        photo = ''
        if image:
            data = base64.b64encode((directory / (image + '.png')).read_bytes()).decode()
            photo = f'<img src="data:image/png;base64,{data}" alt="{escape(title)}">'
        scenes.append(f'<section><small>{len(rows):02} / {escape(name)}</small><h2>{escape(title)}</h2>'
                      f'{photo}<p>{escape(caption)}</p><details><summary>{escape(" · ".join(expected))}</summary>'
                      f'<code>SHA-256 {previous}</code></details></section>')
    count = sum(len(entry['saves']) for entry in rows)
    page = f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Dark Brotherhood | Unattended playthrough</title>
<style>
body{{max-width:920px;padding:4vw;margin:auto;background:#171414;color:#eee6db;font:19px/1.55 Georgia,serif}}
h1,h2{{margin:.2em 0 .6em;font-weight:normal}}h1{{font-size:clamp(36px,6vw,65px)}}
section{{margin-top:2em;padding-top:1.5em;border-top:1px solid #60463d}}
small,summary,code{{font:14px/1.5 monospace;color:#dfb788;overflow-wrap:anywhere}}
small{{letter-spacing:.15em;text-transform:uppercase}}summary{{cursor:pointer}}img{{width:100%;display:block}}
</style><main><small>Oblivion · Bendu Olo</small><h1>Dark Brotherhood</h1>
<p>{len(rows)} verified chapters · {count} checkpoints · Difficulty −100</p>
{''.join(scenes)}</main></html>"""
    (out / 'index.html').write_text(page, encoding='utf-8')
    (out / 'results.json').write_text(json.dumps(dict(passed=True, chapters=rows), indent=2) + '\n')
