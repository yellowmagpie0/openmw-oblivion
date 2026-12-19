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

    def test_stone_requires_both_guards_and_reach(self):
        player = self.state['player']
        player.update(reference='player', cell=form(0x1D4D5), position=[4, -60, 281],
                      inventory=[dict(base=form(0x93EF5), count=1)])
        guards = [dict(actor=form(i), phase=1, killer='player') for i in (0x93EF7, 0x93EF8)]
        self.state.update(native_actor_life=guards,
                          spoken_dialogue_infos=list(map(form, (0x24853, 0x98143, 0x1E8AA, 0x98144, 0x28030))),
                          quests=[dict(quest=course.FIND_HEIR, running=True, stage=40, completed_stages=[10, 40]),
                                  dict(quest=form(0x224D8), running=True, stage=40,
                                       completed_stages=[0, 5, 8, 10, 30, 40])])
        course.check_siege(self.state, 'Stone')
        player['position'][2] = 0
        with self.assertRaisesRegex(ValueError, 'reach'):
            course.check_siege(self.state, 'Stone')
        guards.pop()
        with self.assertRaisesRegex(ValueError, 'guards'):
            course.check_siege(self.state, 'Stone')

    def test_gate_award_occurs_once_and_before_return(self):
        from tempfile import TemporaryDirectory
        award = f'additem owner=dynamic:player:01 list={form(0x5E1D9)} item={form(0x41FD5)} count=1'
        events = [f'playgroup ref={form(0x32D44)} group=unequip played=true', award,
                  f'closed-oblivion-gate ref={form(0x1E8A3)} exit={form(0x1E8A5)}',
                  f'gate-collapse ref={form(0x1E8A3)} played=true', f'setstage quest={form(0x224D8)} stage=50']
        with TemporaryDirectory() as tmp:
            log = Path(tmp) / 'process.log'
            log.write_text('\n'.join(events))
            self.assertEqual(course.closure_award(log), 0x41FD5)
            log.write_text('\n'.join(events + [award]))
            with self.assertRaisesRegex(ValueError, 'one leveled'):
                course.closure_award(log)
            events[1], events[2] = events[2], events[1]
            log.write_text('\n'.join(events))
            with self.assertRaisesRegex(ValueError, 'out-of-order'):
                course.closure_award(log)
