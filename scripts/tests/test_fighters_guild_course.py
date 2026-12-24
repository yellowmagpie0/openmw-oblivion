from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_fighters_guild as course
from verify_noon_inscription import form


class FightersGuildTest(unittest.TestCase):
    def setUp(self):
        self.player = {'base': form(7), 'factions': []}
        self.membership = {'quest': form(0x24298), 'stage': 0}
        self.rats = {'quest': form(0x35713), 'stage': 0}
        self.state = {'player': {'cell': form(0x308CB)}, 'native_actor_bases': [self.player],
                      'quests': [self.membership, self.rats]}

    def test_membership_requires_rank_and_journal(self):
        course.check_entry(self.state, 0, None, joined=False)
        self.membership['stage'] = 100
        with self.assertRaisesRegex(ValueError, 'rank'):
            course.check_entry(self.state, 0, None)
        self.player['factions'] = [[form(0x2228F), 0]]
        course.check_entry(self.state, 0, None)
        self.membership['stage'] = 0
        with self.assertRaisesRegex(ValueError, 'membership'):
            course.check_entry(self.state, 0, None)

    def test_associate_records_before_and_after_acceptance(self):
        from unittest.mock import call
        with patch.object(course, 'travel') as travel, patch.object(course.time, 'sleep'):
            g = Mock()
            g.wait.return_value = (None, '18')
            course.associate(g)
        travel.assert_called_once_with(g, 'Anvil Main Gate')
        g.rest.assert_called_once_with(15)
        g.key.assert_called_once_with('2')
        self.assertEqual(g.save.call_args_list, [call(name) for name in course.CHAPTERS['associate'][1]])

    def test_contract_requires_both_public_cells_and_the_full_journal(self):
        self.membership['stage'] = 100
        self.player['factions'] = [[form(0x2228F), 0]]
        self.rats.update(stage=20, journal=[{'stage': 10}, {'stage': 20}])
        self.state['player']['cell'] = form(0x308C3)
        flags = self.state['cell_public_flags'] = {form(0x308C3): True, form(0x4CE5C): True}
        course.check_entry(self.state, 20, True, cell=0x308C3)
        for key in flags:
            flags[key] = False
            with self.assertRaisesRegex(ValueError, 'public flag'):
                course.check_entry(self.state, 20, True, cell=0x308C3)
            flags[key] = True
        self.rats['journal'].pop(0)
        with self.assertRaisesRegex(ValueError, 'history'):
            course.check_entry(self.state, 20, True, cell=0x308C3)

    def test_basement_lion_requires_player_credit_and_protects_pets(self):
        self.membership['stage'] = 100
        self.player['factions'] = [[form(0x2228F), 0]]
        self.rats.update(stage=30, journal=[{'stage': i} for i in (10, 20, 30)])
        self.state['player'].update(cell=form(0x4CE5C), reference=form(0x14))
        self.state['cell_public_flags'] = {form(0x308C3): True, form(0x4CE5C): True}
        lion = {'actor': form(0x4CED7), 'phase': 1, 'killer': form(0x4CED1)}
        self.state['native_actor_life'] = [lion]
        with self.assertRaisesRegex(ValueError, 'defeat'):
            course.check_lion(self.state, 30)
        lion['killer'] = form(0x14)
        course.check_lion(self.state, 30)
        self.state['native_actor_life'].append(dict(lion, actor=form(0x4CED1)))
        with self.assertRaisesRegex(ValueError, 'pet rats'):
            course.check_lion(self.state, 30)
