import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import run_oblivion_campaigns as campaigns
from oblivion_compat import validate_scenario_manifest
from verify_noon_inscription import form


def quest(key, stage, running):
    return dict(quest=key, stage=stage, running=running)


class CampaignTest(unittest.TestCase):
    def test_isolated_scenarios(self):
        for name in campaigns.SEEDS:
            with self.subTest(name=name):
                scenario = campaigns.manifest(name)
                validate_scenario_manifest(scenario)
                self.assertTrue(scenario['xvfb'])
                self.assertNotIn('OPENMW_OBSCRIPT_EVENTS', scenario['environment'])
                self.assertIn('--load-savegame={input_save}', scenario['command'])
                self.assertEqual(scenario['actions'][-1]['type'], 'assert_file')

    def test_expanded_master_voice_and_sound_archives(self):
        for name in campaigns.SEEDS:
            with self.subTest(name=name):
                cfg = next(f['content'] for f in campaigns.manifest(name)['files']
                           if f['path'] == 'config/openmw.cfg').splitlines()
                for archive in ('Sounds', 'Voices'):
                    self.assertEqual(cfg.count(f'fallback-archive=DLCShiveringIsles - {archive}.bsa'), 1)
                self.assertEqual('content=DLCShiveringIsles.esp' in cfg, name.startswith('isles-'))

    def test_guidance_cannot_deadlock_active_frame_observer(self):
        actions = campaigns.manifest("brotherhood")["actions"]
        close = next(i for i, action in enumerate(actions) if action["type"] == "mouse_click")
        active = next(i for i, action in enumerate(actions) if action.get("pattern") == "Roundtrip player active")
        self.assertLess(close, active)

    def test_armor_requires_transition_and_complete_set(self):
        inventory = []
        armor = quest(campaigns.QUEST, 20, True)
        state = dict(quests=[quest(form(0x2A38F), 100, False), armor],
                     player=dict(inventory=inventory, cell=form(0x2C17B)))
        campaigns.check_main(state, finished=False)
        with self.assertRaises(ValueError):
            campaigns.check_main(state, finished=True)
        armor.update(stage=30, running=False)
        with self.assertRaises(ValueError):
            campaigns.check_main(state, finished=True)
        inventory.extend(dict(base=form(item), count=1) for item in campaigns.HEAVY)
        campaigns.check_main(state, finished=True)
        with self.assertRaises(ValueError):
            campaigns.check_main(state, finished=False)

    def test_listener_requires_greeting_and_new_assignment(self):
        state = dict(quests=[quest(campaigns.MOTHER, 60, True), quest(campaigns.WHISPERS, 0, False)],
                     player=dict(cell=campaigns.SANCTUARY, inventory=[dict(base=form(0x918FF), count=1)]),
                     spoken_dialogue_infos=[])
        campaigns.check_brotherhood(state, finished=False)
        state['quests'][0].update(stage=100, running=False)
        with self.assertRaises(ValueError):
            campaigns.check_brotherhood(state, finished=True)
        state['quests'][1].update(stage=10, running=True)
        with self.assertRaises(ValueError):
            campaigns.check_brotherhood(state, finished=True)
        state['spoken_dialogue_infos'].append(form(0x9C7C))
        campaigns.check_brotherhood(state, finished=True)
        with self.assertRaises(ValueError):
            campaigns.check_brotherhood(state, finished=False)
