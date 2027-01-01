import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_dark_brotherhood as course


class CourseTest(unittest.TestCase):
    @patch.object(course.time, 'sleep')
    @patch.object(course, 'trek')
    @patch.object(course, 'sheathe')
    @patch('oblivion_campaign_map.travel')
    def test_mountain_only_counters_eugal_after_a_hit(self, travel, sheathe, trek, sleep):
        for engaged in (False, True):
            g = Mock()
            g.wait.return_value = (None, 'false')
            with patch.object(course, 'pursuers_on_load', return_value={course.FORM + '0234d1'} if engaged else set()):
                course.mountain(g)
            if engaged:
                hit = g.wait.call_args_list[1].args[1]
                line = f'melee hit committed: actor={course.FORM}0234d1 id=1 victim=dynamic:player'
                self.assertRegex(line, hit)
                self.assertNotRegex(line.replace('dynamic:player', 'other'), hit)
                g.kill.assert_called_once_with('0234d1', 55, reach=120, counter=True)
                sheathe.assert_called_once_with(g)
            else:
                g.kill.assert_not_called()
            travel.assert_called_with(g, 'Cloud Ruler Temple')
            trek.assert_called_with(g, 'Mountain')

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    def test_gogron_can_be_countered_after_the_sneak_attack(self, sheathe, sleep):
        for actor, reach, counter in [('025744', 82, True), ('025746', 125, False), ('0250fc', 100, False)]:
            g = Mock()
            course.purify(g, actor)
            g.kill.assert_called_once_with(actor, 53, reach=reach, counter=counter)
            g.save.assert_called_once_with('Purified' + actor)

    @patch.object(course, 'wait_until')
    @patch.object(course, 'dress')
    @patch.object(course.time, 'sleep')
    def test_sixth_guest_wins_matilde_over_with_the_truth(self, sleep, dress, wait):
        from unittest.mock import call
        g = Mock()
        course.guest(g)
        g.assert_has_calls([call.dialogue(g.move.return_value, '0275cc'), call.shot('matilde'),
                            call.key('1'), call.dialogue(g.move.return_value, '0275c6'), call.shot('cover')])
        g.save.assert_called_once_with('Guest')

    @patch('oblivion_campaign_map.Text')
    @patch('oblivion_campaign_map.screen')
    @patch.object(course.time, 'sleep')
    def test_silver_dagger_tooltip_and_equipped_title(self, sleep, screen, text):
        for title in ('Silwer Daaaer', 'Silver Longsword'):
            g = Mock()
            text.return_value.read.side_effect = ['Silver Mace', '! Silwer Daaacr |', title]
            if title == 'Silver Longsword':
                with self.assertRaisesRegex(RuntimeError, 'Equipped Silver Longsword'):
                    course.equip_weapon(g, 'Silver Dagger')
            else:
                course.equip_weapon(g, 'Silver Dagger')
                g.key.assert_called_with('Escape')
            g.click.assert_any_call(155, 476)

    @patch("oblivion_campaign_map.Text")
    @patch("oblivion_campaign_map.screen")
    @patch.object(course.time, 'sleep')
    def test_rose_reads_title_even_when_inventory_text_is_garbled(self, sleep, screen, text):
        g = Mock()
        reader = text.return_value
        reader.read.side_effect = ['Iron Arrow (24)', 'Weapon Tab', 'Rose of Sithis', 'Shadowhunt']
        course.equip_weapon(g, 'Rose of Sithis', ammo=True)
        screen.return_value.crop.assert_any_call((136, 512, 249, 533))
        g.click.assert_any_call(155, 476)
        g.key.assert_called_with('Escape')

    @patch('oblivion_campaign_map.Text')
    @patch('oblivion_campaign_map.screen')
    @patch.object(course.time, 'sleep')
    def test_unreadable_weapon_tooltips_allow_a_bounded_retry(self, sleep, screen, text):
        g = Mock()
        text.return_value.read.return_value = 'Iron Arrow (24)'
        with self.assertRaisesRegex(course.RetryableAction, 'Rose of Sithis'):
            course.equip_weapon(g, 'Rose of Sithis', ammo=True)
        g.click.assert_called_once_with(268, 433)

    @patch.object(course, 'exit_by_well')
    @patch.object(course, 'door')
    def test_east_gate_retraces_the_actual_exit(self, door, exit_by_well):
        routes = json.loads((course.DRIVER / 'paths.json').read_text())
        for ref, expected in [('030444', routes['abandoned-house'][::-1]), ('026e69', routes['east-gate'])]:
            with self.subTest(ref=ref):
                game = Mock()
                game.wait.return_value = (None, 'CheydinhalSanctuary')
                game.since.return_value = 'result=teleport ref=' + course.FORM + ref
                course.east_gate(game)
                self.assertEqual([c.args[0][0] for c in game.walk.call_args_list], expected)
                door.assert_called_with(game, '007a6c', 'CheydinhalEastGate')
                game.save.assert_called_once_with('EastGate')

    def test_atraena_only_defends_against_ulen_after_a_direct_hit(self):
        from unittest.mock import call
        for attacked in (False, True):
            with self.subTest(attacked=attacked), patch.object(course.time, 'sleep'), \
                    patch.object(course, 'charm') as charm, patch.object(course, 'sheathe') as sheathe:
                g = Mock()
                g.wait.side_effect = ([None, None, (None, 'false'), (None, '6')] if attacked
                                      else [None, TimeoutError(), (None, '5')])
                course.atraena(g)
                hit = g.wait.call_args_list[1].args[1]
                line = f'melee hit committed: actor={course.FORM}01fc5e id=9 victim=dynamic:player'
                self.assertRegex(line, hit)
                self.assertNotRegex(line.replace('01fc5e', '02f879'), hit)
                self.assertNotRegex(line.replace('dynamic:player', 'other'), hit)
                if attacked:
                    g.kill.assert_called_once_with('01fc5e', 55, reach=120, counter=True)
                    sheathe.assert_called_once_with(g)
                else:
                    g.kill.assert_not_called()
                    sheathe.assert_not_called()
                self.assertEqual(g.rest.call_args_list, [call(24), call(9 if attacked else 10)])
                charm.assert_called_once_with(g, '02f879', '02ff13', 410)
                g.save.assert_called_once_with('Atraena')

    def test_crypt_retries_the_same_turn_after_a_zombie_blocks_it(self):
        points = json.loads((course.DRIVER / 'paths.json').read_text())['escape-crypt']
        steps = ['step ' + ' '.join(map(str, point)) for point in points]
        for index, ref in ((3, '03660e'), (7, '03660d')):
            g = Mock()
            g.move.side_effect = [None] * index + [TimeoutError(), None, None, None] + [None] * (len(steps) - index)
            g.since.return_value = f'melee hit committed: actor={course.FORM}{ref} id=9 victim=dynamic:player'
            g.wait.side_effect = [(None, 'true'), (None, 'true' if index == 3 else 'false')]
            with patch.object(course.time, 'sleep'):
                course.escape_crypt(g)
            self.assertEqual(g.key.call_count, int(index == 7))
            g.kill.assert_called_once_with(ref, 62, reach=120, counter=True)
            self.assertEqual([c.args[0] for c in g.move.call_args_list],
                             steps[:index+1] + ['idle', f'blocker {ref} 200', 'stance'] + steps[index:])

    def test_crypt_never_attacks_bystanders_or_distant_pursuers(self):
        for ref in ('03660e', '035743'):
            g = Mock()
            g.move.side_effect = [TimeoutError('pinned'), None, None]
            g.since.return_value = f'melee hit committed: actor={course.FORM}{ref} id=9 victim=dynamic:player'
            g.wait.return_value = (None, 'false')
            with self.assertRaisesRegex(TimeoutError, 'pinned'):
                course.escape_crypt(g)
            g.kill.assert_not_called()

    def test_dreth_approach_clears_greeting_radius_even_with_step_tolerance(self):
        from math import dist
        g = Mock()
        course.guarded(g, 'dreth')
        command, = g.move.call_args.args
        verb, *coords = command.split()
        self.assertEqual(verb, 'step')
        # Valen's position on the failed prison reload and the driver's relaxed tolerance.
        self.assertLess(dist(tuple(map(int, coords)), (3697.68, -23.23, 6298.16)) + 56, 300)
        greeting = g.move.call_args.kwargs['interrupt']
        menu = f'Native dialogue menu: actor={course.FORM}02df7b info={course.FORM}025273 choices=3'
        self.assertRegex(menu, greeting)
        self.assertNotRegex(menu.replace('02df7b', '045f80'), greeting)
        self.assertNotRegex(menu.replace('025273', '025275'), greeting)


    def test_passage_rejoins_the_route_after_drawing_a_guard_around_the_bend(self):
        from unittest.mock import call
        passage = json.loads((course.DRIVER / 'paths.json').read_text())['passage']
        for blocked in (False, True):
            g = Mock()
            if blocked:
                g.move.side_effect = [TimeoutError('guard'), 0]
            course.guarded(g, 'passage')
            point = 'step ' + ' '.join(map(str, passage[22]))
            expected = [call.walk(passage[:22]), call.move(point, 5)]
            if blocked:
                expected += [call.move('idle'), call.walk([(2765,7450,-1184), (2600,7540,-1184),
                    (2750,7580,-1184), (2860,7470,-1184), (2860,7210,-1184), (2850,7010,-1184)])]
            self.assertEqual(g.method_calls, expected + [call.walk(passage[23:])])

    def test_prison_exit_changes_sides_only_when_pinned_on_the_landing(self):
        path = json.loads((course.DRIVER / 'paths.json').read_text())['exit']
        for blocked in (False, True):
            g = Mock()
            if blocked:
                g.walk.side_effect = [None, TimeoutError(), None, None]
            course.guarded(g, 'exit')
            sections = [c.args[0] for c in g.walk.call_args_list]
            if blocked:
                g.move.assert_called_once_with('idle')
                self.assertEqual(sections.pop(2), [(1598,4650,-864), (1474,4590,-864),
                                                   (1474,4300,-864), [1539,4009,-864]])
            self.assertEqual(sum(sections, []), path)
            g.kill.assert_not_called()
        g = Mock()
        g.walk.side_effect = TimeoutError('before landing')
        with self.assertRaisesRegex(TimeoutError, 'before landing'):
            course.guarded(g, 'exit')
        g.move.assert_not_called()

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'trek')
    @patch.object(course, 'pursuers_on_load')
    def test_southbound_clears_the_scamp_before_sheathing(self, pursuers, trek, sleep):
        for hostile in (True, False):
            g = Mock()
            pursuers.return_value = {course.FORM + '18ae25'} if hostile else set()
            with patch.object(course, 'sheathe', g.sheathe), patch('oblivion_campaign_map.travel', g.travel):
                course.southbound(g)
            actions = [name for name, _, _ in g.method_calls if name in ('kill', 'sheathe', 'travel')]
            self.assertEqual(actions, (['kill'] if hostile else []) + ['sheathe', 'travel'])
            if hostile:
                g.kill.assert_called_once_with('18ae25', 45, reach=115, counter=True)

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'guarded')
    def test_shaleez_approach_avoids_the_fire_support(self, guarded, sheathe, sleep):
        for x in ('3576', '4339'):
            g = Mock()
            g.wait.return_value = (None, x)
            course.shaleez(g)
            if x == '4339':
                g.walk.assert_called_once_with([(4057,1757,162), (4066,1846,158), (4227,1889,158)])
            else:
                g.walk.assert_not_called()
            g.kill.assert_called_once_with('03018f', 58)
            g.save.assert_called_once_with('Shaleez')

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'pursuers_on_load')
    def test_desk_fights_cingor_before_travel_without_reusing_the_rose(self, pursuers, sheathe, sleep):
        for hostile in (True, False):
            g = Mock()
            pursuers.return_value = {course.FORM + '0359bd'} if hostile else set()
            g.travel.side_effect = StopIteration
            with patch.object(course, 'equip_weapon', g.equip), patch('oblivion_campaign_map.travel', g.travel):
                with self.assertRaises(StopIteration):
                    course.desk(g)
            actions = [args[0] if name == 'kill' else args[1] for name, args, _ in g.method_calls
                       if name in ('equip', 'kill', 'travel')]
            defense = ['Silver Dagger', '0359bd', 'Shadowhunt'] if hostile else []
            self.assertEqual(actions, defense + ['Imperial City Prison'])

    @patch.object(course.time, 'sleep')
    def test_legion_office_only_picks_a_locked_entrance(self, sleep):
        for event in ('teleport', 'lockpick_prompt'):
            with self.subTest(event=event):
                g = Mock()
                g.wait.return_value = (None, event)
                course.legion_office(g)
                self.assertEqual([c.args[0] for c in g.move.call_args_list],
                                 ['step 35913 77602 2969', 'sneak', 'use 02c415', 'stand'])
                if event == 'teleport':
                    g.x.assert_not_called()
                else:
                    g.x.assert_called_once()
                    g.wait.assert_any_call(g.move.return_value, 'result=lockpick_manual_opened ref='
                                           + course.FORM + '02c415', 8)
                g.wait.assert_called_with(g.move.return_value, 'Course player ICImperialLegionHQMessHall', 90)

    def test_well_exit_avoids_a_guardian_in_the_arch(self):
        for blocked in ('true', 'false'):
            g = Mock()
            g.wait.side_effect = [(None, 'CheydinhalSanctuary'), (None, 'CheydinhalSanctuary', '4000', '1050'),
                                  (None, blocked)]
            with patch.object(course, 'leave_sanctuary') as leave, patch.object(course, 'door') as door:
                course.exit_by_well(g)
            g.move.assert_called_with('blocker 088fa7 250')
            if blocked == 'true':
                leave.assert_called_once_with(g)
                door.assert_not_called()
            else:
                leave.assert_not_called()
                door.assert_called_once_with(g, '026e69', 'CheydinhalExterior')

    @patch.object(course.time, 'sleep')
    def test_bellamont_draws_once_when_arquen_joins(self, sleep):
        for drawn in ('true', 'false'):
            g = Mock()
            g.wait.return_value = (None, drawn)
            course.bellamont(g)
            actions = [(name, args[0]) for name, args, _ in g.method_calls
                       if name in ('shot', 'key', 'save', 'kill')]
            self.assertEqual(actions, [
                ('shot', 'mother'), ('shot', 'betrayal'),
                *([('key', 'f')] if drawn == 'false' else []),
                ('save', 'Betrayal'), ('kill', '00398b'), ('save', 'Defeat')])

    def test_talos_leaves_on_the_players_side_of_the_pillar(self):
        with patch.object(course, 'leave_sanctuary'), patch('oblivion_campaign_map.travel'), patch.object(
                course, 'path'), patch.object(course, 'door'):
            for x, first in [('4034.6', 3930), ('4100', 4075)]:
                g = Mock()
                g.wait.side_effect = [(None, 'CheydinhalSanctuary', x),
                                      (None, 'CheydinhalSanctuary', '4067', '1349')]
                course.talos(g)
                self.assertEqual(g.walk.call_args_list[0].args[0][0][0], first)
                g.save.assert_called_once_with('Hotel')

    @patch.object(course, 'guarded')
    @patch.object(course, 'door')
    @patch.object(course, 'purify')
    def test_training_room_accounts_for_gogrons_dinner(self, purify, door, guarded):
        for hour, hours in [(16, 0), (17, 23), (18, 22), (23, 17)]:
            with self.subTest(hour=hour):
                g = Mock()
                g.wait.return_value = (None, str(hour))
                purify.reset_mock()
                course.practice(g)
                if hours:
                    g.rest.assert_called_once_with(hours)
                else:
                    g.rest.assert_not_called()
                self.assertEqual([c.args[1] for c in purify.call_args_list], course.PURGE[1:4])

    @patch.object(course, 'guarded')
    @patch.object(course, 'door')
    @patch.object(course, 'purify')
    def test_wait_for_mraaj_dar_only_until_his_shift(self, purify, door, guarded):
        for room, hour in [('CheydinhalSanctuaryQuarters', 16), ('CheydinhalSanctuary', 17)]:
            with self.subTest(room=room):
                g = Mock()
                g.wait.side_effect = [None, (None, '16'), (None, room), (None, str(hour)), None]
                course.practice(g)
                if hour == 16:
                    g.rest.assert_called_once_with(1)
                else:
                    g.rest.assert_not_called()
                self.assertIn('06c66d .*reason=destination-reached', g.wait.call_args.args[1])
                purify.assert_called_with(g, '025745')

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.out = Path(tmp.name)
        self.game = course.Game(self.out, Mock())
        self.game.process.poll.return_value = None

    def test_checkpoint_keys_are_unique_across_chapters(self):
        keys = [course.checkpoint_key(names, stem)
                for _, names in course.CHAPTERS.values() for stem in names]
        self.assertEqual(len(keys), len(set(keys)))
        self.assertEqual(course.checkpoint_key(['Payment', 'Keeper'], 'Keeper'), 'Keeper')
        self.assertEqual(course.checkpoint_key(['Keeper'], 'Keeper'), 'Ulfgar')

    def test_inn_and_bruma_trapdoors_use_separate_interiors(self):
        g = Mock()
        g.since.return_value = ''
        with patch('oblivion_campaign_map.travel'), patch.object(course, 'door'):
            course.inn(g)
        self.assertEqual(g.walk.call_args.args[0], [[1650, 1900, 7046]])
        routes = json.loads((course.DRIVER / 'paths.json').read_text())
        self.assertEqual(routes['jghasta-trapdoor'][0], [191, -171, -18])

    @patch.object(course.time, 'sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'door')
    @patch.object(course, 'sheathe')
    def test_oak_only_fights_active_pursuers(self, sheathe, door, travel, sleep):
        (self.out / 'events.jsonl').write_text(json.dumps({'event': 'load-complete', 'live': 'load.json'}))
        for targets in ([], ['0462c8'], ['0462c1'], ['06de9a'], ['06de54'], ['06de55'],
                        ['0462c8', '0462c1', '06de9a', '06de54', '06de55']):
            with self.subTest(targets=targets):
                g = Mock(out=self.out)
                engagements = [
                    {'first': course.FORM + ref,
                     'second': 'dynamic:player:1' if ref in targets else course.FORM + '000001'}
                    for ref in ('0462c8', '0462c1', '06de9a', '06de54', '06de55')
                ]
                (self.out / 'load.json').write_text(json.dumps({'native_combat_engagements': engagements}))
                g.since.return_value = ''
                g.wait.return_value = (None, 'true')
                course.oak(g)
                self.assertEqual([attack.args[0] for attack in g.kill.call_args_list], targets)
                if '06de54' in targets or '06de55' in targets:
                    g.reset_mock()
                    g.wait.return_value = (None, 'false')
                    course.oak(g)
                    self.assertEqual([a.args[0] for a in g.kill.call_args_list],
                                     [t for t in targets if t not in ('06de9a', '06de54', '06de55')])
                travel.assert_called_with(g, 'Chorrol South Gate')
                g.save.assert_called_with('Kin')

    @patch.object(course.time, 'sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'door')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'wait_until')
    @patch.object(course, 'pursuers_on_load', return_value=set())
    def test_mine_watch_allows_a_late_attack_or_a_quiet_arrival(self, pursuers, wait, sheathe, door, travel, sleep):
        for attacked in (True, False):
            with self.subTest(attacked=attacked):
                g = Mock()
                g.wait.side_effect = [None, None if attacked else TimeoutError()]
                course.mine(g)
                start, pattern, seconds = g.wait.call_args.args
                self.assertIs(start, g.mark.return_value)
                self.assertIn('18adf6', pattern)
                self.assertGreater(seconds, 15)
                if attacked:
                    g.kill.assert_called_once_with('18adf6', 40, reach=106)
                else:
                    g.kill.assert_not_called()
                wait.assert_called_with(g, 6)
                g.save.assert_called_with('Mine')

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'pursuers_on_load', return_value={course.FORM + '18a572'})
    @patch('oblivion_campaign_map.travel', side_effect=TimeoutError('at map'))
    def test_mine_defends_against_the_bridge_bandit_only_in_range(self, travel, pursuers, sleep):
        for nearby in (True, False):
            with self.subTest(nearby=nearby), patch.object(course, 'sheathe'):
                g = Mock()
                g.wait.return_value = (None, str(nearby).lower())
                with self.assertRaisesRegex(TimeoutError, 'at map'):
                    course.mine(g)
                self.assertEqual(g.kill.called, nearby)
                if nearby:
                    g.kill.assert_called_once_with('18a572', 52, reach=115, counter=True)
                    g.move.assert_called_with('trek 16986 27070 18', 35)

    def test_lighthouse_route_passes_either_side_of_the_beacon(self):
        self.assertEqual(course.lighthouse_route(-195616, -38323), [])
        self.assertEqual(course.lighthouse_route(-195342, -38088), [(-195450,-38374,2521), (-195327,-38213,2521)])
        self.assertEqual(course.lighthouse_route(-195671, -37945),
                         [(-195783,-38252,2521), (-195774,-38061,2521)])

    @patch.object(course.time, 'sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'exit_by_well')
    @patch.object(course, 'equip_weapon')
    @patch.object(course, 'sheathe')
    def test_pond_preserves_the_rose_until_after_an_ambush(self, sheathe, equip, leave, travel, sleep):
        for victim in ('dynamic:player', 'another'):
            g = Mock()
            g.wait.return_value = (None, 'false')
            g.since.return_value = f'melee hit committed: actor={course.FORM}0359bd id=1 victim={victim}'
            equip.side_effect = lambda *args, **kwargs: self.assertEqual(g.kill.called, victim == 'dynamic:player')
            course.pond(g)
            if victim == 'dynamic:player':
                g.kill.assert_called_once_with('0359bd', 55, reach=120)
            else:
                g.kill.assert_not_called()
            equip.assert_called_with(g, 'Rose of Sithis', ammo=True)

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'wait_for_phillida')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'pursuers_on_load')
    def test_stakeout_preserves_the_rose_during_a_late_ambush(self, pursuers, sheathe, swim, sleep):
        for hostile in (False, True):
            g = Mock()
            g.wait.return_value = (None, 'false')
            pursuers.return_value = {course.FORM + '0359bd'} if hostile else set()
            with patch.object(course, 'equip_weapon', g.equip), patch.object(course, 'wait_until', g.wait_until):
                course.phillida(g)
            actions = [(name, args[0] if name == 'kill' else args[1]) for name, args, _ in g.method_calls
                       if name in ('equip', 'kill', 'wait_until')]
            defense = [('equip', 'Silver Dagger'), ('kill', '0359bd'),
                       ('equip', 'Shadowhunt'), ('equip', 'Rose of Sithis')]
            self.assertEqual(actions, (defense if hostile else []) + [('wait_until', 15)])
            g.save.assert_called_with('Felled')

    @patch.object(course.time, 'sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'wait_for_fredas')
    @patch.object(course, 'sheathe')
    def test_redman_handles_mudcrabs_and_a_late_bandit(self, sheathe, fredas, travel, sleep):
        from unittest.mock import call
        for enemies in ([], ['06de04'], ['06de09', '12f668', '0c46cf']):
            with self.subTest(enemies=enemies):
                g = Mock()
                g.since.return_value = ''
                arrivals = iter(enemies)

                def wait(pos, pattern, timeout=None):
                    if isinstance(pattern, str):
                        return (None, 'true')
                    self.assertGreater(timeout, 8)
                    ref = next(arrivals, None)
                    if not ref:
                        raise TimeoutError
                    return pattern.search(f'melee hit committed: actor={course.FORM}{ref} id=1 victim=dynamic:player')

                g.wait.side_effect = wait
                course.olavs(g)
                self.assertEqual(g.kill.call_args_list, [
                    call(ref, 55 if ref == '0c46cf' else 30, reach=110) for ref in enemies])
                travel.assert_called_with(g, 'Bruma East Gate')

    @patch.object(course.time, 'sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'wait_until')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'guarded')
    @patch.object(course, 'door')
    def test_alval_tracks_both_sides_of_the_door(self, door, guarded, sheathe, wait, travel, sleep):
        from unittest.mock import call
        house = 'LeyawiinAlvalUvanisHouse'
        upstairs = house + '2ndFloor'
        street = 'LeyawiinExterior15'
        gate = 'LeyawiinExterior24'
        cathedral = 'LeyawiinExterior14'
        for locations, doors in [
            ([house], [house, street]),
            ([street, house], [house, street, house, street]),
            ([upstairs], [house, house + ' ', street]),
            ([street, upstairs], [house, street, house, house + ' ', street]),
            ([street, street], [house, street]),
            ([gate, gate], [house, street]),
            (['LeyawiinCathedral', cathedral], [house, street]),
            (['BrumaOlavsTapAndTack', gate], [house, street]),
        ]:
            with self.subTest(locations=locations):
                door.reset_mock()
                g = Mock()
                wait.reset_mock()
                ambush = locations[0] == 'BrumaOlavsTapAndTack'
                g.since.return_value = (f'melee hit committed: actor={course.FORM}0359bd id=1 '
                                        'victim=dynamic:player') if ambush else ''
                stance = [(None, 'false')] if ambush else []
                g.wait.side_effect = [None] + stance + [(None, cell) for cell in locations] + [None] * 3
                course.alval(g)
                wait.assert_called_once_with(g, 17)
                self.assertEqual([c.args[2] for c in door.call_args_list][1:], doors)
                if upstairs in locations:
                    g.move.assert_any_call('use 03ac85')
                    g.x.assert_called_once_with('mousemove', 641, 347, 'click', 1, 'sleep', .46, 'click', 1)
                    self.assertEqual([c.args[1] for c in door.call_args_list][-2:], ['03e1c9', '033e12'])
                    climb, descent = [c.args[0] for c in g.walk.call_args_list]
                    self.assertEqual(descent[:-1], climb[::-1])
                defense = [call('0359bd', 55, reach=120)] if ambush else []
                self.assertEqual(g.kill.call_args_list, defense + [call('0359c4', 62, reach=96)])
                g.save.assert_called_once_with('Alval')
                if cathedral in locations:
                    guarded.assert_called_with(g, 'uvani-cathedral')
                    g.move.assert_any_call('approach 0359c4', 45)
                self.assertEqual(travel.call_args.args[1], 'Leyawiin - West Gate' if gate in locations
                                 else 'Leyawiin - Castle')

    def test_fredas_uses_the_calendar_at_olavs(self):
        g = Mock(out=self.out)
        save = dict(event='save-complete', save='/saves/Autosave.omwsave', live='before.json')
        (self.out / 'events.jsonl').write_text(json.dumps(save))
        for day, hour, waits in [(21, 8, [9]), (21, 17, [1]), (22, 9, [8] + [24] * 6),
                                 (20, 20, [21]), (21, 19, [22] + [24] * 6)]:
            with self.subTest(day=day, hour=hour):
                clock = dict(year=433, month=9, day=day, hour=hour)
                (self.out / 'before.json').write_text(json.dumps(dict(clock=clock)))
                g.reset_mock()
                g.wait.return_value = (None, str(hour))
                course.wait_for_fredas(g)
                self.assertEqual([c.args[0] for c in g.rest.call_args_list], waits)

    @patch.object(course.time, 'sleep')
    def test_matilde_approach_retraces_the_landing(self, sleep):
        import re
        for y, detour in [(121, True), (410, False)]:
            with self.subTest(y=y):
                g = Mock()
                line = f'Course location SkingradSummitmistManor (-4, {y}, -395)'
                g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, line)
                walked = []
                g.walk.side_effect = lambda points: walked.append(list(points))
                with patch.object(course, 'sheathe'), patch.object(course, 'door', side_effect=StopIteration):
                    with self.assertRaises(StopIteration):
                        course.matilde(g)
                self.assertEqual([43, 243, -396] in walked[1], detour)
                self.assertEqual(walked[1][::-1], walked[2])

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'door')
    @patch.object(course, 'guarded')
    @patch.object(course, 'wait_for_room')
    def test_wait_for_neville_and_abort_if_primo_returns(self, room, guarded, door, sheathe, sleep):
        from unittest.mock import call
        g = Mock()
        upstairs = 'SkingradSummitmistManorLivingQuarters'
        g.since.return_value = f'028b78 package={course.FORM}08586d'
        g.wait.side_effect = [None, (None, '-180'), None, None, (None, upstairs), (None, '1'),
                              None, (None, upstairs)]
        with self.assertRaisesRegex(TimeoutError, '028b74 entered'):
            course.dovesi(g)
        self.assertEqual(g.rest.call_args_list, [call(1), call(4), call(1)])
        room.assert_any_call(g, '028b75', 'SkingradSummitmistManor', 180)
        g.save.assert_not_called()
        g.kill.assert_not_called()

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'door')
    @patch.object(course, 'wait_for_room')
    @patch.object(course, 'private_strike')
    def test_primo_rounds_the_cellar_pillar_or_gallery_table(self, strike, wait, door, sleep):
        import re
        from unittest.mock import call
        for place, goal in [('-334, -266, -417', (-338, -135, -572)),
                            ('-279, -356, -732', (-170, -422, -732)), ('120, 363, -732', [120, 363, -732]),
                            ('71, 32, -395', (43, 243, -396)),
                            ('303, -71, -395', (386, 84, -394)), ('90, 200, -394', (43, 243, -396))]:
            with self.subTest(place=place):
                g = Mock()
                loc = 'Course location SkingradSummitmistManor (' + place + ')'
                g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, loc)
                walks = []
                g.walk.side_effect = lambda points: walks.append(list(points))
                stalled = place.startswith('-334')
                wait.side_effect = [TimeoutError(), None] if stalled else [None]
                course.primo(g)
                self.assertEqual(g.rest.call_args_list, [call(1)] * (2 if stalled else 1))
                self.assertEqual(list(walks[-1][-1]), list(goal))
                strike.assert_called_with(g, '028b74', 'Primo')

    def test_nels_skirts_staircase_from_west_landing_only(self):
        import re
        for x, y, detour in [(-280, -31, True), (-281, -32, True), (-170, -422, False), (20, -50, False)]:
            g = Mock()
            g.wait.return_value = re.search(r'(-?\d+) (-?\d+) (-?\d+)', f'{x} {y} -655')
            with patch.object(course, 'door', side_effect=StopIteration), self.assertRaises(StopIteration):
                course.nels(g)
            if detour:
                g.move.assert_not_called()
                self.assertEqual(g.walk.call_args.args[0][-1], (-332, -356, -734))
            else:
                g.move.assert_called_once_with('approach 02d271', 45)

    @patch.object(course, 'door')
    @patch.object(course, 'guarded')
    @patch.object(course, 'private_strike')
    def test_nels_uses_his_side_of_the_shelves_then_retraces_it(self, strike, guarded, door):
        import re
        for x, y, count in [(3094, 2903, 0), (3357, 2919, 2), (3689, 1843, 5)]:
            with self.subTest(x=x, y=y):
                g = Mock()
                line = (f'Course player SkingradSummitmistManor (63, 490, -731)\n'
                        f'Course location SkingradSummitmistManorBasement ({x}, {y}, 7137)')
                g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, line)
                paths = []
                g.walk.side_effect = lambda points: paths.append(list(points))
                course.nels(g)
                self.assertEqual(paths[0][0], (-134, 25, -656))
                self.assertEqual(len(paths[2]), count)
                self.assertEqual(paths[2][::-1], paths[3])
                g.save.assert_called_once_with('Released')

    def test_leaving_the_dining_table_for_the_cellar(self):
        import re
        for x, y, first in [(303, -71, (386, 84, -394)), (80, 190, (43, 243, -396))]:
            g = Mock()
            line = f'Course player SkingradSummitmistManor ({x}, {y}, -395)'
            g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, line)
            with patch.object(course, 'door', side_effect=StopIteration), self.assertRaises(StopIteration):
                course.nels(g)
            self.assertEqual(g.walk.call_args_list[0].args[0][0], first)
            self.assertEqual(g.walk.call_args_list[0].args[0][-1], (-161, 420, -394))

    def test_silencer_only_passes_the_beds_from_the_lower_room(self):
        for y, detour in [(-1201, True), (-82, False), (610, False)]:
            with self.subTest(y=y), patch.object(course, 'leave_sanctuary', side_effect=StopIteration):
                g = Mock()
                g.wait.side_effect = [(None, 'CheydinhalSanctuaryQuarters'), (None, str(y))]
                with self.assertRaises(StopIteration):
                    course.silencer(g)
                self.assertEqual(g.walk.called, detour)

    def test_quarters_exit_uses_current_floor(self):
        import re
        for coords, downstairs in [('2525.36, 606.13, 6385', False), ('1547.46, -753.77, 6257', True),
                                   ('1989.46, -82.61, 6257', True)]:
            with self.subTest(position=coords):
                g = Mock()
                log = f'Course player CheydinhalSanctuaryQuarters ({coords})'
                g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, log)
                course.exit_room(g, '04bbfd')
                self.assertEqual(g.walk.called, downstairs)
                if coords.startswith('1989'):
                    self.assertEqual(g.walk.call_args_list[0].args[0][0], (2035, -122, 6257))
                g.move.assert_called_once_with('talk 04bbfd', 45)

    def test_driver_uses_private_files(self):
        course.setup(self.out, Path('/game'), Path('/build'))
        cfg = (self.out / 'config/openmw.cfg').read_text()
        self.assertIn(f'user-data="{self.out}/userdata"', cfg)
        self.assertNotIn('campaign.omwscripts', cfg)
        self.assertTrue((self.out / 'observer/scripts/bruma_player.lua').is_file())

    def test_stale_arrival_does_not_complete_later_step(self):
        self.game.log.write_text('Course arrived 1 step 1 2 3\n')
        with self.assertRaises(TimeoutError):
            self.game.wait(self.game.mark(), 'Course arrived', .01)

    def test_reject_death_despite_later_arrival(self):
        self.game.log.write_text('native death callback: id=1 actor=dynamic:player\nCourse arrived 1\n')
        with self.assertRaises(RuntimeError):
            self.game.wait(0, 'Course arrived')

    def test_no_reloading_mid_segment(self):
        event = {'event': 'load-complete'}
        (self.out / 'events.jsonl').write_text((json.dumps(event) + '\n') * 2)
        with self.assertRaisesRegex(ValueError, 'extra load'):
            course.verify_run(self.out, self.out / 'seed', ['Knife'])

    def test_resume_links_to_final_verified_save(self):
        path = self.out / 'userdata/Knife.omwsave'
        path.parent.mkdir()
        path.write_bytes(b'first')
        info = dict(chapter='recruitment', save=str(path.relative_to(self.out)), sha256=course.digest(path))
        (self.out / 'verified.json').write_text(json.dumps(info))
        self.assertEqual(course.continuation(self.out), (1, path))
        path.write_bytes(b'second')
        with self.assertRaisesRegex(ValueError, 'changed'):
            course.continuation(self.out)

    def test_stage_alone_does_not_prove_the_contract(self):
        from verify_noon_inscription import form
        state = dict(quests=[dict(quest=form(0x224EB), running=True, stage=20)],
                     player=dict(reference='player', inventory=[]))
        with self.assertRaisesRegex(ValueError, 'blade'):
            course.check_progress(state, 'Rufio')

    def test_boarding_requires_crate_stage(self):
        from verify_noon_inscription import form
        quest = dict(quest=form(0x232CF), stage=10, running=True)
        with self.assertRaisesRegex(ValueError, 'crate'):
            course.check_progress(dict(quests=[quest]), 'Stowaway')
        quest['stage'] = 25
        course.check_progress(dict(quests=[quest]), 'Stowaway')

    @patch('run_dark_brotherhood.time.sleep')
    def test_sewer_climb_draws_pursuit_to_the_lower_landing(self, sleep):
        g = Mock()
        g.since.return_value = ''
        g.wait.return_value = (None, 'false')
        stops = []
        def pause(seconds):
            stops.append(g.walk.call_args.args[0][0])
            ref = ('06bc12', '06bc14', '06bc10')[len(stops) - 1]
            g.since.return_value = f'melee hit committed: actor=content:oblivion.esm:{ref} id=5 victim=dynamic:player'
        sleep.side_effect = pause
        g.kill.side_effect = lambda *args: setattr(g.since, 'return_value', '')
        course.path(g, 'climb')
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['06bc12', '06bc14', '06bc10'])
        self.assertEqual(stops, [[-2080, 838, 6542], [-2020, 681, 6542], [-2045, 899, 6542]])
        g.move.assert_any_call('blocker 06bc14 165')
        self.assertEqual(g.walk.call_args.args[0], [[-2620, 1116, 6878]])

    @patch.object(course.time, 'sleep')
    def test_stairs_clear_only_a_nearby_living_blocker(self, sleep):
        for blocked in ('true', 'false'):
            g = Mock()
            g.since.return_value = ''
            g.wait.return_value = (None, blocked)
            course.path(g, 'climb')
            if blocked == 'true':
                g.kill.assert_called_once_with('06bc14', 22, reach=125)
            else:
                g.kill.assert_not_called()
            g.walk.assert_any_call([[-2377, 853, 6732]])

    def test_hollow_tree_path_jumps_the_shelf(self):
        g = Mock()
        g.since.return_value = ''
        course.path(g, 'hollow')
        g.move.assert_called_once_with('vault 131520 99782 10854', 25)
        self.assertEqual(g.walk.call_args.args[0], [[131306, 100029, 10977]])

    def test_wait_for_pursuit_in_the_open_lobby(self):
        from unittest.mock import patch
        g = Mock()
        g.since.side_effect = ['', 'melee hit committed: actor=content:oblivion.esm:01fc5e '
                                   'id=123 victim=dynamic:player:0000000000000001']
        with patch.object(Path, 'read_text', return_value='{"hotel":[[1,2,3],[904, 1201, 172]]}'), patch('time.sleep') as pause:
            course.path(g, 'hotel')
        pause.assert_called_once_with(8)
        g.kill.assert_called_once_with('01fc5e', 55)
        self.assertEqual(g.walk.call_args_list[-1].args, ([[904, 1201, 172]],))

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'return_to_vicente')
    @patch.object(course, 'pursuers_on_load')
    def test_waterfront_defends_only_against_a_pursuing_attacker(self, pursuers, back, sheathe, sleep):
        for actor, victim, defend in [('0493b7', 'dynamic:player', True), ('0493b8', 'dynamic:player', True),
                                      ('048966', 'dynamic:player', True), ('049193', 'dynamic:player', True),
                                      ('0493b7', 'another', False), ('048966', 'another', False),
                                      ('012345', 'dynamic:player', False)]:
            with self.subTest(actor=actor, victim=victim):
                g = Mock()
                g.wait.return_value = (None, 'false')
                g.since.side_effect = ['', f'melee hit committed: actor={course.FORM}{actor} id=1 victim={victim}', '']
                pursuers.return_value = {course.FORM + actor}
                course.report(g)
                self.assertEqual('approach 048966' in [c.args[0] for c in g.move.call_args_list], actor == '048966')
                if defend:
                    g.kill.assert_called_once_with(actor, 55)
                else:
                    g.kill.assert_not_called()
                back.assert_called_with(g)
                g.save.assert_called_once_with('Band')

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'pursuers_on_load')
    def test_stump_defends_only_against_hostile_cingor(self, pursuers, travel, sheathe, sleep):
        for hostile in (False, True):
            g = Mock()
            pursuers.return_value = {course.FORM + ('0359bd' if hostile else '00c6a5')}
            course.stump(g)
            if hostile:
                g.kill.assert_called_once_with('0359bd', 55, reach=120)
            else:
                g.kill.assert_not_called()
            travel.assert_called_with(g, 'Imperial City Market District')
            self.assertEqual([c.args[0] for c in g.save.call_args_list], ['Stump', 'Cold'])

    @patch.object(course.time, 'sleep')
    def test_summit_closes_around_the_tent_after_defending_against_the_wolf(self, sleep):
        g = Mock()
        g.wait.return_value = (None, 'false')
        course.havilstein(g)
        self.assertEqual([(name, args[0]) for name, args, _ in g.method_calls
                          if name in ('kill', 'save') or (name == 'move' and args[0].startswith('approach'))],
                         [('kill', '066a0e'), ('move', 'approach 188f44'), ('kill', '188f44'), ('save', 'Havilstein')])

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'guarded')
    @patch.object(course, 'door')
    @patch('oblivion_campaign_map.travel')
    def test_sisters_handles_both_scamps_and_both_mudcrabs(self, travel, door, guarded, sheathe, sleep):
        g = Mock()
        attackers = ['18ada0', '06de04', '18ada1', '06de01']
        g.since.side_effect = [f'melee hit committed: actor={course.FORM}{a} id=1 victim=dynamic:player'
                               for a in attackers] + [
                                   f'melee hit committed: actor={course.FORM}06de04 id=2 victim=another', '', '']
        g.wait.return_value = (None, 'true')
        course.sisters(g)
        self.assertEqual([c.args for c in g.kill.call_args_list], list(zip(attackers, [42, 32, 42, 32])))
        travel.assert_called_once_with(g, 'Leyawiin - Castle')
        g.save.assert_called_once_with('Sisters')

    @patch.object(course.time, 'sleep')
    @patch.object(course, 'sheathe')
    @patch.object(course, 'wait_until')
    @patch.object(course, 'pursuers_on_load')
    def test_well_defends_after_leaving_the_inn_before_travel(self, pursuers, wait, sheathe, sleep):
        for hostile in (True, False):
            g = Mock()
            pursuers.return_value = {course.FORM + '0359bd'} if hostile else set()
            with patch.object(course, 'door', g.door), patch('oblivion_campaign_map.travel', g.travel):
                course.well(g)
            stairs, lobby = [c.args[0] for c in g.walk.call_args_list[:2]]
            self.assertEqual(list(stairs)[-1], [-149, -27, 0])
            self.assertTrue(all(x > 0 for x, y, z in lobby))
            actions = [name for name, args, _ in g.method_calls if name in ('door', 'travel', 'kill')]
            self.assertEqual(actions, ['door', 'door'] + (['kill'] if hostile else []) + ['travel', 'door'])
            g.travel.assert_called_once_with(g, 'Castle Skingrad')
            g.save.assert_called_with('Vows')

    @patch.object(course, 'wait_for_fredas')
    @patch.object(course, 'sheathe')
    @patch('oblivion_campaign_map.travel')
    def test_redman_resumes_crossing_after_a_late_mudcrab(self, travel, sheathe, fredas):
        g = Mock()
        g.wait.side_effect = [None, TimeoutError(), (None, 'true'), None, None]
        hit = f'melee hit committed: actor={course.FORM}12f668 id=1 victim=dynamic:player'
        g.since.side_effect = [hit, '']
        point = [91900, -100600, -62]
        with patch.object(Path, 'read_text', return_value=json.dumps({'leave-redman': [point]})):
            course.olavs(g)
        self.assertRegex(hit, g.move.call_args_list[0].kwargs['interrupt'])
        g.kill.assert_called_once_with('12f668', 30, reach=110)
        g.walk.assert_called_once_with([point])
        travel.assert_called_once_with(g, 'Bruma East Gate')

    def test_retaliation_resumes_interrupted_step(self):
        from unittest.mock import patch
        g = Mock()
        g.since.return_value = ('melee hit committed: actor=content:oblivion.esm:0493b8 '
                                'id=123 victim=dynamic:player:0000000000000001')
        g.walk.side_effect = [TimeoutError(), None, None]
        with patch.object(Path, "read_text", return_value='{"middle":[[1,2,3]]}'), patch("time.sleep"):
            course.path(g, 'middle')
        g.kill.assert_called_once_with('0493b8', 55)
        g.move.assert_called_once_with("stand")
        self.assertEqual(g.walk.call_count, 3)
        self.assertEqual(g.walk.call_args_list[1].args, ([(147, -39, -52), (140, -215, -52)],))
        self.assertEqual(g.walk.call_args_list[0], g.walk.call_args_list[2])

    def test_sewer_hit_interrupts_only_the_current_leg(self):
        import re
        from unittest.mock import patch
        self.game.log.write_text('hit before walk\n')
        commands = []

        def send(path, line):
            commands.append(line)
            with self.game.log.open('a') as log:
                if line.startswith('1 '):
                    log.write('hit during walk\n')
                else:
                    log.write('Course arrived ' + line + '\n')

        with patch('oblivion_campaign_runtime.write', side_effect=send):
            for _ in range(2):
                self.game.move('step 1 2 3', interrupt=re.compile('hit (\\w+)'))
        self.assertEqual(commands, ['1 step 1 2 3', '2 idle', '', '3 step 1 2 3', ''])

    def test_forced_dialogue_queues_stop_while_player_lua_is_paused(self):
        import re
        self.game.log.write_text('')
        commands = []

        def send(path, line):
            commands.append(line)
            if line.startswith('1 '):
                self.game.log.write_text('Native dialogue menu: info=05178e')

        with patch('oblivion_campaign_runtime.write', side_effect=send):
            self.game.move('step 1 2 3', interrupt=re.compile('Native dialogue menu: .*05178e'))
        self.assertEqual(commands, ['1 step 1 2 3', '2 idle'])
        self.assertEqual(self.game.serial, 2)

    @patch.object(course, 'guarded', side_effect=TimeoutError)
    def test_lucien_can_interrupt_the_approach(self, guarded):
        game = Mock()
        game.since.return_value = 'Native dialogue menu: actor=' + course.FORM + '02fd77 info=' + course.FORM + '02fd92'
        course.mandate(game)
        game.save.assert_called_once_with('Mandate')
        game.since.return_value = ''
        with self.assertRaises(TimeoutError):
            course.mandate(game)

    def test_unrelated_combat_cannot_mask_a_stall(self):
        g = Mock()
        g.since.return_value = ('melee hit committed: actor=content:oblivion.esm:0493b8 '
                                'id=123 victim=content:oblivion.esm:0493b7')
        g.walk.side_effect = TimeoutError()
        with self.assertRaises(TimeoutError):
            course.path(g, 'middle')
        g.kill.assert_not_called()

    def test_report_checks_every_checkpoint_before_publishing(self):
        from oblivion_campaign_report import publish
        folder = self.out / 'road'
        (folder / 'userdata').mkdir(parents=True)
        source = self.out / 'source'
        source.write_bytes(b'original')
        events = [dict(event='load-complete', save_sha256=course.digest(source))]
        for name in ['Bruma', 'Inn']:
            save = folder / 'userdata' / (name + '.omwsave')
            save.write_text(name)
            events.append(dict(event='save-complete', save=str(save), save_sha256=course.digest(save)))
        (folder / 'events.jsonl').write_text('\n'.join(map(json.dumps, events)))
        info = dict(chapter='road', input_sha256=course.digest(source), sha256=course.digest(save),
                    save='userdata/Inn.omwsave')
        (folder / 'verified.json').write_text(json.dumps(info))
        first = Path(events[1]['save'])
        first.write_text('changed')
        with self.assertRaisesRegex(ValueError, 'Checkpoint changed'):
            publish(self.out, {'road': ['Bruma', 'Inn']}, source)
        self.assertFalse((self.out / 'results.json').exists())
        first.write_text('Bruma')
        publish(self.out, {'road': ['Bruma', 'Inn']}, source)
        self.assertIn('2 checkpoints', (self.out / 'index.html').read_text())
        self.assertTrue(json.loads((self.out / 'results.json').read_text())['passed'])

        with patch.dict('oblivion_campaign_report.SCENES', road=('A & B', 'view', 'A < B')):
            original = (self.out / 'index.html').read_bytes()
            with self.assertRaises(FileNotFoundError):
                publish(self.out, {'road': ['Bruma', 'Inn']}, source)
            self.assertEqual(original, (self.out / 'index.html').read_bytes())
            (folder / 'view.png').write_bytes(b'abc')
            publish(self.out, {'road': ['Bruma', 'Inn']}, source)
            page = (self.out / 'index.html').read_text()
            self.assertIn('<img src="data:image/png;base64,YWJj" alt="A &amp; B"><p>A &lt; B</p>', page)
            self.assertTrue(page.endswith('</main></html>'))

        from oblivion_campaign_report import combine
        failure = dict(chapter='road', attempt=1, evidence='failed/road/1', reason='timeout')
        (self.out / 'progress.json').write_text(json.dumps(dict(failures=[failure])))
        report = self.out / 'combined'
        combine(report, [self.out], source, {'road': ['Bruma', 'Inn']})
        result = json.loads((report / 'results.json').read_text())
        self.assertEqual(result['runs'], 1)
        self.assertEqual(result['failures'], [dict(failure, run=self.out.name, evidence='../failed/road/1')])

    @patch('run_dark_brotherhood.time.sleep')
    def test_abbey_varies_the_hour_after_two_blocked_patrols(self, sleep):
        from unittest.mock import call
        failures = [dict(chapter='west', reason='timeout'), dict(chapter='abbey', reason='vault')]
        for waits in ([], [24], [24, 2]):
            g = Mock()
            g.out = self.out / 'abbey'
            (self.out / 'progress.json').write_text(json.dumps(dict(failures=failures)))
            g.wait.side_effect = [None, None, None, (None, '2445')]
            course.abbey(g)
            self.assertEqual(g.rest.call_args_list, [call(hours) for hours in waits])
            failures.append(dict(chapter='abbey', reason=course.BLOCKED_PASSAGE))

    @patch('run_dark_brotherhood.time.sleep')
    def test_abbey_only_commits_a_clear_passage(self, sleep):
        for y, clear in [('-2176.8', False), ('806.0', True)]:
            with self.subTest(y=y):
                g = Mock()
                g.out = self.out / 'abbey'
                (self.out / 'progress.json').write_text(json.dumps(dict(failures=[])))
                g.wait.side_effect = [None, None, None, (None, y)]
                if clear:
                    course.abbey(g)
                    g.save.assert_called_once_with('Inside')
                else:
                    with self.assertRaisesRegex(course.RetryableAction, 'Laenafil'):
                        course.abbey(g)
                    g.save.assert_not_called()
                g.move.assert_called_with('locate 0314db')
                g.rest.assert_not_called()

    @patch('run_dark_brotherhood.time.sleep')
    @patch.object(course, 'door')
    @patch.object(course, 'path')
    @patch.object(course, 'discard_spare')
    def test_claymore_discarded_once_across_sewer_checkpoints(self, discard, path, door, sleep):
        from verify_noon_inscription import form
        g = Mock(out=self.out)
        with patch('oblivion_campaign_map.travel'), patch.object(course, 'leave_sanctuary'):
            course.prison_sewer(g)
        self.assertEqual([c.args[1:] for c in discard.call_args_list], [
            ('Steel Claymore', '0229b8'), ('Iron Mace', '000d82'), ('Steel Bow', '0229b7')])
        self.assertTrue(all(c.kwargs['weapon'] for c in discard.call_args_list))
        discard.reset_mock()
        (self.out / 'events.jsonl').write_text(json.dumps(dict(event='load-complete', live='loaded')))
        for old in [False, True]:
            inventory = [dict(base=form(0x229B8), count=1)] if old else []
            (self.out / 'loaded').write_text(json.dumps(dict(player=dict(inventory=inventory))))
            course.sewers(g)
            self.assertEqual(discard.call_count, int(old))

    @patch.object(course, 'discard_spare')
    def test_sewer_reserves_capacity_without_dropping_worn_armor(self, discard):
        for weight, worn, drops in [(200, False, []), (216, False, ['0661c3']),
                                    (220.35, False, ['0661c3', '01c6cf']), (220.35, True, ['0661c3'])]:
            values = {'strength.base': 55, 'encumbrance': weight}
            items = [{'base': course.FORM + '0661c3', 'count': 1, 'equipped_slots': []},
                     {'base': course.FORM + '01c6cf', 'count': 1, 'equipped_slots': [1] if worn else []}]
            with self.subTest(weight=weight, worn=worn), patch.object(course, 'loaded_player',
                    return_value={'actor_values': values, 'inventory': items}):
                discard.reset_mock()
                course.shed_sewer_armor(Mock())
                self.assertEqual([c.args[2] for c in discard.call_args_list], drops)

    @patch.object(course.time, 'sleep')
    def test_clue_accepts_greaves_already_discarded_in_the_sewer(self, sleep):
        for carried in (True, False):
            inventory = [{'base': course.FORM + '0661c3', 'count': 1}] if carried else []
            with patch.object(course, 'loaded_player', return_value={'inventory': inventory}), \
                    patch.object(course, 'discard_spare') as discard, \
                    patch.object(course, 'wait_until', side_effect=StopIteration):
                with self.assertRaises(StopIteration):
                    course.clue(Mock())
                self.assertEqual(discard.call_count, int(carried))

    @patch.object(course, 'discard_spare')
    def test_crypt_allows_for_strength_loss_and_missing_spares(self, discard):
        from verify_noon_inscription import form
        g = Mock(out=self.out)
        (self.out / 'events.jsonl').write_text(json.dumps(dict(event='load-complete', live='loaded')))
        for modifier, spares, drops in [(0, [0xD82, 0x229BD], 0), (-5, [0xD82, 0x229BD], 2),
                                        (-5, [0x229BD], 1), (-5, [], 0)]:
            with self.subTest(modifier=modifier, spares=spares):
                values = {'strength.base': 55, 'strength.modifier': modifier, 'encumbrance': 249.35}
                inventory = [dict(base=form(base), count=1) for base in spares]
                player = dict(actor_values=values, inventory=inventory)
                (self.out / 'loaded').write_text(json.dumps(dict(player=player)))
                discard.reset_mock()
                course.lighten_load(g)
                self.assertEqual(discard.call_count, drops)
                if drops:
                    discard.assert_called_with(g, 'Steel War Axe', '0229bd', weapon=True)

    @patch('run_dark_brotherhood.time.sleep')
    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'leave_sanctuary')
    def test_chorrol_can_reply_to_dar_ma_and_resume(self, leave, travel, sleep):
        greeting = f'Native dialogue menu: actor={course.FORM}0280fa info={course.FORM}02809c choices=2'
        points = json.loads((course.DRIVER / 'paths.json').read_text())['chorrol']
        for interrupted in [False, True]:
            g = Mock()
            g.since.side_effect = [greeting if interrupted else ''] + [''] * (len(points) - 1)
            course.chorrol(g)
            self.assertEqual(g.move.call_count, len(points) + int(interrupted))
            if interrupted:
                g.key.assert_called_once_with('2')
                self.assertEqual(g.move.call_args_list[0].args, g.move.call_args_list[1].args)
            else:
                g.key.assert_not_called()
            g.save.assert_called_once_with('Chorrol')

    @patch('run_dark_brotherhood.time.sleep')
    @patch.object(course, 'equip_weapon')
    def test_dar_ma_can_greet_the_player_during_the_escape(self, equip, sleep):
        g = Mock()
        greeting = f'Native dialogue menu: actor={course.FORM}0280fa info={course.FORM}02809c choices=2'
        points = json.loads((course.DRIVER / 'paths.json').read_text())['south']
        g.since.side_effect = ['melee selection: actor=dynamic:player', '', '', greeting] + [''] * (len(points) - 3)
        course.stage_death(g)
        commands = [c.args[0] for c in g.move.call_args_list]
        self.assertEqual(commands.count('step ' + ' '.join(map(str, points[2]))), 2)
        self.assertEqual(g.dialogue.call_args.args[1], '02869c')
        self.assertEqual(commands[-1], 'use 002d89')
        self.assertEqual([c.args[0] for c in g.save.call_args_list], ['Staged', 'Flight'])

    @patch.object(course, 'door')
    @patch.object(course, 'path')
    def test_black_door_from_training_landing_and_main_hall(self, path, door):
        for x, y, landing in [(2644, 2109, True), (2131, 2120, True), (2000, 1900, True),
                              (2644, 1542, False), (1600, 1940, False)]:
            with self.subTest(x=x, y=y):
                g = Mock()
                g.wait.return_value = (None, 'CheydinhalSanctuary', str(x), str(y))
                path.reset_mock()
                course.leave_sanctuary(g)
                self.assertEqual(path.call_args_list[0].args[1], 'training-exit' if landing else 'cellar-exit')
                if landing:
                    g.move.assert_not_called()
                else:
                    g.move.assert_called_once_with('talk 02504f', 55)

    @patch('run_dark_brotherhood.time.sleep')
    def test_chorrol_handles_a_greeting_between_steps_but_preserves_other_timeouts(self, sleep):
        greeting = f'Native dialogue menu: actor={course.FORM}0280fa info={course.FORM}02809c choices=2'
        for route in ('chapel', 'mare', 'great-oak'):
            points = json.loads((course.DRIVER / 'paths.json').read_text())[route]
            g = Mock()
            g.move.side_effect = [1, TimeoutError()] + [2] * (len(points) - 1)
            g.since.side_effect = ['', greeting, greeting] + [''] * (len(points) - 2)
            course.walk_chorrol(g, route)
            g.key.assert_called_once_with('2')
            self.assertEqual(g.move.call_args_list[1].args, g.move.call_args_list[2].args)
            g = Mock()
            g.move.side_effect = TimeoutError()
            g.since.return_value = ''
            with self.assertRaises(TimeoutError):
                course.walk_chorrol(g, route)

    def test_potion_route_turns_at_the_foyer_before_the_training_door(self):
        g = Mock()
        g.wait.side_effect = [None, (None, 'CheydinhalSanctuaryTrainingRoom'), StopIteration]
        with self.assertRaises(StopIteration):
            course.potion(g)
        points = [p for c in g.walk.call_args_list for p in c.args[0]]
        self.assertIn([2304, 1128, 6384], points)
        self.assertEqual(points[-1], [2486, 2249, 6384])
        g.move.assert_called_with('use 04cf55')

    def test_office_approach_skirts_a_guardian_at_the_turn(self):
        for well in (True, False):
            for blocked in (True, False):
                with self.subTest(well=well, blocked=blocked):
                    g = Mock()
                    g.wait.return_value = (None, 'CheydinhalSanctuary', '4010', '1100')
                    g.move.side_effect = [0, TimeoutError() if blocked else 1, 2]
                    course.approach_ocheeva(g, 'CheydinhalSanctuary', well=well)
                    points = [tuple(p) for c in g.walk.call_args_list for p in c.args[0]]
                    self.assertNotIn((3647,1061,6384), points)
                    self.assertEqual((3540,1010,6385) in points, blocked)
                    self.assertEqual((3745,1056,6385) in points, not well and not blocked)
                    g.move.assert_any_call('step 3647 1061 6384', 5)
                    g.move.assert_called_with('step 3930 1056 6385', 4)

    def test_guards_are_bypassed_without_retaliation(self):
        g = Mock()
        g.since.return_value = ('melee hit committed: actor=content:oblivion.esm:0950d4 '
                                'id=123 victim=dynamic:player:0000000000000001')
        course.guarded(g, 'dungeon')
        g.walk.assert_called_once()
        g.kill.assert_not_called()

    def test_fort_grate_only_retaliates_after_detection_and_a_hit(self):
        from unittest.mock import patch
        detected = 'setstage quest=content:oblivion.esm:0253bd stage=35'
        hit = 'melee hit committed: actor=content:oblivion.esm:0314db id=1 victim=dynamic:player'
        for log in ('', hit, detected, detected + '\n' + hit):
            with self.subTest(log=log), patch.object(course, 'swing'), patch.object(
                    Path, 'read_text', return_value='{"mercenaries":[[1,2,3]]}'):
                game = Mock()
                game.since.return_value = log
                course.grate(game)
                self.assertEqual(game.kill.called, detected in log and hit in log)
                game.save.assert_called_once_with('Grate')

    @patch('oblivion_campaign_map.travel')
    @patch.object(course, 'door')
    @patch.object(course, 'path')
    def test_vicente_meeting_adapts_to_arrival_time(self, path, door, travel):
        for hour in (8, 11, 16):
            with self.subTest(hour=hour):
                game = Mock()
                game.wait.side_effect = [(None, hour), None, (None, 'CheydinhalSanctuaryQuarters'), None]
                course.return_to_vicente(game)
                if hour < 16:
                    game.rest.assert_called_once_with(16 - hour)
                else:
                    game.rest.assert_not_called()
                game.move.assert_called_with('talk 01846c', 35)
                game.walk.assert_called_once()

    @patch('run_dark_brotherhood.time.sleep')
    @patch.object(course, 'sheathe')
    def test_pursuit_across_the_summit_resumes_the_interrupted_leg(self, sheathe, sleep):
        for action in ('vault ', 'trek '):
            g = Mock()
            g.since.return_value = 'melee hit committed: actor=' + course.FORM + '06de56 id=1 victim=dynamic:player'
            course.defend_crossing(g, [1, 2, 3], action)
            g.kill.assert_called_once_with('06de56', 30)
            if action == 'trek ':
                g.move.assert_called_with('trek 1 2 3', 24)
            else:
                g.walk.assert_called_once_with([[1, 2, 3]])

    def test_crossing_does_not_attack_a_bystander(self):
        g = Mock()
        g.since.return_value = 'melee hit committed: actor=' + course.FORM + '06de56 id=1 victim=content:oblivion.esm:123456'
        course.defend_crossing(g, [1, 2, 3], 'trek ')
        g.kill.assert_not_called()
        self.assertEqual(g.move.call_count, 1)

    def test_unsafe_camp_skips_optional_wait_only(self):
        from oblivion_campaign_runtime import Game
        for flags in (0, 4, 8, 12):
            with self.subTest(flags=flags), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.return_value = (None, str(flags))
                Game.rest(g, 10, optional=True)
                self.assertEqual('Return' in [c.args[0] for c in g.key.call_args_list], flags in (0, 8))
                self.assertEqual(g.x.called, flags in (0, 8))
                self.assertEqual(g.wait.call_count, 2 if flags in (0, 8) else 1)

    def test_save_request_clears_before_next_load(self):
        from oblivion_campaign_runtime import Game

        for timed_out in (False, True):
            with self.subTest(timed_out=timed_out), tempfile.TemporaryDirectory() as directory:
                game = Mock(out=Path(directory))
                request = game.out / 'observer/save.txt'
                request.parent.mkdir()

                def acknowledge(_position, pattern, _timeout):
                    self.assertEqual(request.read_text(), 'BeforeReload\n')
                    if timed_out:
                        raise TimeoutError
                    return re.search(pattern, "'BeforeReload' is saved in 5ms")

                game.wait.side_effect = acknowledge
                if timed_out:
                    with self.assertRaises(TimeoutError):
                        Game.save(game, 'BeforeReload')
                else:
                    Game.save(game, 'BeforeReload')
                self.assertEqual(request.read_text().strip(), '')

    def test_acknowledged_movement_request_clears_before_next_load(self):
        from oblivion_campaign_runtime import Game, RetryableAction

        for acknowledgement in ('arrived', 'unavailable'):
            with self.subTest(acknowledgement=acknowledgement), tempfile.TemporaryDirectory() as directory:
                game = Mock(out=Path(directory), serial=0)
                request = game.out / 'observer/course.txt'
                request.parent.mkdir()

                def acknowledge(*_):
                    self.assertEqual(request.read_text(), '1 talk 01ec34\n')
                    return None, acknowledgement

                game.wait.side_effect = acknowledge
                if acknowledgement == 'unavailable':
                    with self.assertRaises(RetryableAction):
                        Game.move(game, 'talk 01ec34')
                else:
                    Game.move(game, 'talk 01ec34')
                self.assertEqual(request.read_text().strip(), '')

    def test_camp_waits_until_six_if_safe(self):
        with patch.object(course, 'trek') as trek, patch.object(course.time, 'sleep'):
            g = Mock()
            g.wait.return_value = (None, '20')
            course.river(g)
            g.rest.assert_called_once_with(10, optional=True)
            trek.assert_called_once_with(g, 'River')

    def test_river_crossing_keeps_swimming_toward_the_far_bank(self):
        game = Mock()
        course.trek(game, 'River')
        commands = [call.args[0] for call in game.move.call_args_list]
        self.assertIn('trek 152436 -2930 -49', commands)
        self.assertIn('step 153489 -3074 -100', commands)
        self.assertTrue(all(command.startswith('step ') for command in commands if command.endswith(' -100')))
        game.save.assert_called_once_with('River')

    @patch.object(course.time, "sleep")
    def test_neville_route_reaches_the_conversation_trigger_downstairs(self, sleep):
        game = Mock()
        game.wait.return_value = (None, 'SkingradSummitmistManor', '606', '-731.13')
        route = course.neville_route(game, [])
        self.assertLess(sum((a-b)**2 for a, b in zip(route[-1], (316,606,-731))), 300**2)
        game.reset_mock()
        balcony = (None, 'SkingradSummitmistManor', '-409', '-395')
        game.wait.side_effect = [balcony, (None, 'SkingradSummitmistManor', '420', '-731')]
        route = course.neville_route(game, [])
        game.rest.assert_called_once_with(24)
        self.assertLess(sum((a-b)**2 for a, b in zip(route[-1], (253,420,-731))), 300**2)
        game.wait.side_effect = [(None, "SkingradSummitmistManor", "-406", "-732")]
        route = course.neville_route(game, [])
        self.assertLess(sum((a-b)**2 for a, b in zip(route[-1], (-149,-406,-732))), 300**2)
        game.wait.side_effect = [balcony] * 3
        with self.assertRaises(TimeoutError):
            course.neville_route(game, [])
        game.reset_mock()
        route = course.neville_route(game, [course.FORM + '0852c1'])
        game.move.assert_not_called()
        self.assertEqual(route[-1], (285,191,-396))

    def test_neville_needs_a_real_conversation_even_after_waiting(self):
        game = Mock()
        game.wait.side_effect = [TimeoutError(), True]
        course.wait_for_conversation(game)
        game.rest.assert_called_once_with(6)
        game.reset_mock()
        game.wait.side_effect = TimeoutError()
        with self.assertRaises(TimeoutError):
            course.wait_for_conversation(game)
        self.assertEqual(game.rest.call_count, 3)

    def test_neville_remembers_the_scene_from_matildes_chapter(self):
        game = Mock()
        course.wait_for_conversation(game, [course.FORM + '0852c1'])
        game.wait.assert_not_called()
        game.rest.assert_not_called()
        course.wait_for_conversation(game, [course.FORM + '0852c9'])
        game.wait.assert_called_once()

    def test_wait_for_evening_uses_the_game_clock(self):
        import re
        for start, hours in ((4, 14), (18, 0), (23, 19)):
            with self.subTest(start=start):
                game = Mock()
                game.wait.return_value = re.match(r'(\d+)', str(start))
                course.wait_until(game, 18)
                game.move.assert_called_once_with('clock')
                if hours:
                    game.rest.assert_called_once_with(hours)
                else:
                    game.rest.assert_not_called()

    def test_ocheeva_can_be_in_another_room(self):
        from unittest.mock import patch
        import re
        g = Mock()
        g.move.side_effect = [10, 20, 30]
        events = {
            0: 'Course player CheydinhalSanctuary (0, 0, 0)',
            10: 'Course location CheydinhalSanctuaryTrainingRoom (2500, 1200, 6385)',
            20: 'Course player CheydinhalSanctuaryTrainingRoom (0, 0, 0)',
        }
        g.wait.side_effect = lambda pos, pattern, *_: re.search(pattern, events[pos])
        with patch.object(course, 'exit_room') as leave:
            course.orders(g)
        leave.assert_not_called()
        g.move.assert_any_call('talk 04cf55', 45)
        g.save.assert_called_once_with('Wanderer')

    @patch('run_dark_brotherhood.time.sleep')
    def test_interrupted_swing_only_draws_a_sheathed_weapon(self, sleep):
        for drawn in ('true', 'false'):
            with self.subTest(drawn=drawn):
                g = Mock()
                g.wait.return_value = {1: drawn}
                g.since.side_effect = ['', '', '', 'actor=' + course.FORM + '031002 killer=dynamic:player']
                course.Game.kill(g, '031002', 55)
                g.move.assert_any_call('stance')
                if drawn == 'true':
                    g.key.assert_not_called()
                else:
                    g.key.assert_called_once_with('f')
                g.shot.assert_called_once_with('sibylla')
                self.assertEqual(g.x.call_count, 2)

    def telaendril_state(self, cell, door, phase):
        event = dict(event='load-complete', live='live.json')
        (self.out / 'events.jsonl').write_text(json.dumps(event))
        actor = dict(actor=course.FORM + '0250fc', cell=course.FORM + cell,
                     door=course.FORM + door if door != 'null' else door, phase=phase)
        (self.out / 'live.json').write_text(json.dumps(dict(actor_ai=[actor])))

    def test_avoid_fighting_across_telaendrils_bed(self):
        g = Mock()
        g.out = self.out
        self.telaendril_state('04b94f', 'null', 6)
        g.since.return_value = f'Native NPC furniture: actor={course.FORM}0250fc ref={course.FORM}04bbd6 phase=3'
        with patch.object(course, 'exit_room'), patch.object(course, 'door'), \
                patch.object(course, 'wait_until') as wait, patch.object(course, 'purify') as attack:
            course.vigil(g)
        wait.assert_called_once_with(g, 22)
        attack.assert_called_once_with(g, '0250fc')

    def test_wait_for_telaendril_to_return_from_weekend_trip(self):
        g = Mock()
        cell = 'CheydinhalSanctuaryQuarters'
        g.out = self.out
        self.telaendril_state('04b94f', '04bbfd', 2)
        g.wait.side_effect = [None, TimeoutError(), None, (None, cell, '6257')]
        g.since.return_value = ''
        with patch.object(course, 'exit_room'), \
                patch.object(course, 'wait_until'), patch.object(course, 'door') as door, \
                patch.object(course, 'purify') as attack:
            course.vigil(g)
        g.rest.assert_called_once_with(24)
        door.assert_called_once_with(g, '01846c', cell)
        attack.assert_called_once_with(g, '0250fc')

    @patch.object(course.time, 'sleep')
    def test_intercept_telaendril_before_she_leaves_again(self, sleep):
        from unittest.mock import call
        self.telaendril_state('005e12', '007a6c', 2)
        g = Mock(out=self.out)
        g.since.return_value = f'actor={course.FORM}0250fc package={course.FORM}026f57 phase=1->2'
        g.wait.side_effect = [None, TimeoutError(), None, (None, 'CheydinhalSanctuaryQuarters', '6384'),
                              (None, 'CheydinhalSanctuaryQuarters', '6257')]
        with patch.object(course, 'exit_room'), patch.object(course, 'wait_until') as wait, \
                patch.object(course, 'door'), patch.object(course, 'purify') as attack:
            course.vigil(g)
        self.assertEqual(wait.call_args_list, [call(g, 1), call(g, 21)])
        g.wait.assert_any_call(g.mark.return_value,
                               f'actor={course.FORM}0250fc package={course.FORM}026f5[46] .*reason=action-started', 90)
        g.rest.assert_not_called()
        attack.assert_called_once_with(g, '0250fc')

    def test_meet_telaendril_at_the_upper_door_after_return(self):
        self.telaendril_state('005e12', '007a6c', 2)
        g = Mock(out=self.out)
        g.wait.side_effect = [None, None, (None, 'CheydinhalSanctuaryQuarters', '6400')]
        with patch.object(course, 'exit_room'), patch.object(course, 'wait_until'), \
                patch.object(course, 'door'), patch.object(course, 'purify') as attack:
            course.vigil(g)
        g.walk.assert_not_called()
        attack.assert_called_once_with(g, '0250fc')

    def test_follow_telaendril_on_the_correct_floor(self):
        import re
        for height, last in ((6392.875, [3639, 877, 6384]), (6129, [3892, -51, 6256])):
            with self.subTest(height=height):
                g = Mock()
                g.out = self.out
                self.telaendril_state('005e12', '007a6c', 2)
                g.move.side_effect = [2, 3]
                logs = {0: '',
                        2: f'Course location CheydinhalSanctuary (4161, 466, {height})'}
                g.wait.side_effect = lambda pos, pattern, *_: re.search(pattern, logs[pos])
                with patch.object(course, 'exit_room'), patch.object(course, 'wait_until'), \
                        patch.object(course, 'purify') as attack:
                    course.vigil(g)
                g.move.assert_any_call('locate 0250fc')
                self.assertEqual(g.walk.call_args.args[0][-1], last)
                attack.assert_called_once_with(g, '0250fc')

    def test_combined_report_rejects_missing_and_repeated_chapters(self):
        from oblivion_campaign_report import combine
        chapters = dict(first=['one'], middle=['two'], last=['three'])
        run = self.out / 'run'
        for name in ('first', 'last'):
            (run / name).mkdir(parents=True)
            (run / name / 'verified.json').touch()
        for runs, message in (([run], 'Missing'), ([run, run], 'Duplicate')):
            with self.assertRaisesRegex(ValueError, message):
                combine(self.out / 'report', runs, self.out / 'seed', chapters)
