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
