from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_main_quest as course
from verify_noon_inscription import form


class DeliveryTest(unittest.TestCase):
    def setUp(self):
        self.state = dict(
            player=dict(cell=course.HOUSE, birthsign=form(0x1FD9D), inventory=[],
                        actor_values={'health.current': 50}, **{'class': form(0x23787)}),
            quests=[dict(quest=form(0x1E723), stage=100, running=False),
                    dict(quest=course.DELIVER, stage=100, running=False, journal=[dict(stage=100)]),
                    dict(quest=course.FIND_HEIR, stage=10, running=True, journal=[dict(stage=10)])],
            spoken_dialogue_infos=[form(0x1E74A), form(0x1E74E)])

    def test_dialogue_required_even_when_journal_is_complete(self):
        course.check_delivery(self.state, 'Delivered')
        self.state['spoken_dialogue_infos'].pop()
        with self.assertRaisesRegex(ValueError, 'news of Martin'):
            course.check_delivery(self.state, 'Delivered')

    def test_amulet_must_change_hands(self):
        self.state['player']['inventory'].append(dict(base=form(course.AMULET), count=1))
        with self.assertRaisesRegex(ValueError, 'Amulet'):
            course.check_delivery(self.state, 'Delivered')
        self.state['quests'][1].update(stage=40, running=True)
        self.state['quests'][2].update(stage=0, running=False)
        course.check_delivery(self.state, 'BeforeJauffre')
        self.state['player']['inventory'].clear()
        with self.assertRaisesRegex(ValueError, 'Amulet'):
            course.check_delivery(self.state, 'BeforeJauffre')
