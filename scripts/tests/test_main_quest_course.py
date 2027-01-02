from pathlib import Path
import sys
import unittest
import unittest.mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_main_quest as course
from verify_noon_inscription import form


class DeliveryTest(unittest.TestCase):
    def test_weynon_retreats_from_the_ridge_before_using_the_map(self):
        from unittest.mock import Mock, call, patch

        route = course.route('shore-retreat')
        for position, retreat in (('45319.48, 83640.67, 562.77', True), ('47073, 82958, 298', False)):
            with self.subTest(position=position), patch.object(course.time, 'sleep'):
                game = Mock()
                game.wait.return_value = (None, position)
                with patch.object(course, 'travel', game.use_map):
                    course.weynon(game)

                path = [call.move(f'trek {x} {y} {z}', 55) for x, y, z in route[1:]] if retreat else []
                path += [call.rest(1)] if retreat else []
                game.assert_has_calls([*path, call.use_map(game, 'Weynon Priory',
                    arrival_notice=f'setstage quest={course.FORM}0133bf stage=10'), call.move('talk 02461d', 60)])
                self.assertEqual(game.rest.call_count, int(retreat))

    def test_west_road_checks_the_bend_and_rear_guard_before_resting(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        defeated = set(course.WEST_ENEMIES)
        with patch.object(course, 'defeated_on_load', return_value=defeated), patch.object(
                course, 'protect_west_patrol', g.protect):
            course.west_road(g)
        self.assertEqual(g.walk.call_args_list[1].args[0][-1], (70038,75852,867))
        g.assert_has_calls([call.walk([(68968,76136,921)]), call.protect(g, defeated),
                            call.walk([(68368,76119,929)])])
        g.assert_has_calls([call.move('trek 67686 76069 1041', 45), call.protect(g, defeated), call.rest(1)])

    def test_west_patrol_engages_only_nearby_survivors(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.since.return_value = 'actor=' + form(0x55D9A) + ' killer=null'
        g.wait.side_effect = [(None, 'false'), (None, 'true')]
        with patch.object(course, 'fight_with_allies') as fight:
            course.protect_west_patrol(g, {form(0x55D9B)})
            fight.assert_not_called()
            course.protect_west_patrol(g, {form(0x55D9B)})
            fight.assert_called_once_with(g, form(0x6D70D), 45)
        self.assertEqual([c.args[0] for c in g.move.call_args_list], ['blocker 06d70d 700'] * 2)

    def test_rescue_defends_only_against_cultists_who_hit_the_player(self):
        from unittest.mock import Mock, patch
        for attacker in (None, '024f40', '024f41'):
            with self.subTest(attacker=attacker), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.return_value = (None, 'LakeArriusShrineDagon', '4300')
                g.since.return_value = 'melee hit committed: actor=' + course.FORM + (
                    attacker or '024e3b') + ' id=1 victim=dynamic:player'
                course.rescue(g)
                g.click.assert_any_call(310, 596)
                self.assertEqual([k.args[0] for k in g.kill.call_args_list], [attacker] if attacker else [])
                self.assertEqual([k.args[0] for k in g.save.call_args_list], ['Released', 'Xarxes'])

    def test_first_edition_waits_for_the_current_opening_only(self):
        from unittest.mock import Mock, patch
        service = 'actor=' + form(0x1D158) + ' package=' + form(0x1DC57)
        start = service + ' phase=0->1 reason=package-selected\n'
        unlocked = service + ' door=' + form(0x2C3DD) + ' locked=0'
        for trace, pending in [('', False), (start + unlocked, False),
                               (unlocked + start + 'another service-location-reached', True)]:
            with self.subTest(pending=pending), patch.object(course.time, 'sleep'), patch.object(
                    course, 'travel'), patch.object(course, 'cross'):
                g = Mock()
                g.wait.return_value = (None, '1')
                g.since.return_value = trace
                course.first_edition(g)
                self.assertEqual(unlocked in [c.args[1] for c in g.wait.call_args_list], pending)
                g.save.assert_called_once_with('Sponsor')

    def test_regroup_in_works_only_when_baurus_is_behind(self):
        from unittest.mock import Mock
        for y, end in [('1686', 1182), ('202', -307), (None, None)]:
            with self.subTest(y=y):
                g = Mock()
                g.since.return_value = 'passed' if y is None else ''
                g.wait.return_value = (None, y)
                course.regroup_in_works(g, 0, course.re.compile('passed'))
                if end is None:
                    g.move.assert_not_called()
                    g.walk.assert_not_called()
                else:
                    self.assertEqual(g.walk.call_args.args[0][-1][1], end)

    def test_works_passes_baurus_only_if_he_is_still_at_the_wheel(self):
        from unittest.mock import Mock, patch
        transition = f'actor={form(0x32A17)} package={form(0x22B8F)} reason=door-transition-complete'
        for x, y, crossed, detour in [(4164,3714,False,True), (4337,3639,False,True),
                                      (4337,3646,False,True), (4368,3725,False,False),
                                      (4100,3200,False,False), (4164,3714,True,False)]:
            with self.subTest(x=x, y=y, crossed=crossed), patch.object(course.time, 'sleep'), patch.object(
                    course, 'defeated_on_load', side_effect=StopIteration) as loaded:
                g = Mock()
                g.since.side_effect = [''] * 6 + [transition if crossed else '', transition]
                g.wait.side_effect = [None, (None, 'true'), (None, str(x), str(y)), (None, str(y)), None]
                with self.assertRaises(StopIteration):
                    course.works(g)
                loaded.assert_called_once_with(g)
                self.assertEqual(g.walk.called, detour)
                if detour:
                    self.assertEqual(g.walk.call_args.args[0][-1], (4760,3710,5406))
                self.assertEqual(g.move.call_args_list[-1].args[0], 'locate 032a17' if crossed else 'approach 032a17')

    def test_open_the_gate_if_baurus_has_already_reached_the_exit(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        g.since.return_value = ''
        g.wait.side_effect = [None, (None, 'true'), (None, '4337', '3643'), (None, '-306'), None]
        with patch.object(course.time, 'sleep'), patch.object(course, 'defeated_on_load',
                return_value={form(0x6AF1B), form(0x6B60C)}), patch.object(course, 'fight_with_allies') as fight, \
                patch.object(course, 'follow_baurus') as follow, patch.object(course, 'regroup_in_works'), \
                patch.object(course, 'cross'):
            course.works(g)
        g.rest.assert_called_once_with(1, optional=True)
        g.move.assert_any_call('use 06aed7')
        g.wait.assert_any_call(g.move.return_value, 'result=animated ref=' + form(0x6AED7))
        self.assertEqual(fight.call_args_list, [call(g, form(0x6AF1A), 20), call(g, form(0x6AF1D), 20)])
        follow.assert_called_once()
        g.save.assert_called_once_with('Works')

    def test_works_stops_for_attacking_crab(self):
        from unittest.mock import Mock, patch
        for early in (True, False):
            with self.subTest(early=early), patch.object(course, 'defeated_on_load',
                    return_value={form(0x6AF1B), form(0x6AF1D)}), patch.object(
                    course, 'fight_with_allies') as fight, patch.object(course, 'follow_baurus'), patch.object(course, 'regroup_in_works'), patch.object(course, 'cross'):
                g = Mock()
                transition = f'actor={form(0x32A17)} package={form(0x22B8F)} reason=door-transition-complete'
                hit = f'melee selection: actor={form(0x6B60C)} group=handtohandattackleft'
                g.since.side_effect = [transition, hit]
                g.wait.side_effect = [None, (None, 'true'), None, hit if early else TimeoutError()]
                course.works(g)
                self.assertRegex(hit, g.wait.call_args.args[1])
                steps = [c.args[0] for c in g.move.call_args_list if c.args[0].startswith('step')]
                self.assertEqual(steps, [] if early else ['step 5729 1053 5404'])
                fight.assert_called_once_with(g, form(0x6B60C), 20)

    def setUp(self):
        self.state = dict(
            player=dict(cell=course.HOUSE, birthsign=form(0x1FD9D), inventory=[],
                        actor_values={'health.current': 50}, **{'class': form(0x23787)}),
            quests=[dict(quest=form(0x1E723), stage=100, running=False),
                    dict(quest=course.DELIVER, stage=100, running=False, journal=[dict(stage=100)]),
                    dict(quest=course.FIND_HEIR, stage=10, running=True, journal=[dict(stage=10)])],
            spoken_dialogue_infos=[form(0x1E74A), form(0x1E74E)])

    def test_every_chapter_has_a_journal_scene(self):
        from oblivion_campaign_report import MAIN_SCENES
        self.assertEqual(set(course.CHAPTERS), set(MAIN_SCENES))

    def test_checkpoint_names_identify_one_verification_branch(self):
        names = [name.casefold() for _, saves in course.CHAPTERS.values() for name in saves]
        self.assertEqual(len(names), len(set(names)))

    @unittest.mock.patch.object(course.time, "sleep")
    def test_mine_follows_drift_then_handles_a_joint_attack_before_resting(self, sleep):
        from unittest.mock import Mock, call
        g = Mock()
        g.since.return_value = 'melee hit committed: actor=' + form(0x9820A) + ' id=3 victim=dynamic:player'
        g.wait.side_effect = [None, (None, 'true'), (None, '969'), (None, '1040', '300'), (None, '2054', '657'), None]
        course.workings(g)
        self.assertIn('step 808 427 -98', [c.args[0] for c in g.move.call_args_list])
        self.assertEqual(g.kill.call_args_list[0], call('098209', 48, 24, reach=110))
        self.assertEqual([c for c in g.method_calls if c[0] in ('save', 'rest')], [
            call.rest(1), call.save('FirstBrother'), call.save('SecondBrother'), call.rest(1), call.save('PullRope')])

    @unittest.mock.patch.object(course.time, "sleep")
    def test_mine_east_branch_returns_around_the_supports(self, sleep):
        from unittest.mock import Mock
        for position, by_post in [(('2194', '601'), False), (('2170', '793'), True)]:
            g = Mock()
            g.since.return_value = ''
            g.wait.side_effect = [None, (None, 'true'), (None, '-23'), (None, '-75', '200'),
                                  (None, *position), (None, '2133', '1244'), None]
            course.workings(g)
            moves = [c.args[0] for c in g.move.call_args_list]
            self.assertIn('step 2073 841 -102', moves)
            self.assertEqual('step 2100 715 -98' in moves, by_post)
            self.assertEqual(g.walk.call_args_list[2].args[0], [(2073,841,-102), (2074,991,-100)])
            g.save.assert_called_with('PullRope')

    @unittest.mock.patch.object(course.time, "sleep")
    def test_mine_reaches_the_rope_side_of_the_post_from_the_north(self, sleep):
        from unittest.mock import Mock
        for x, y in [('2203', '1236'), ('1678', '1518')]:
            g = Mock()
            g.since.return_value = ''
            casts = 5 if x == '1678' else 0
            cast = Mock()
            cast.group.side_effect = ['onehandstagger'] + ['native cast release'] * 4
            g.wait.side_effect = [None, (None, 'true'), (None, '348'), (None, '230', '210'),
                                  (None, x, y), *([cast] * casts), (None, '1870', '1100'), None]
            course.workings(g)
            steps = [c.args[0] for c in g.move.call_args_list if c.args[0].startswith('step ')]
            self.assertEqual(sum(c.args == ('c',) for c in g.key.call_args_list), casts)
            if x == '1678':
                self.assertEqual(steps[-3:], ['step 1762 800 -96', 'step 1785 999 -98', 'step 1794 1152 -86'])
                g.kill.assert_any_call('09820b', 45, 24, counter=True)
            else:
                self.assertEqual(steps[-4:], ['step 1762 800 -96', 'step 1785 999 -98',
                                              'step 1906 1173 -94', 'step 2042 1258 -98'])
            g.save.assert_called_with('PullRope')

    def test_mine_opens_wall_early_only_for_a_trapped_brother(self):
        from unittest.mock import Mock, call, patch
        for x, third, start in [('1885.47', (None, '1900', '1122'), 0),
                                ('1843', (None, '2266', '982'), 5),
                                ('1825', (None, '1779', '747'), 0), ('2486.32', None, 0)]:
            with self.subTest(x=x), patch.object(course.time, 'sleep'):
                g = Mock()
                early = third is None
                player = (None, '839', '598') if start else (None, '-300', '100')
                g.since.return_value = ''
                g.wait.side_effect = [None, (None, 'true'), (None, '-300'), player, (None, x, '1100'), third, None]
                course.workings(g)
                self.assertEqual(g.walk.call_args_list[1], call(course.MINE_DRIFT[start:]))
                if third and third[2] == '747':
                    self.assertEqual(g.walk.call_args_list[2], call([(1785,999,-98)]))
                    self.assertEqual(g.walk.call_args_list[3].args[0][0], (1785,999,-98))
                elif not early:
                    self.assertEqual(g.walk.call_args_list[2].args[0][-1],
                                     (2100,980,-96) if start else (2055,1140,-98))
                rope = call.move('use 07047f')
                self.assertEqual(g.method_calls.count(rope), 1)
                self.assertEqual(g.method_calls.index(rope) < g.method_calls.index(call.save('SecondBrother')), early)
                self.assertEqual([k.args[0] for k in g.kill.call_args_list], ['098209', '09820b', '09820a'])
                self.assertEqual(g.save.call_args_list, [
                    call('FirstBrother'), call('SecondBrother'), call('PullRope')])

    def test_sancre_road_keeps_every_waypoint_and_saves_before_unlocking(self):
        from unittest.mock import Mock, call
        g = Mock()
        for chapter in ('sancre-road', 'sancre-ridge', 'sancre-entry'):
            course.CHAPTERS[chapter][0](g)
        road = course.route('sancre-road')
        sections = [c.args[0] for c in g.walk.call_args_list[-3:]]
        self.assertEqual(sum(sections, []), road)
        self.assertEqual([section[-1] for section in sections], [road[89], road[179], road[-1]])
        self.assertEqual([c for c in g.method_calls if c[0] in ('save', 'move')], [
            call.move('use 031468'), call.save('Foothills'), call.save('SancreRidge'),
            call.move('aim 092e65 90'), call.save('SancreApproach'),
            call.move('use 092e65'), call.save('SancreEntry')])

    def test_sancre_descent_leaves_the_open_door_alone_and_waits_for_the_gate(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.sancre_descent(g)
        path = course.route('sancre-descent')
        self.assertEqual(g.method_calls[1:], [
            call.walk(path[:13]), call.move('use 033feb'),
            call.wait(g.move.return_value, 'result=animated ref=' + form(0x33FEB)),
            call.walk(path[13:]), call.move('aim 096a12 36'), call.shot('lever'),
            call.move('use 096a12'),
            call.wait(g.move.return_value, f'activate-script ref={form(0x96A0B)} activator={form(0x96A12)}'),
            call.save('SancreGate')])

    def test_sancre_gate_requires_the_lever_before_the_gate_opens(self):
        from unittest.mock import Mock
        trace = Mock()
        events = course.SANCRE_GATE_EVENTS
        trace.read_text.return_value = '\n'.join(events)
        course.verify_events(trace, events)
        for changed in [events[:1] + events[2:], events[:1] + events[2:3] + events[1:2] + events[3:]]:
            trace.read_text.return_value = '\n'.join(changed)
            with self.assertRaises(ValueError):
                course.verify_events(trace, events)

    def test_sancre_gate_checks_both_activators_and_completed_motion(self):
        refs = []
        for ref, source in [(0x96A12, 'dynamic:player:0000000000000001'), (0x96A0B, form(0x96A12))]:
            refs.append({'key': form(ref), 'custom_state': {'obscript.last_activator': source,
                         'obscript.animation_group': 'forward', 'obscript.animation_progress': 1.0}})
        course.check_sancre_gate({'references': refs})
        for ref in refs:
            for field, value in [('last_activator', None), ('animation_group', 'backward'),
                                 ('animation_progress', .76)]:
                with unittest.mock.patch.dict(ref['custom_state'], {'obscript.' + field: value}):
                    with self.assertRaisesRegex(ValueError, 'Incomplete Sancre Tor'):
                        course.check_sancre_gate({'references': refs})

    def test_rielus_handles_contact_on_the_stairs_and_at_the_top(self):
        from unittest.mock import Mock, call, patch
        for hit in ('', 'melee hit committed: actor=' + form(0x364C8) + ' weapon=sword victim=dynamic:player'):
            g = Mock()
            g.since.return_value = hit
            with self.subTest(hit=hit), patch.object(course.time, 'sleep'):
                course.rielus(g)
            path = course.route('rielus')
            g.walk.assert_called_once_with(path[:17])
            self.assertEqual([c.args[0] for c in g.move.call_args_list],
                             [f'step {x} {y} {z}' for x, y, z in path[17:18 if hit else None]])
            g.kill.assert_called_once_with('0364c8', 55, reach=118, counter=True)
            self.assertEqual(g.dialogue.call_args_list, [call(g.mark.return_value, line) for line in
                             ('036647', '036662', '036666', '036667')])
            g.save.assert_called_once_with('RielusFreed')

    def test_judgment_enters_both_halls_with_only_rielus_freed(self):
        from unittest.mock import Mock, call
        g = Mock()
        course.judgment(g)
        self.assertEqual([c for c in g.method_calls if c[0] in ('walk', 'move', 'save')], [
            call.walk(course.route('sancre-exit')), call.move('use 033fd3'),
            call.walk(course.route('sancre-hub')), call.move('aim 0341fc 60'),
            call.move('use 0341fc'), call.save('Judgment')])
        freed = {'type': 'number', 'value': 1}
        state = {'quests': [{'quest': form(0x1E72B), 'stage': 50, 'running': True}],
                 'references': [{'key': form(0x364C9), 'enabled': True, 'custom_state': {'obscript.ghost': True}}],
                 'script_instances': [{'unit': form(0x26EAC) + '@oblivion.esm/quest/unit=0', 'locals': [freed]}],
                 'player': {'cell': form(0x3447B), 'actor_values': {'health.current': 10}}}
        course.check_freed_blades(state, 0x3447B, 1)
        with self.assertRaises(ValueError):
            course.check_freed_blades(state, 0x33FD1, 1)
        with unittest.mock.patch.dict(state['references'][0]['custom_state'], {'obscript.ghost': False}):
            with self.assertRaises(ValueError):
                course.check_freed_blades(state, 0x3447B, 1)
        for freed['value'] in (0, 2):
            with self.assertRaises(ValueError):
                course.check_freed_blades(state, 0x3447B, 1)

    def test_casnar_passes_the_open_western_door_and_fights_the_second_guardian(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.casnar(g)
        path = course.route('casnar')
        self.assertEqual([c for c in g.method_calls if c[0] in ('walk', 'move', 'kill', 'shot', 'save')], [
            call.walk(path[:10]), call.move('use 096a4d'), call.walk(path[10:]),
            call.kill('0364ce', 55, reach=118, counter=True), call.walk(path[-2:-1]), call.move('aim 0364cd 78'),
            call.shot('casnar'), call.save('CasnarFreed')])

    def test_prison_route_retraces_the_open_hall_from_the_landing(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.prison_entrance(g)
        self.assertEqual([c for c in g.method_calls if c[0] in ('walk', 'move', 'save')], [
            *[call.move(f'step {x} {y} {z}') for x, y, z in reversed(course.route('casnar')[:-2])],
            call.move('use 0344b2'),
            call.walk(course.route('prison-hall')), call.move('use 0341fe'), call.save('PrisonEntrance')])

    def test_prison_return_only_fights_a_nearby_blocking_ghost(self):
        from unittest.mock import Mock, patch
        for blocked in (True, False):
            with self.subTest(blocked=blocked), patch.object(course.time, 'sleep'):
                g = Mock()
                g.move.side_effect = [TimeoutError('stalled')] + [0] * 100
                g.wait.return_value = (None, 'true' if blocked else 'false')
                if blocked:
                    course.prison_entrance(g)
                    g.kill.assert_called_once_with('096aa0', 55, reach=115)
                    self.assertEqual(g.move.call_args_list[0].args[0], g.move.call_args_list[4].args[0])
                else:
                    with self.assertRaisesRegex(TimeoutError, 'stalled'):
                        course.prison_entrance(g)
                    g.kill.assert_not_called()
                    g.save.assert_not_called()

    def test_recheck_a_crowded_landing_without_fighting_the_same_ghost_twice(self):
        from unittest.mock import Mock, call
        for cleared in (False, True):
            with self.subTest(cleared=cleared):
                g = Mock()
                g.wait.return_value = (None, 'true')
                g.move.side_effect = [TimeoutError(), 0, 0, 0] * 2 + [0 if cleared else TimeoutError(), 0]
                args = (g, [(4962, 9296, -848)], ('0b12d8', '0b12db'))
                if cleared:
                    course.pass_hostiles(*args, radius=240)
                else:
                    with self.assertRaises(TimeoutError):
                        course.pass_hostiles(*args, radius=240)
                self.assertEqual(g.kill.call_args_list, [call(ref, 55, reach=115) for ref in args[2]])
                self.assertEqual(g.move.call_args_list.count(call('step 4962 9296 -848')), 3)

    def test_warden_route_saves_before_and_after_taking_the_key_and_crossing(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'loot_by_title') as loot:
            course.warden(g)
        self.assertEqual(g.walk.call_args_list, [call(course.route("warden")[:9]), call(course.route("warden")[9:])])
        self.assertEqual([c for c in g.method_calls if c[0] in ('move', 'kill', 'save')], [
            call.move('use 05151b'), call.kill('035de3', 55, reach=118, counter=True),
            call.save('WardenDefeated'), call.move('use 035de3'), call.save('KastavKeyTaken'),
            call.move('use 0b1301'), call.move('step 3532 5345 -144'), call.save('BeyondPrisonDoor')])
        self.assertEqual(loot.call_args.args[1][0][1], 'kastav')

    def test_prison_key_cannot_be_duplicated_or_used_without_crossing(self):
        from verify_sancre_prison_key import check_state
        key = {'base': form(0x35DAB), 'count': 1}
        player = {'cell': form(0x35D91), 'actor_values': {'health.current': 30},
                  'inventory': [key], 'position': [0, 10]}
        warden = {'key': form(0x35DE3), 'inventory': [key]}
        door = {'key': form(0xB1301), 'position': [0, 20], 'lock_level': -70, 'custom_state': {'locked': False}}
        state = {'player': player, 'references': [warden, door]}
        with self.assertRaisesRegex(ValueError, 'ownership'):
            check_state(state, 'save', looted=True, crossed=True)
        warden['inventory'].clear()
        with self.assertRaisesRegex(ValueError, 'wrong side'):
            check_state(state, 'save', looted=True, crossed=True)
        player['position'][1] = 30
        check_state(state, 'save', looted=True, crossed=True)

    def test_valdemar_waits_for_the_spirit_at_the_guardian_before_saving(self):
        from unittest.mock import Mock, call
        g = Mock()
        course.valdemar(g)
        path = course.route('valdemar')
        self.assertEqual(g.method_calls[1:], [
            call.walk(path), call.mark(), call.kill('0364bf', 55, reach=118, counter=True),
            call.wait(g.mark.return_value, f'moveto ref={form(0x364BE)} marker={form(0x364BF)}'),
            call.walk(path[-2:-1]), call.move('aim 0364be 78'),
            call.shot('valdemar'), call.save('ValdemarFreed')])

    def test_catacombs_route_exits_prison_and_crosses_both_halls(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'pass_hostiles') as fight:
            course.catacombs_hall(g)
        self.assertEqual([c for c in g.method_calls if c[0] in ('move', 'save')], [
            call.move('step 2524 3313 -400'), call.move('use 035db2'), call.save('PrisonReturn'),
            call.move('use 0341fc'), call.move('use 0344b1'), call.save('CatacombsHall')])
        sections = [c.args[0] for c in g.walk.call_args_list]
        self.assertEqual(fight.call_args_list[0].args[1], course.route('valdemar')[-3::-1])
        self.assertIn('0b12db', fight.call_args_list[0].args[2])
        self.assertIn("0b12dc", fight.call_args_list[0].args[2])
        self.assertEqual(fight.call_args_list[0].kwargs, {"radius": 240})
        self.assertEqual(fight.call_args_list[1].args[1] + sections[1], list(reversed([p for p in course.route('warden')
                                                               if p != [2609,3328,-400]])))
        self.assertEqual(sections[-1], course.route('catacombs-hall'))

    def test_alain_requires_all_four_spirits_in_course_order(self):
        from unittest.mock import Mock
        g = Mock()
        course.alain(g)
        g.kill.assert_called_once_with('033cd9', 55, reach=118, counter=True)
        g.save.assert_called_once_with('AlainFreed')
        refs = [{'key': form(ref), 'enabled': True, 'custom_state': {'obscript.ghost': True}}
                for ref in (0x364C9, 0x364CD, 0x364BE, 0x35DAD)]
        state = {'quests': [{'quest': form(0x1E72B), 'stage': 53, 'running': True}],
                 'references': refs,
                 'script_instances': [{'unit': form(0x26EAC) + '@oblivion.esm/quest/unit=0',
                                       'locals': [{'type': 'number', 'value': 4}]}],
                 'player': {'cell': form(0x33C05), 'actor_values': {'health.current': 10}}}
        course.check_freed_blades(state, 0x33C05, 4)
        for ref in refs:
            with unittest.mock.patch.dict(ref['custom_state'], {'obscript.ghost': False}):
                with self.assertRaisesRegex(ValueError, '4 freed Blades'):
                    course.check_freed_blades(state, 0x33C05, 4)

    def test_tomb_waits_for_dispelling_before_taking_the_armor(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.tiber_tomb(g)
        self.assertEqual([c for c in g.method_calls if c[0] in ('move', 'save')], [
            call.move('use 033ca8'), call.move('use 0344b2'), call.move('use 03c03e'),
            call.save('ShrineDispelled'), call.move('aim 033c3e 15'),
            call.move('use 033c3e'), call.save('ArmorRecovered')])
        g.reset_mock()
        def stalled(pos, event, *args):
            if event.endswith('stage=70'):
                raise TimeoutError('barrier')
        g.wait.side_effect = stalled
        with self.assertRaisesRegex(TimeoutError, 'barrier'):
            course.tiber_tomb(g)
        g.save.assert_not_called()
        self.assertNotIn(call.move('use 033c3e'), g.method_calls)

    def test_return_from_tomb_requires_the_scripted_cuirass_outside(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        g.wait.return_value = (None, "false")
        with patch.object(course.time, 'sleep'):
            course.sancre_return(g)
        g.rest.assert_called_once_with(8)
        self.assertEqual(g.move.call_args_list[:3], [call('use 033c47'), call('use 0341fb'), call('use 033fd2')])
        g.kill.assert_not_called()
        g.reset_mock()
        g.wait.return_value = (None, 'true')
        course.sancre_return(g)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['0087a6', '165bda', '165bd8'])
        g.save.assert_called_once_with('SancreReturn')
        armor = {'base': form(0x1FECF), 'count': 1, 'script_owner': 'dynamic:inventory-script:17'}
        state = {'quests': [{'quest': form(0x1E72B), 'stage': 80, 'running': True}],
                 'script_instances': [{'unit': form(0x26EAE) + '@oblivion.esm/object/unit=0',
                                       'context': armor['script_owner']}],
                 'player': {'cell': form(0xDD6D), 'inventory': [armor], 'actor_values': {'health.current': 10}}}
        self.assertEqual(course.check_cuirass(state, 0xDD6D), armor['script_owner'])
        with self.assertRaises(ValueError):
            course.check_cuirass(state, 0x33FD1)
        armor['script_owner'] = 'dynamic:inventory-script:18'
        with self.assertRaisesRegex(ValueError, 'Missing armor script'):
            course.check_cuirass(state, 0xDD6D)

    def test_carry_armor_intercepts_both_archers_at_the_bend(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, 'true'), StopIteration]
        with self.assertRaises(StopIteration):
            course.carry_armor(g)
        self.assertEqual(g.kill.call_args_list, [call(actor, 52, reach=115, counter=True)
                                                 for actor in ('0a7108', '0a7111')])

    def test_skeleton_archer_can_stop_at_either_bend_or_follow_to_the_top(self):
        from unittest.mock import Mock, patch
        for stop in range(3):
            with self.subTest(stop=stop):
                g = Mock()
                answers = iter('true' if i == stop else 'false' for i in range(3))
                g.move.side_effect = lambda command: command
                g.wait.side_effect = lambda pos, *_: (
                    None, next(answers) if pos and pos.startswith('blocker 165be4 ') else 'false')
                with patch.object(course, 'defensive_walk'), patch.object(course.time, 'sleep'), \
                        patch.object(course, 'travel', side_effect=StopIteration), self.assertRaises(StopIteration):
                    course.carry_armor(g)
                g.kill.assert_called_once_with('165be4', 52, reach=115, counter=True)
                self.assertEqual([c.args[0] for c in g.move.call_args_list if '165be4' in c.args[0]],
                                 ['blocker 165be4 1500'] * 2 + ['blocker 165be4 1800'])

    def test_carry_armor_enters_the_great_hall_before_meeting_martin(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        g.wait.return_value = (None, 'false')
        with patch.object(course.time, 'sleep'), patch.object(course, 'travel') as travel, \
                patch('run_dark_brotherhood.wait_until') as wait:
            with patch.object(course, 'defensive_walk') as defend:
                course.carry_armor(g)
        road = course.route('sancre-road')[:-44:-1]
        defend.assert_called_once_with(g, road[-9:])
        g.move.assert_any_call('blocker 165bd0 1200')
        travel.assert_called_once_with(g, 'Cloud Ruler Temple')
        self.assertEqual(g.walk.call_args_list, [call(road[:21]), call(road[21:-16]), call(road[-16:-9]),
                                                 call(course.route('return-temple'))])
        g.kill.assert_not_called()
        self.assertEqual(g.move.call_args_list[-2:], [call('use 031494'), call('aim 01e745 72')])
        wait.assert_called_once_with(g, 10)
        g.save.assert_called_once_with('ArmorAtTemple')

    def test_martin_assigns_miscarcand_after_accepting_the_armor(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.deliver_armor(g)
        g.move.assert_called_once_with('talk 01e745', 60)
        self.assertEqual(g.dialogue.call_args_list, [call(g.move.return_value, info)
                                                    for info in ('026d6e', '026ef5', '026efd')])
        g.save.assert_called_once_with('MiscarcandAssigned')
        g.reset_mock()
        g.dialogue.side_effect = [None, TimeoutError('assignment')]
        with patch.object(course.time, 'sleep'), self.assertRaises(TimeoutError):
            course.deliver_armor(g)
        g.save.assert_not_called()

    def test_stone_conversation_waits_for_the_council_request(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.deliver_stone(g)
        self.assertEqual([c.args[1] for c in g.dialogue.call_args_list],
                         ['0270ea', '0a31c4', '0270ff', '026ef7', '027101', '027102',
                          '09ce82', '09ce83', '09ce84', '027103'])
        self.assertEqual(g.key.call_count, 9)
        g.save.assert_called_once_with('DefenseOfBrumaAssigned')
        g.reset_mock()
        g.dialogue.side_effect = [None] * 9 + [TimeoutError('council')]
        with self.assertRaises(TimeoutError):
            course.deliver_stone(g)
        g.save.assert_not_called()

    def test_ritual_placement_must_match_the_flag_and_run_once(self):
        from verify_ritual_stone import MARTIN, PACKAGE, QUEST, QUEST_SCRIPT, STONE, check_callback, check_state
        from unittest.mock import Mock
        stone = {'key': STONE, 'enabled': False, 'deleted': False}
        flag = {'value': 0}
        state = {'references': [stone], 'script_instances': [
            {'context': QUEST, 'unit': QUEST_SCRIPT, 'locals': [None] * 4 + [flag]}]}
        check_state(state, 'before', False)
        stone['enabled'] = True
        with self.assertRaisesRegex(ValueError, 'placement flag'):
            check_state(state, 'after', True)
        flag['value'] = 1
        check_state(state, 'after', True)
        log = Mock()
        event = f'Native AI package done: actor={MARTIN} package={PACKAGE}\n'
        log.read_text.return_value = event
        check_callback(log, 1)
        with self.assertRaisesRegex(ValueError, 'callback'):
            check_callback(log, 0)
        log.read_text.return_value = event * 2
        with self.assertRaisesRegex(ValueError, 'callback'):
            check_callback(log, 1)

    def test_summons_arrives_during_court_hours(self):
        from unittest.mock import Mock, patch
        for hour, delay in [(0, 9), (9, None), (15, None), (16, 17), (23, 10)]:
            g = Mock()
            g.wait.return_value = (None, str(hour))
            with patch.object(course, 'travel') as travel, patch.object(course, 'cross') as cross:
                course.council_road(g)
            travel.assert_called_once_with(g, 'Castle Bruma')
            if delay is None:
                g.rest.assert_not_called()
            else:
                g.rest.assert_called_once_with(delay)
            cross.assert_called_with(g, '0303f0', 'BrumaCastleGreatHall')
            g.save.assert_called_once_with('CouncilSummons')

    def test_countess_must_agree_at_castle_bruma(self):
        from verify_bruma_council import DEFENSE, check_council
        state = {'quests': [{'quest': DEFENSE, 'running': True, 'stage': 20, 'journal': [{'stage': 20}]}],
                 'references': [], 'spoken_dialogue_infos': [], 'player': {'cell': form(0x035FC5)}}
        with self.assertRaisesRegex(ValueError, 'agreement'):
            check_council(state, 'castle', audience=True)
        state['spoken_dialogue_infos'].append(form(0x02777A))
        check_council(state, 'castle', audience=True)
        state['quests'][0]['journal'][0]['stage'] = 10
        with self.assertRaisesRegex(ValueError, 'progress'):
            check_council(state, 'castle', audience=True)

    def test_council_waits_for_the_countess_and_requires_all_four_members(self):
        from unittest.mock import Mock, patch
        from verify_bruma_council import CHAPEL, DEFENSE, check_council
        g = Mock()
        g.wait.return_value = (None, 'BrumaExterior02')
        with patch.object(course.time, 'sleep'), self.assertRaisesRegex(TimeoutError, 'Countess'):
            course.council(g)
        g.save.assert_not_called()
        self.assertEqual(list(g.walk.call_args_list[0].args[0]), course.route('throne')[::-1])
        g.wait.return_value = (None, 'BrumaChapel', '-629')
        with patch.object(course.time, 'sleep'), self.assertRaisesRegex(TimeoutError, 'Countess'):
            course.council(g)
        g.save.assert_not_called()
        g.wait.return_value = (None, 'BrumaChapel', '502')
        with patch.object(course.time, 'sleep'):
            course.council(g)
        g.save.assert_called_once_with('CouncilAssembled')
        calls = g.method_calls
        arrived = next(i for i, c in enumerate(calls) if c[0] == 'wait' and 'ambush-location-reached' in c.args[1])
        self.assertEqual(calls[arrived - 1], unittest.mock.call.rest(1))
        self.assertEqual(calls[arrived + 1], unittest.mock.call.move('use 03040c'))
        state = {'quests': [{'quest': DEFENSE, 'running': True, 'stage': 20, 'journal': [{'stage': 20}]}],
                 'references': [{'key': form(ref), 'cell': CHAPEL} for ref in (0x36276, 0x1E745, 0x1CB98, 0x32A17)],
                 'spoken_dialogue_infos': [form(0x2777A)], 'player': {'cell': CHAPEL}}
        check_council(state, 'chapel')
        for actor in state['references']:
            actor['cell'] = form(0x035FC5)
            with self.assertRaisesRegex(ValueError, 'members missing'):
                check_council(state, 'chapel')
            actor['cell'] = CHAPEL

    def test_kvatch_escort_requires_martin_to_cross_each_door_before_saving(self):
        from unittest.mock import Mock, patch
        for missing, checkpoints in [(10, []), (20, ['OutsideChapel']),
                                     (None, ['OutsideChapel', 'CityExit', 'Return'])]:
            g = Mock()
            g.move.side_effect = [10, 20, 30]
            crossings = []

            def wait(pos, pattern, timeout):
                if pos == 0:
                    return (None, '-1108')
                if 'door-transition' in pattern:
                    crossings.append(pos)
                    event = (f'actor={form(0x1E745)} package={form(0x1E8D8)} phase=3->2 '
                             'reason=door-transition-complete-continue-route')
                    self.assertRegex(event, pattern)
                    self.assertNotRegex(event.replace('01e745', '028a7a'), pattern)
                    if pos == missing:
                        raise TimeoutError('missing follower')

            g.wait.side_effect = wait
            with patch.object(course.time, 'sleep'), patch.object(course, 'travel'):
                if missing:
                    with self.assertRaisesRegex(TimeoutError, 'missing follower'):
                        course.escort(g)
                else:
                    course.escort(g)
            self.assertEqual(crossings, [10] if missing == 10 else [10, 20])
            self.assertEqual([c.args[0] for c in g.save.call_args_list], checkpoints)

    def test_battle_order_moves_every_citizen_and_grants_only_one_helmet(self):
        from verify_bruma_deployment import CITIZENS, DEFENSE, HELMET, MARKERS, MARTIN, check_orders
        from unittest.mock import Mock
        log = Mock()
        grant = f'additem owner={MARTIN} item={form(HELMET)} count=1'
        moves = [f'moveto ref={form(r)} marker={form(m)}' for r, m in zip(CITIZENS, MARKERS)]
        self.assertEqual(len(moves), 9)
        events = [f'setstage quest={DEFENSE} stage=30', grant, *moves,
                  f'evp actor={form(CITIZENS[1])} evaluated=true']
        log.read_text.return_value = '\n'.join(events)
        check_orders(log)
        for omitted in moves:
            log.read_text.return_value = '\n'.join(e for e in events if e != omitted)
            with self.assertRaisesRegex(ValueError, 'Missing or out-of-order'):
                check_orders(log)
        log.read_text.return_value = '\n'.join(events + [grant])
        with self.assertRaisesRegex(ValueError, 'Repeated'):
            check_orders(log)

    def test_east_road_retraces_the_upper_aisle_before_using_the_street_door(self):
        from unittest.mock import Mock
        g = Mock()
        course.bruma_east(g)
        aisle, street = [list(c.args[0]) for c in g.walk.call_args_list]
        self.assertEqual(aisle, course.CHAPEL_AISLE[::-1])
        self.assertIn((-296, 212, -596), aisle)
        self.assertEqual(street, course.route('bruma-east'))
        self.assertEqual([c.args[0] for c in g.move.call_args_list if c.args[0].startswith('use ')],
                         ['use 03088d', 'use 00360c'])
        g.save.assert_called_once_with('BrumaEastGateDefense')

    def test_east_road_checks_deployment_again_after_leaving_the_city(self):
        from verify_bruma_deployment import CITIZENS, DEFENSE, HELMET, MARTIN, check_deployment
        helmet = {'base': form(HELMET), 'count': 1}
        citizens = [{'key': form(r), 'cell': form(0x3503)} for r in CITIZENS]
        state = {'quests': [{'quest': DEFENSE, 'stage': 30, 'running': True}],
                 'script_instances': [{'context': DEFENSE, 'locals': [None, {'value': 0}]}],
                 'references': [{'key': MARTIN, 'inventory': [helmet]}, *citizens]}
        check_deployment(state, 'east', 0)
        helmet['count'] = 2
        with self.assertRaisesRegex(ValueError, 'helmets'):
            check_deployment(state, 'east', 0)
        helmet['count'] = 1
        citizens[-1]['cell'] = form(0x03062D)
        with self.assertRaisesRegex(ValueError, 'left in the chapel'):
            check_deployment(state, 'east', 0)

    def test_battlefield_tracks_a_moving_speaker_without_missing_the_address(self):
        from unittest.mock import Mock, call
        g = Mock()
        g.move.side_effect = [TimeoutError('tracking Martin'), None]
        course.battlefield(g)
        self.assertEqual(g.move.call_args_list, [call('aim 01e745 65', 5), call('idle')])
        g.shot.assert_called_once_with('speech')
        self.assertEqual([c.args[0] for c in g.save.call_args_list],
                         ['BattlefieldReunion', 'MartinAddressesBruma', 'SpeechFinished'])
        g.reset_mock()
        g.move.side_effect = None
        g.wait.side_effect = [None, None, None, TimeoutError('missing final line')]
        with self.assertRaisesRegex(TimeoutError, 'final line'):
            course.battlefield(g)
        self.assertEqual(g.save.call_count, 2)

    def test_martin_speech_requires_all_five_lines_in_order_and_none_on_reload(self):
        from unittest.mock import Mock
        from verify_bruma_speech import DEFENSE, MARTIN, check_lines
        log = Mock()
        lines = [f'say topic={form(0x03D05E)} info={form(i)}' for i in range(0x03D05F, 0x03D064)]
        events = [f'setstage quest={DEFENSE} stage=40', f'setstage quest={DEFENSE} stage=41',
                  f'Native AI onpackagechange: actor={MARTIN} package={form(0x03D068)}',
                  f'Native AI onpackagestart: actor={MARTIN} package={form(0x03D064)}',
                  *lines[:4], f'setstage quest={DEFENSE} stage=44', lines[4]]
        log.read_text.return_value = '\n'.join(events)
        check_lines(log)
        log.read_text.return_value = ''
        check_lines(log, reload=True)
        for line in lines:
            log.read_text.return_value = line
            with self.assertRaises(ValueError):
                check_lines(log, reload=True)
            log.read_text.return_value = '\n'.join(events + [line])
            with self.assertRaises(ValueError):
                check_lines(log)
        events[-2], events[-1] = events[-1], events[-2]
        log.read_text.return_value = '\n'.join(events)
        with self.assertRaisesRegex(ValueError, 'out-of-order'):
            check_lines(log)

    def test_battle_defense_tracks_gate_spawn_bases_and_stops_on_stage_change(self):
        from unittest.mock import Mock, patch
        from verify_bruma_gates import DEFENSE, MARTIN
        from oblivion_campaign_runtime import RetryableAction
        g = Mock()
        spawned = (f'Native PlaceAtMe actor=dynamic:native-reference:0013 base={form(0xFCC)} '
                   f'requested={form(0x05C00C)} source={form(0x03ABA3)}')
        unrelated = spawned.replace('03aba3', '03abaa').replace('000fcc', '012345')
        gate = f'setstage quest={DEFENSE} stage=46'
        g.since.side_effect = [unrelated, '', spawned, 'Course in reach 3', gate]
        bases = ['02d802']
        with patch.object(course.time, 'sleep'):
            course.hold_line(g, bases, 46)
        self.assertEqual(bases, ['02d802', '000fcc'])
        self.assertEqual([c.args[0] for c in g.move.call_args_list], ['defend 02d802', 'defend 000fcc'])
        self.assertRegex(gate, g.move.call_args.kwargs['interrupt'])
        self.assertNotRegex(gate + '0', g.move.call_args.kwargs['interrupt'])
        g.x.assert_called_once()
        g.since.side_effect = [f'actor={MARTIN} killer=dynamic:native-reference:0013']
        with self.assertRaisesRegex(RetryableAction, 'Martin'):
            course.hold_line(g, bases, 47)

    def test_battle_defense_breaks_pursuit_then_checks_the_next_group(self):
        from unittest.mock import Mock
        from verify_bruma_gates import DEFENSE
        g = Mock()
        g.since.side_effect = ['', '', 'Course in reach 3', f'setstage quest={DEFENSE} stage=47']
        g.move.side_effect = [TimeoutError('pursuit'), 1, 2]
        course.hold_line(g, ['000fcc', '02d802'], 47)
        self.assertEqual([c.args[0] for c in g.move.call_args_list],
                         ['defend 000fcc', 'idle', 'defend 02d802'])
        g.x.assert_called_once()

    def test_portal_rush_retries_from_the_defense_if_martin_falls(self):
        from unittest.mock import Mock, patch
        from oblivion_campaign_runtime import RetryableAction
        from verify_bruma_gates import MARTIN
        g = Mock()
        g.move.side_effect = [None, RetryableAction('Lost companion')]
        with patch.object(course, 'hold_line') as hold, patch.object(course, 'loaded_snapshot'), \
                patch('verify_bruma_first_wave.wave', return_value={'marker': ('actor', form(0xFCC))}):
            with self.assertRaisesRegex(RetryableAction, 'Lost companion'):
                course.siege(g)
        self.assertEqual(g.protected_actor, MARTIN)
        self.assertEqual([c.args[2] for c in hold.call_args_list], [46, 47, 100])
        self.assertEqual(g.move.call_args.args[0], 'use 02756e')
        self.assertEqual([c.args[0] for c in g.save.call_args_list],
                         ['SecondGateOpen', 'ThirdGateOpen', 'GreatGateOpen'])
        self.assertEqual(course.CHAPTERS['siege'][1][-1], 'InsideGreatGate')

    def test_rampart_requires_the_correct_parent_and_an_activated_latch(self):
        from unittest.mock import patch
        parent = {'value': form(0x09C233)}
        activated = {'value': 1}
        state = {'script_instances': [
            {'context': form(0x00B516), 'locals': [parent, None, {'value': 1}]},
            {'context': form(0x09C233), 'locals': [None] * 4 + [activated]}]}
        course.check_rampart(state)
        for flag in (parent, activated):
            with patch.dict(flag, value=0), self.assertRaisesRegex(ValueError, 'latch'):
                course.check_rampart(state)

    def test_sigil_key_rechecks_the_same_frame_without_neighboring_icons(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch('oblivion_campaign_map.Text') as text, \
                patch('oblivion_campaign_map.screen') as screen:
            text.return_value.read.side_effect = ['Sicil Key', 'Sigil Key']
            course.loot_by_title(g, [('key', 'sigil key', (488,))], columns=(706,))
        screen.assert_called_once()
        screen.return_value.crop.assert_called_with((660, 520, 752, 543))
        g.shot.assert_called_once_with('key')

    def test_keeper_waits_for_healing_and_only_takes_the_key(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'loot_by_title') as loot:
            course.breaker_key(g)
        self.assertEqual(sum('native cast release' in c.args[1] for c in g.wait.call_args_list), 3)
        g.kill.assert_called_once_with('09c227', 55, reach=115, counter=True)
        self.assertEqual(loot.call_args.args[1][0][1], 'sigil key')
        g.save.assert_called_once_with('SigilKeeperKey')

    def test_keeper_key_requires_transfer_and_player_credit(self):
        from unittest.mock import patch
        key = {'base': form(0x09C225), 'count': 1}
        keeper = {'key': form(0x09C227), 'inventory': [key]}
        player = {'reference': 'dynamic:player', 'inventory': [key]}
        state = {'references': [keeper], 'player': player}
        save = Path('SigilKeeperKey.omwsave')
        with patch('verify_great_gate_entry.check_timer', return_value=500), patch.object(course, 'verify_events') as events:
            with self.assertRaisesRegex(ValueError, 'key ownership'):
                course.verify_gate_timer(Path('.'), save, state, True, 460)
            keeper['inventory'].clear()
            self.assertEqual(course.verify_gate_timer(Path('.'), save, state, True, 460), 500)
            events.assert_called_once_with(Path('process.log'), [f'actor={keeper["key"]} killer=dynamic:player'])

    @unittest.mock.patch.object(course.time, 'sleep')
    def test_great_victory_requires_the_last_gate_to_close_before_saving_victory(self, sleep):
        from unittest.mock import Mock, call
        from verify_great_gate_victory import GATES
        g = Mock()
        course.great_victory(g)
        g.move.assert_called_once_with('use 03844f')
        self.assertEqual(g.save.call_args_list, [call('GreatSigilStoneTaken'), call('BattleOfBrumaWon')])
        g.reset_mock()
        g.wait.side_effect = [None, None, None, TimeoutError('gate still open')]
        with self.assertRaises(TimeoutError):
            course.great_victory(g)
        g.wait.assert_called_with(g.move.return_value, f'closed-oblivion-gate ref={GATES[-1]}', 120)
        g.save.assert_called_once_with('GreatSigilStoneTaken')

    def test_bands_recheck_nearby_attackers_before_looting(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'false'), (None, 'true'), (None, 'true'), (None, 'false')]
        with patch.object(course.time, 'sleep'), patch.object(course, 'loot_by_title', side_effect=StopIteration):
            with self.assertRaises(StopIteration):
                course.chosen_bands(g)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['073af2', '073af1'])
        g.move.assert_called_with('use 03c807')

    def test_bands_dismiss_the_item_message_before_the_equipped_save(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        g.wait.side_effect = lambda pos, pattern, *args: (None, '-4222' if pattern.startswith('Course player .*') else 'false')
        with patch.object(course.time, 'sleep'), patch.object(course, 'loot_by_title'), \
                patch('run_dark_brotherhood.dress'):
            course.chosen_bands(g)
        g.assert_has_calls([call.click(640, 379), call.key('Escape'), call.save('BandsEquipped')])
        self.assertEqual(g.walk.call_args_list[0].args[0][0], [-4124, 1478, 463])
        g.move.assert_called_with('use 0391b6')
        g.save.assert_called_with('ForbiddenGrotto')

    def test_grotto_rejects_replaced_or_unequipped_bands(self):
        from verify_paradise_grotto_door import check_admission, BANDS, PARADISE
        bands = {'base': form(BANDS), 'count': 1, 'equipped_slots': [4], 'script_owner': 'original'}
        state = {'player': {'inventory': [bands], 'cell': form(0x3AF13)},
                 'quests': [{'quest': PARADISE, 'running': True, 'stage': 50,
                             'journal': [{'stage': 50, 'entries': [0], 'unresolved': False}]}]}
        check_admission(state, 'original')
        with self.assertRaisesRegex(ValueError, 'original bands'):
            check_admission(state, 'replacement')
        bands['equipped_slots'].clear()
        with self.assertRaisesRegex(ValueError, 'original bands'):
            check_admission(state, 'original')

    def test_bands_equip_must_keep_the_looted_script(self):
        from unittest.mock import patch
        saves = [(Path(name + '.omwsave'), {}, True) for name in ('BandsOfTheChosen', 'BandsEquipped')]
        with patch.object(course, 'verified_states', return_value=saves), \
                patch('verify_paradise_bands.check_state', side_effect=['original', 'replacement']):
            with self.assertRaisesRegex(ValueError, 'Replaced the bands script'):
                course.verify_run(Path('.'), None, ['BandsOfTheChosen', 'BandsEquipped'])

    def test_bands_warning_only_dismissed_when_present_over_eldamil(self):
        from unittest.mock import Mock, patch, call
        for warning in (False, True):
            g = Mock()
            g.since.return_value = 'messagebox text=The Bands are locked around your wrists' if warning else ''
            with self.subTest(warning=warning), patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk'):
                course.escape_cage(g)
            self.assertEqual(call(640, 379) in g.click.call_args_list, warning)
            g.dialogue.assert_called_with(g.move.return_value, '0473c7')
            g.save.assert_called_with('EldamilRemovesBands')

    def test_main_quest_route_names_are_unique(self):
        import json
        pairs = json.loads((course.DATA / 'main_quest_paths.json').read_text(), object_pairs_hook=list)
        seen = set()
        for name, _ in pairs:
            self.assertNotIn(name, seen)
            seen.add(name)
        self.assertEqual(course.route('camoran-throne')[0], [1479, -204, 9762])
        self.assertEqual(course.route('throne')[0], [660, -455, -512])

    def test_champion_requires_all_five_distinct_slots(self):
        from verify_imperial_dragon_armor import QUEST, DOOR, HEAVY, check_state
        pieces = [{'base': form(i), 'count': 1, 'equipped_slots': slot}
                  for i, slot in zip(HEAVY, [4, 2, 16, 8, 32])]
        state = {
            'player': {'inventory': pieces, 'cell': form(0x2C17B),
                       'actor_values': {'heavyarmor.base': 45, 'lightarmor.base': 8}},
            'globals': {form(0x39): 37},
            'quests': [{'quest': QUEST, 'stage': 30, 'running': False, 'completed_stages': [10, 20, 30]}],
            'references': [{'key': DOOR, 'lock_level': 0}, {'key': form(0xAE00D), 'enabled': True},
                           {'key': form(0xAE00C), 'enabled': False}],
            'script_instances': [{'context': QUEST, 'unit': form(0xADF26) + '@quest', 'locals': [{'value': 36}]}]}
        check_state(state, 30, worn=True)
        for piece in pieces:
            slot = piece['equipped_slots']
            piece['equipped_slots'] = 0
            with self.assertRaisesRegex(ValueError, 'slot'):
                check_state(state, 30, worn=True)
            piece['equipped_slots'] = slot

    def test_legion_armory_collects_all_five_pieces_in_daylight(self):
        from unittest.mock import Mock, patch
        for hour in (1, 9, 16, 17):
            g = Mock()
            g.wait.return_value = (None, str(hour))
            with self.subTest(hour=hour), patch.object(course.time, 'sleep'), patch.object(course, 'travel') as travel:
                course.legion_armory(g)
                travel.assert_called_once_with(g, 'Imperial City Prison')
                if 9 <= hour < 17:
                    g.rest.assert_not_called()
                else:
                    g.rest.assert_called_once_with((9 - hour) % 24)
                items = [c.args[0] for c in g.move.call_args_list if c.args[0].startswith('use 0ae')]
                self.assertEqual(items, ['use 0ae07e', 'use 0ae01f', 'use 0ae08e', 'use 0ae08f', 'use 0ae090'])
                g.save.assert_called_once_with('ImperialDragonArmor')

    def test_armor_commission_waits_fourteen_days_for_the_reward(self):
        from unittest.mock import Mock, call, patch
        from verify_imperial_dragon_armor import QUEST
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.armor_commission(g)
        self.assertEqual(g.rest.call_args_list, [call(24)] * 14)
        g.wait.assert_called_with(0, f'setstage quest={QUEST} stage=20')
        g.save.assert_called_once_with('ImperialArmorReady')

    def test_armor_commission_deadline_and_post_crisis_overrides(self):
        from verify_imperial_dragon_armor import QUEST
        state = {
            'player': {'inventory': [], 'actor_values': {'heavyarmor.base': 45, 'lightarmor.base': 8}},
            'globals': {form(0x39): 22},
            'quests': [{'quest': QUEST, 'stage': 10, 'running': True, 'completed_stages': [10]}],
            'references': [{'key': form(i), 'enabled': False, 'custom_state': {'obscript.no_rumors': False}}
                           for i in (0x31BC6, 0x31BC8, 0x8FD02, 0x8FD04, 0x31C74)],
            'script_instances': [
                {'context': QUEST, 'unit': form(0xADF26) + '@quest', 'locals': [{'value': 36}]},
                {'context': form(0xC452E), 'unit': form(0xC8921) + '@quest', 'locals': [{'value': 1}]}]}
        course.check_commission(state, 10)
        state['globals'][form(0x39)] = 23
        with self.assertRaisesRegex(ValueError, 'deadline'):
            course.check_commission(state, 10)
        state['references'][-1]['enabled'] = True
        with self.assertRaisesRegex(ValueError, 'siege guard'):
            course.check_commission(state, 10)

    @unittest.mock.patch.object(course.time, 'sleep')
    def test_greet_ocato_only_if_he_has_not_started_the_conversation(self, sleep):
        from unittest.mock import ANY, Mock, call
        for greeted in (True, False):
            with self.subTest(greeted=greeted):
                game = Mock()
                greeting = f'Native dialogue menu: actor={course.FORM}01469a info={course.FORM}0adc5c'
                game.since.return_value = greeting if greeted else ''
                course.dragonfires(game)
                talk = call('talk 01469a', 45, interrupt=ANY)
                self.assertEqual(game.move.call_args_list.count(talk), int(not greeted))
                if not greeted:
                    self.assertRegex(greeting, game.move.call_args.kwargs['interrupt'])
                game.dialogue.assert_any_call(0, '0adc5c')
                game.save.assert_called_once_with('DragonfiresRelit')

    def test_dragonfires_requires_full_sequence_avatar_and_commission(self):
        from verify_dragonfires_finale import check_ending
        main = {'quest': form(0x2A38F), 'stage': 100, 'running': False,
                'completed_stages': [35, 40, 45, 46, 50, 54, 58, 60, 65, 80, 100],
                'journal': [{'stage': 80, 'entries': [0], 'unresolved': False},
                            {'stage': 100, 'entries': [1], 'unresolved': False}]}
        armor = {'quest': form(0xADE3F), 'running': True, 'stage': 10}
        refs = [{'key': form(i), 'enabled': i == 0x62C7D} for i in (0x1E745, 0x62C7C, 0x62C7E, 0x62C7D)]
        state = {'quests': [main, armor, {'quest': form(0x2A69D), 'running': True}], 'references': refs}
        check_ending(state)
        refs[-1]['enabled'] = False
        with self.assertRaisesRegex(ValueError, 'surviving actors'):
            check_ending(state)
        armor['running'] = False
        with self.assertRaisesRegex(ValueError, 'commission'):
            check_ending(state)
        main['completed_stages'].remove(58)
        with self.assertRaisesRegex(ValueError, 'temple sequence'):
            check_ending(state)

    def test_temple_healing_checks_the_stack_before_using_it(self):
        from unittest.mock import Mock, call, patch
        for title, doses in [('Weak Potion of Sorcery (3)', 0), ('Weak Potion of Healing (2)', 0),
                             ('Weak Potion of Healing (30)', 0), ('Weak Potion of Healing (3) |', 3)]:
            with self.subTest(title=title), patch.object(course.time, 'sleep'), \
                    patch('oblivion_campaign_map.Text') as reader, patch('oblivion_campaign_map.screen'):
                game = Mock()
                reader.return_value.read.return_value = title
                course.temple_healing(game)
                self.assertEqual(game.click.call_args_list, [call(494, 433)] + [call(77, 535)] * doses)
                game.key.assert_called_with('Escape')

    def test_temple_dash_fights_only_nearby_enemies_and_heals_before_crossing(self):
        for flags in (0, 8, 12):
            g = unittest.mock.Mock()
            g.move.side_effect = lambda command, *args, **kwargs: command

            def wait(pos, pattern, *args):
                if 'wait eligibility' in pattern:
                    return None, str(flags)
                return None, 'true' if pos in ('blocker 003714 800', 'blocker 003716 800') else 'false'

            g.wait.side_effect = wait
            hp = 90 if flags == 12 else 110
            g.since.return_value = f'Course player ICTempleMQ16Gate1 (1, 2, 3) hp={hp}'
            with self.subTest(flags=flags), unittest.mock.patch.object(course.time, 'sleep'), \
                    unittest.mock.patch.object(course, 'fight_with_allies') as fight, \
                    unittest.mock.patch.object(course, 'temple_healing') as potions, \
                    unittest.mock.patch.object(course, 'heal_minor_wounds') as heal:
                heal.side_effect = lambda game: self.assertEqual(game.walk.call_count, 1)
                course.temple_dash(g)
            self.assertEqual(fight.call_args_list, [
                unittest.mock.call(g, form(ref), height=48, timeout=30, reach=115) for ref in (0x3716, 0x3714)])
            if flags == 12:
                potions.assert_called_once_with(g)
                heal.assert_called_once_with(g)
            else:
                potions.assert_not_called()
                heal.assert_not_called()
                g.click.assert_called_once_with(662, 408)
            g.save.assert_called_once_with('TempleOfTheOne')

    def test_temple_entry_requires_both_inside_before_the_sacrifice(self):
        from verify_paradise_return import DRAGONFIRES, MARTIN
        quest = {'quest': DRAGONFIRES, 'running': True, 'stage': 40, 'completed_stages': [35, 40]}
        martin = {'key': MARTIN, 'cell': form(0x4A252), 'enabled': True}
        state = {'player': {'cell': martin['cell']}, 'quests': [quest], 'references': [martin],
                 'native_actor_life': []}
        course.check_temple_entry(state)
        for changes in ({'enabled': False}, {'cell': form(0x4A279)}):
            state['references'] = [dict(martin, **changes)]
            with self.assertRaisesRegex(ValueError, 'Martin'):
                course.check_temple_entry(state)
        quest['stage'] = 45
        with self.assertRaisesRegex(ValueError, 'entry'):
            course.check_temple_entry(state)

    def test_last_hope_rechecks_the_southern_attacker_before_turning_west(self):
        from unittest.mock import ANY, Mock, call, patch
        game = Mock()
        game.move.side_effect = lambda command, *args, **kwargs: command
        game.wait.side_effect = lambda pos, *args: (None, 'true' if pos == 'blocker 04a7bc 1350' else 'false')
        game.since.return_value = ''
        with patch.object(course, 'fight_with_allies', game.fight), patch.object(course.time, 'sleep'):
            course.last_hope(game)
        calls = game.method_calls
        self.assertLess(calls.index(call.move('blocker 04a7bc 800')), calls.index(call.move('blocker 04a7bc 1350')))
        defense = call.fight(game, course.FORM + '04a7bc', timeout=40, reach=115)
        west = 'step ' + ' '.join(map(str, course.route('dagon-road')[5]))
        self.assertLess(calls.index(defense), calls.index(call.move(west, interrupt=ANY)))
        game.save.assert_called_once_with('MartinsLastHope')

    def test_last_hope_requires_the_sighting_and_follow_order(self):
        from verify_paradise_return import DRAGONFIRES
        quest = {'quest': DRAGONFIRES, 'stage': 35, 'running': True, 'completed_stages': [29, 30, 35]}
        lines = [form(i) for i in (0x152ED, 0x4BFBC, 0x4BFBD, 0x4BFBE, 0x4BFBF, 0x37835)]
        state = {'quests': [quest], 'spoken_dialogue_infos': lines}
        course.check_last_hope(state)
        lines.pop()
        with self.assertRaisesRegex(ValueError, 'follow order'):
            course.check_last_hope(state)
        quest['completed_stages'].remove(30)
        with self.assertRaisesRegex(ValueError, 'Dagon'):
            course.check_last_hope(state)

    def test_escort_rests_with_martin_before_leaving_cloud_ruler(self):
        game = unittest.mock.Mock()
        with unittest.mock.patch.object(course, 'travel'), unittest.mock.patch.object(course.time, 'sleep'):
            course.elder_council(game)
        game.rest.assert_called_once_with(1)
        calls = game.method_calls
        self.assertLess(calls.index(unittest.mock.call.rest(1)), calls.index(unittest.mock.call.move('use 031468')))

    def test_palace_escort_waits_at_gate_and_checks_martin_crossed_before_saving(self):
        from unittest.mock import Mock, call, patch
        for follows in (True, False):
            with self.subTest(follows=follows), patch.object(course.time, 'sleep'):
                game = Mock()
                game.wait.return_value = (None, 'false')
                checks = iter(['Course location  (0, 0, 0)'] * (1 if follows else 30) + [
                    'Course location ICTempleMQ1601 (0, 0, 0)'])
                game.since.side_effect = lambda pos: '' if pos == 0 else next(checks)
                with patch.object(course, 'cross', game.cross):
                    if follows:
                        course.palace_district(game)
                        game.save.assert_called_once_with('TempleDistrictBattle')
                    else:
                        with self.assertRaisesRegex(TimeoutError, 'Martin'):
                            course.palace_district(game)
                        game.save.assert_not_called()
                game.assert_has_calls([call.walk(course.route('palace-district')[11:]), call.rest(1),
                                       call.cross(game, '04a725', 'ICTempleMQ1601'), call.move('locate 01e745')])

    def test_intercept_the_southern_patrol_at_first_sighting(self):
        from unittest.mock import Mock, call, patch
        game = Mock()
        game.move.side_effect = lambda command, *args, **kwargs: command
        enemies = {'blocker 069b11 700', 'blocker 04a37e 1050'}
        game.wait.side_effect = lambda pos, *args: (None, 'true' if pos in enemies else 'false')
        game.fight.side_effect = [TimeoutError(), None, None, None, None, None]
        game.since.return_value = 'Course location ICTempleMQ1601 (0, 0, 0)'
        with patch.object(course, 'cross'), patch.object(course, 'fight_with_allies', game.fight):
            course.palace_district(game)
        road = course.route('palace-district')
        first = call.move('step ' + ' '.join(map(str, road[5])), 40)
        second = call.move('step ' + ' '.join(map(str, road[6])), 40)
        game.move.assert_any_call('approach 069b11', 18, interrupt=unittest.mock.ANY)
        game.fight.assert_any_call(game, course.FORM + '069b11', timeout=12, reach=115)
        attack = call.fight(game, course.FORM + '04a37e', timeout=45, reach=115)
        self.assertLess(game.method_calls.index(first), game.method_calls.index(attack))
        self.assertLess(game.method_calls.index(attack), game.method_calls.index(second))

    def test_palace_district_requires_martin_at_temple_gate(self):
        from verify_paradise_return import DRAGONFIRES, MARTIN
        quest = {'quest': DRAGONFIRES, 'running': True, 'completed_stages': [21, 23, 25, 26]}
        martin = {'key': MARTIN, 'cell': form(0x4A279)}
        state = {'player': {'cell': martin['cell']}, 'quests': [quest], 'references': [martin],
                 'native_actor_life': []}
        course.check_temple_district(state)
        state['native_actor_life'].append({'actor': MARTIN, 'phase': 1})
        with self.assertRaisesRegex(ValueError, 'Martin'):
            course.check_temple_district(state)
        state['native_actor_life'].clear()
        martin['cell'] = form(0x4A2AD)
        with self.assertRaisesRegex(ValueError, 'Martin'):
            course.check_temple_district(state)

    def test_council_escape_requires_both_attackers_dead_and_martin_safe(self):
        from verify_paradise_return import DRAGONFIRES, MARTIN
        quest = {'quest': DRAGONFIRES, 'stage': 25, 'running': True, 'completed_stages': [21, 26, 25]}
        martin = {'key': MARTIN, 'cell': form(0x4A2AD)}
        life = [{'actor': form(i), 'phase': 1} for i in (0x48931, 0xB9832)]
        state = {'player': {'cell': martin['cell']}, 'quests': [quest], 'references': [martin],
                 'native_actor_life': life}
        course.check_council_escape(state)
        quest['stage'] = 26
        course.check_council_escape(state)
        life[0]['phase'] = 0
        with self.assertRaisesRegex(ValueError, 'attackers'):
            course.check_council_escape(state)
        life[0]['phase'] = 1
        life.append({'actor': MARTIN, 'phase': 1})
        with self.assertRaisesRegex(ValueError, 'Martin'):
            course.check_council_escape(state)
        life.pop()
        martin['cell'] = form(0x14684)
        with self.assertRaisesRegex(ValueError, 'Martin'):
            course.check_council_escape(state)

    def test_elder_council_requires_unbroken_audience_and_both_attackers(self):
        from tempfile import TemporaryDirectory
        from verify_dragonfires_council import QUEST, LINES, check_audience, check_interruption
        quest = {'quest': QUEST, 'stage': 21, 'running': True, 'completed_stages': [5,10,14,15,16,18,19,20,21]}
        state = {'player': {'cell': form(0x14684)}, 'quests': [quest]}
        check_audience(state)
        quest['completed_stages'].remove(18)
        with self.assertRaisesRegex(ValueError, 'Incomplete audience'):
            check_audience(state)
        events = [f'setstage quest={QUEST} stage=14', 'showdialogsubtitles enabled=1',
                  'setcrimegold ref=dynamic:player:0000000000000001 requested=0',
                  *(f'dialog-subtitle info={form(i)} response=0' for i in LINES),
                  'showdialogsubtitles enabled=0', f'startcombat actor={form(0x48931)}',
                  f'startcombat actor={form(0xB9832)}']
        with TemporaryDirectory() as directory:
            log = Path(directory) / 'process.log'
            log.write_text('\n'.join(events))
            check_interruption(log)
            for omitted in events:
                log.write_text('\n'.join(e for e in events if e != omitted))
                with self.assertRaisesRegex(ValueError, 'Missing'):
                    check_interruption(log)

    def test_collapse_recovery_requires_one_amulet_and_player_kill(self):
        from verify_paradise_return import AMULET, MANKAR, check_recovery
        item = {'base': form(AMULET), 'count': 1}
        death = {'actor': MANKAR, 'killer': 'player', 'phase': 1}
        state = {'player': {'inventory': [item], 'reference': 'player'}, 'native_actor_life': [death]}
        check_recovery(state)
        death['killer'] = 'other'
        with self.assertRaisesRegex(ValueError, 'Mankar'):
            check_recovery(state)
        item['count'] = 2
        with self.assertRaisesRegex(ValueError, 'one Amulet'):
            check_recovery(state)

    def test_mankar_speech_requires_all_eleven_responses(self):
        from verify_paradise_return import PARADISE, check_speech
        state = {'player': {'cell': form(0x1FB1E), 'inventory': []},
                 'quests': [{'quest': PARADISE, 'stage': 80}],
                 'spoken_dialogue_infos': list(map(form, range(0x8B09E, 0x8B0A9)))}
        check_speech(state)
        state['spoken_dialogue_infos'].pop(5)
        with self.assertRaisesRegex(ValueError, 'eleven'):
            check_speech(state)

    def test_palace_rejects_missing_mankar_and_an_inherited_amulet(self):
        from verify_paradise_return import MANKAR, PARADISE, AMULET
        cell = form(0x1FB1E)
        state = {'quests': [{'quest': PARADISE, 'stage': 75, 'running': True}],
                 'spoken_dialogue_infos': [form(0x473C2)],
                 'player': {'cell': cell, 'actor_values': {'health.current': 100}, 'inventory': []},
                 'references': [{'key': MANKAR, 'cell': cell, 'enabled': True}]}
        course.check_palace(state)
        state['references'][0]['cell'] = form(1)
        with self.assertRaisesRegex(ValueError, 'Mankar'):
            course.check_palace(state)
        state['references'][0]['cell'] = cell
        state['player']['inventory'].append({'base': form(AMULET), 'count': 1})
        with self.assertRaisesRegex(ValueError, 'Amulet'):
            course.check_palace(state)

    def test_terrace_crosses_the_lower_grotto_and_returns_to_daylight(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'heal_minor_wounds'):
            course.terrace(g)
        self.assertEqual(g.walk.call_args_list, [call(course.route('grotto-depths')), call(course.route('grotto-ascent'))])
        self.assertEqual(g.save.call_args_list, [call('GrottoDepths'), call('TerraceOfTheDawn')])
        g.move.assert_any_call('use 03afec')
        g.shot.assert_called_once_with('terrace')

    def test_eldamil_must_remove_the_bands_and_join_the_player(self):
        from verify_paradise_bands import PARADISE, BANDS
        quest = {'quest': PARADISE, 'running': True, 'stage': 68, 'completed_stages': [68]}
        player = {'inventory': [{'base': form(BANDS), 'count': 1}], 'cell': form(0x3AF12),
                  'actor_values': {'health.current': 45}}
        state = {'quests': [quest], 'player': player, 'spoken_dialogue_infos': [],
                 'native_actor_life': [{'actor': form(0x3C808), 'phase': 0}]}
        course.check_eldamil(state, False)
        quest.update(stage=72, completed_stages=[68, 70, 72])
        with self.assertRaisesRegex(ValueError, 'bands'):
            course.check_eldamil(state, True)
        player['inventory'].clear()
        with self.assertRaisesRegex(ValueError, 'agreement'):
            course.check_eldamil(state, True)
        state['spoken_dialogue_infos'].append(form(0x473C7))
        course.check_eldamil(state, True)

    def test_cage_requires_descent_during_the_ride_in_both_log_formats(self):
        from tempfile import TemporaryDirectory
        from verify_paradise_cage import check_descent, PARADISE
        with TemporaryDirectory() as tmp:
            log = Path(tmp) / 'process.log'
            for prefix in ('Bruma', 'Course'):
                stage = f'setstage quest={PARADISE} stage='
                low = f'{prefix} player ParadiseGrotto02 (160, 944, -480) hp=40'
                end = [stage + str(i) for i in (65, 66, 67)]
                log.write_text('\n'.join([stage + '62', low, *end]))
                check_descent(log)
                log.write_text('\n'.join([low, stage + '62', *end]))
                with self.assertRaisesRegex(ValueError, 'lava'):
                    check_descent(log)

    def test_eldamil_agreement_waits_for_the_prisoner_plan(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        g.since.return_value = 'Native dialogue menu: actor=' + form(0x3C808) + ' info=' + form(0x15746)
        with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk') as defend:
            course.eldamils_offer(g)
        defend.assert_called_once_with(g, course.route('eldamil')[:12])
        g.move.assert_not_called()
        self.assertEqual(g.dialogue.call_args_list, [call(0, info) for info in
                         ('015746', '03fbd8', '03fbde', '03fbe0', '03fbe2', '03fbe3')])
        g.save.assert_called_once_with('EldamilsOffer')

    def test_kathutet_greeting_interrupts_approach_before_the_duel(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        g.since.side_effect = ['', 'Native dialogue menu: actor=' + form(0x3C807) + ' info=' + form(0x3C93C),
                               'Native dialogue menu: actor=' + form(0x3C807) + ' info=' + form(0x3C93C)]
        with patch.object(course.time, 'sleep'):
            course.kathutet(g)
        self.assertEqual(g.move.call_count, 1)
        self.assertEqual(g.dialogue.call_args_list, [call(0, info) for info in ('03c93c', '03e8f3', '03e8f4', '03e8f7')])
        g.kill.assert_called_once_with('03c807', 55, attempts=40, reach=115, counter=True)
        g.save.assert_called_once_with('KathutetDefeated')

    def test_garden_bridge_road_requires_a_living_kathutet(self):
        from verify_paradise_bands import check_state, KATHUTET, PARADISE
        state = {'quests': [{'quest': PARADISE, 'stage': 20, 'running': True}],
                 'references': [{'key': KATHUTET}], 'native_actor_life': [{'actor': KATHUTET, 'phase': 0}],
                 'player': {'inventory': []}}
        check_state(state, 'hill', 20, False)
        state['native_actor_life'][0]['phase'] = 1
        with self.assertRaisesRegex(ValueError, 'before Kathutet'):
            check_state(state, 'hill', 20, False)
        state['references'].clear()
        with self.assertRaisesRegex(ValueError, 'missing Kathutet'):
            check_state(state, 'hill', 20, False)

    def test_savage_garden_requires_cast_and_portal_light_before_crossing(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.savage_garden(g)
        self.assertEqual(g.save.call_args_list, [call('MartinCastsOpenPortal'), call('PortalOpen'), call('SavageGarden')])
        g.move.assert_any_call('use 0653d7', 45)
        g.move.assert_called_with('idle', 90)
        g.reset_mock()
        g.wait.side_effect = [None, None, TimeoutError('portal light')]
        with self.assertRaises(TimeoutError):
            course.savage_garden(g)
        g.save.assert_called_once_with('MartinCastsOpenPortal')
        g.move.assert_called_once_with('step 154 774 -383')

    def test_portal_request_waits_for_martin_and_accepts_the_ritual(self):
        from unittest.mock import Mock, patch, call
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.portal_request(g)
        g.rest.assert_called_once_with(10)
        g.dialogue.assert_has_calls([call(g.move.return_value, '027e38'), call(g.move.return_value, '027e44')])
        g.key.assert_called_once_with('1')
        g.save.assert_called_once_with('MartinOpensPortal')

    def test_ritual_return_uses_the_temple_road_and_great_hall_door(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'travel') as travel:
            course.ritual_return(g)
        travel.assert_called_once_with(g, 'Cloud Ruler Temple')
        g.walk.assert_called_once_with(course.route('return-temple'))
        g.move.assert_called_with('use 031494')
        g.wait.assert_called_with(g.move.return_value, 'Course player CloudRulerTempleGreatHall ', 90)
        g.save.assert_called_once_with('ParadiseAtCloudRulerTemple')

    def test_retry_the_stone_only_when_martin_finishes_combat_without_greeting(self):
        for greeted in (True, False):
            with self.subTest(greeted=greeted), unittest.mock.patch.object(course.time, 'sleep'):
                g = unittest.mock.Mock()
                clear = 'terminal combat targets retired: actor=' + form(0x1E745) + ' remaining=0'
                greeting = 'Native dialogue menu: actor=' + form(0x1E745) + ' info=' + form(0x3D7ED)
                g.since.return_value = clear + ('\n' + greeting if greeted else '')
                course.great_delivery(g)
                pattern = g.wait.call_args.args[1]
                self.assertRegex(clear, pattern)
                self.assertRegex(greeting, pattern)
                self.assertNotRegex(clear.replace('remaining=0', 'remaining=1'), pattern)
                uses = [c for c in g.move.call_args_list if c.args[0] == 'use 01e745']
                self.assertEqual(len(uses), 1 if greeted else 2)
                g.dialogue.assert_called_once_with(g.move.return_value, '03d7ed')

    def test_great_delivery_requires_completed_battle_and_reward(self):
        from verify_great_stone_delivery import DEFENSE, GREAT_GATE, GREETING, MARTIN, PARADISE, check_delivery
        state = {'player': {'inventory': [], 'reference': 'player'},
                 'quests': [{'quest': DEFENSE, 'stage': 100, 'running': False},
                            {'quest': GREAT_GATE, 'stage': 100, 'running': False, 'completed_stages': [60, 100]},
                            {'quest': PARADISE, 'stage': 10, 'running': True,
                             'journal': [{'stage': 10, 'entries': [0], 'unresolved': False}]}],
                 'spoken_dialogue_infos': [GREETING],
                 'native_actor_life': [{'actor': MARTIN, 'phase': 0}],
                 'native_actor_values': [{'actor': 'player', 'reputation': {'fame': 20}}]}
        check_delivery(state, 'assigned', 20)
        with self.assertRaisesRegex(ValueError, 'fame'):
            check_delivery(state, 'assigned', 22)
        state['quests'][1]['running'] = True
        with self.assertRaisesRegex(ValueError, 'unfinished'):
            check_delivery(state, 'assigned', 20)

    def test_great_sigillum_stops_before_activation(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.great_sigillum(g)
        self.assertEqual(g.move.call_args_list, [call('use 017165'), call('aim 03844f 45')])
        self.assertEqual(g.save.call_args_list, [call('GreatSigillum'), call('BeforeGreatSigilStone')])
        self.assertEqual(course.route('great-sigillum')[-1], [15, -107, 231])
        g.shot.assert_called_once_with('great-stone')

    def test_vaults_wait_for_the_inner_door_before_the_upper_climb(self):
        from unittest.mock import Mock, call
        g = Mock()
        course.vaults(g)
        self.assertEqual(g.move.call_args_list, [call('use 0179b6'), call('use 0a243f'), call('use 017a25')])
        self.assertEqual(g.walk.call_args_list, [call(course.route('vaults')), call(course.route('vaults-high'))])
        self.assertEqual(g.save.call_args_list, [call('VaultsOfEndTimes'), call('WorldBreakerBalcony')])
        g.wait.assert_any_call(g.move.return_value, 'result=animated ref=' + form(0x0A243F))

    def test_world_breaker_leaves_the_tower_and_follows_the_full_bridge(self):
        from unittest.mock import Mock
        g = Mock()
        course.world_breaker(g)
        down, start, end = [c.args[0] for c in g.walk.call_args_list]
        self.assertEqual(down, course.route('rampart-down'))
        self.assertEqual(start + end, course.route('breaker-road'))
        self.assertEqual([c.args[0] for c in g.move.call_args_list if c.args[0].startswith('use ')],
                         ['use 016681', 'use 0462a5'])
        g.save.assert_called_once_with('WorldBreaker')

    def test_rampart_latch_requires_the_switch_and_its_linked_activation(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.since.return_value = ''
        linked = f'activate-script ref={form(0x09C233)} activator={form(0x00B516)}'
        with patch.object(course.time, 'sleep'):
            course.rampart(g)
        steps = g.move.call_args_list[1:-1]
        self.assertEqual([c.args[0] for c in steps], [f'step {x} {y} {z}' for x, y, z in course.route('rampart-rise')])
        self.assertTrue(all('interrupt' in c.kwargs for c in steps))
        g.wait.assert_called_with(g.move.return_value, linked)
        g.save.assert_called_once_with('GreatGateRampartOpen')
        g.reset_mock()
        g.wait.side_effect = [None, TimeoutError('latch')]
        with self.assertRaisesRegex(TimeoutError, 'latch'):
            course.rampart(g)
        g.save.assert_not_called()

    def test_smoke_and_scorch_uses_the_lower_passage_to_the_guard_tower(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.smoke(g)
        g.save.assert_called_once_with('SmokeAndScorch')
        g.reset_mock()
        course.smoke_passage(g)
        points = course.route('smoke-passage')
        g.walk.assert_called_once_with(points)
        self.assertEqual(points[0], [-1040, 2145, -300])
        self.assertEqual(points[-1], [-1366, 3811, -292])
        g.move.assert_called_once_with('use 017538')
        g.save.assert_called_once_with('GreatGateNorthGuard')

    def test_west_road_crosses_the_lava_channel_before_descending(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'):
            course.north_tower(g)
        self.assertEqual([c.args[0] for c in g.move.call_args_list if c.args[0].startswith('use ')],
                         ['use 046002', 'use 01666e', 'use 0462a1', 'use 016680'])
        descent = course.route('west-descent')
        g.walk.assert_called_with(descent)
        self.assertGreater(descent[0][2] - descent[-1][2], 2000)
        self.assertTrue(all(abs(b[2] - a[2]) < 110 for a, b in zip(descent, descent[1:])))
        g.save.assert_called_once_with('GreatGateWestRoad')

    def test_masher_requires_the_upper_landing_before_the_bridge(self):
        from unittest.mock import Mock
        g = Mock()
        course.masher(g)
        ramp = course.route('masher-ramp')
        g.walk.assert_called_once_with(ramp)
        self.assertEqual(ramp[-1], [141, 85, 2513])
        self.assertTrue(all(-20 <= b[2] - a[2] < 130 for a, b in zip(ramp, ramp[1:])))
        self.assertEqual([c.args[0] for c in g.save.call_args_list],
                         ['GreatGateLiftLanding', 'GreatGateTowerBridge'])
        g.reset_mock()
        g.move.side_effect = [None, TimeoutError('lift')]
        with self.assertRaisesRegex(TimeoutError, 'lift'):
            course.masher(g)
        g.save.assert_not_called()

    def test_great_gate_timer_cannot_reset_on_load_or_stop_at_the_guard_tower(self):
        from unittest.mock import patch
        from verify_great_gate_entry import GREAT_GATE

        def timed(cell, elapsed):
            return {'player': {'cell': form(cell), 'actor_values': {'health.current': 42}},
                    'quests': [{'quest': GREAT_GATE, 'stage': 20, 'running': True,
                                'completed_stages': [10, 15, 20], 'journal': [{'stage': 20}]}],
                    'script_instances': [{'context': GREAT_GATE, 'unit': form(0x027D83) + '@quest',
                                          'locals': [{'value': v} for v in (1, elapsed, 15, 0, 0, 1)]}]}

        seed = Path('InsideGreatGate.omwsave')
        tower = Path('GreatGateGuardTower.omwsave')
        for resumed, arrival, error in [(12, 50, None), (9, 50, 'rolled back'),
                                        (12, 12, 'stopped'), (12, 900, 'expired')]:
            states = [(seed, timed(0x045FA7, 10), False), (tower, timed(0x0461F7, arrival), True)]
            with patch.object(course, 'verified_states', return_value=states), \
                    patch.object(course, 'loaded_snapshot', return_value=timed(0x045FA7, resumed)), \
                    patch.object(course, 'verify_events'):
                if error:
                    with self.assertRaisesRegex(ValueError, error):
                        course.verify_run(Path('.'), seed, [tower.stem])
                else:
                    course.verify_run(Path('.'), seed, [tower.stem])

    def test_first_wave_requires_every_marker_before_saving(self):
        from unittest.mock import Mock
        from verify_bruma_first_wave import SPAWNS
        g = Mock()
        g.wait.return_value = (None, 'false')
        course.first_wave(g)
        g.key.assert_called_once_with('f')
        self.assertEqual({c.args[1] for c in g.wait.call_args_list[-3:]},
                         {'Native PlaceAtMe actor=.*source=' + ref for ref in SPAWNS})
        g.save.assert_called_once_with('DefendingMartin')
        g.reset_mock()
        g.wait.side_effect = [None, (None, 'true'), None, None, None, TimeoutError('last spawn')]
        with self.assertRaisesRegex(TimeoutError, 'last spawn'):
            course.first_wave(g)
        g.key.assert_not_called()
        g.save.assert_not_called()

    def test_battle_gates_require_both_survivors(self):
        from verify_bruma_gates import DEFENSE, MARTIN, check_gate
        life = {'actor': MARTIN, 'phase': 0}
        stats = {'health.current': 4}
        state = {'quests': [{'quest': DEFENSE, 'stage': 45, 'completed_stages': [45]}],
                 'player': {'actor_values': stats}, 'native_actor_life': [life]}
        check_gate(state, 'wave', 45)
        life['phase'] = 1
        with self.assertRaisesRegex(ValueError, 'Martin'):
            check_gate(state, 'wave', 45)
        life['phase'] = 0
        stats['health.current'] = 0
        with self.assertRaisesRegex(ValueError, 'player'):
            check_gate(state, 'wave', 45)

    def test_stone_delivery_checks_fame_and_the_next_assignment(self):
        from verify_miscarcand_delivery import DEFENSE, QUEST, check_assignment
        state = {
            'quests': [
                {'quest': QUEST, 'running': False, 'stage': 100, 'completed_stages': [25, 26, 27, 30, 40, 100]},
                {'quest': DEFENSE, 'running': True, 'stage': 10,
                 'journal': [{'stage': 10, 'entries': [0, 1], 'unresolved': False}]},
            ],
            'player': {'reference': 'player', 'inventory': []},
            'native_actor_values': [{'actor': 'player', 'reputation': {'fame': 12}}],
            'script_instances': [],
            'spoken_dialogue_infos': [form(0x0270FF), form(0x027103)],
        }
        check_assignment(state, 'delivery', 10)
        with self.assertRaisesRegex(ValueError, 'fame'):
            check_assignment(state, 'delivery', 11)
        state['quests'][1]['journal'][0]['entries'].pop()
        with self.assertRaisesRegex(ValueError, 'Countess'):
            check_assignment(state, 'reload', None)

    def test_miscarcand_road_and_entry_cover_every_waypoint_from_kvatch(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course, 'travel') as travel:
            course.miscarcand_road(g)
            course.miscarcand_entry(g)
        travel.assert_called_once_with(g, 'Kvatch')
        self.assertEqual(sum([c.args[0] for c in g.walk.call_args_list[1:]], []), course.route('miscarcand-road'))
        self.assertEqual([c for c in g.method_calls if c[0] in ('move', 'save')], [
            call.move('use 031468'), call.save('WestWeald'), call.move('aim 02eed4 90'),
            call.save('MiscarcandApproach'), call.move('use 02eed4'), call.save('MiscarcandEntrance')])

    def test_miscarcand_entry_checks_the_journal_and_interior(self):
        from verify_miscarcand_entry import check_entry
        entry = {'stage': 20, 'entries': [0], 'unresolved': False}
        state = {'quests': [{'quest': form(0x1E72E), 'running': True, 'stage': 20, 'journal': [entry]}],
                 'player': {'cell': form(0x160A4), 'actor_values': {'health.current': 10}, 'inventory': []}}
        check_entry(state, 'save', 20)
        entry['unresolved'] = True
        with self.assertRaisesRegex(ValueError, 'journal'):
            check_entry(state, 'save', 20)
        entry['unresolved'] = False
        state['player']['cell'] = form(0x313AE)
        with self.assertRaisesRegex(ValueError, 'ruin interior'):
            check_entry(state, 'save', 20)

    def test_pit_drops_from_the_bridge_before_activating_the_switch(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'pass_hostiles') as walk:
            course.miscarcand_pit(g)
        segments = [c.args[1] for c in walk.call_args_list]
        self.assertEqual(sum(segments, []), course.route('miscarcand-pit'))
        import math
        points = sum(segments, [])
        self.assertLess(max(math.dist(a, b) for a, b in zip(points, points[1:])), 600)
        self.assertEqual(segments[0][-1], [-319,-4756,24])
        self.assertEqual(segments[1][-1], [1597,-4663,-296])
        self.assertEqual(segments[2][0], [1604,-4929,-652])
        self.assertEqual(g.move.call_args_list, [call('use 094fe4'), call('use 014f84')])
        self.assertEqual(g.wait.call_args_list[-1].args[1],
                         f'activate-script ref={form(0x14F7B)} activator={form(0x14F84)}')
        g.save.assert_called_once_with('PitSwitch')

    def test_sel_vanua_requires_the_pressure_plate_shortcut(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course, 'pass_hostiles') as walk:
            course.sel_vanua(g)
            self.assertEqual(sum([c.args[1] for c in walk.call_args_list], []), course.route('sel-vanua'))
            g.wait.assert_any_call(g.mark.return_value, f'activate-script ref={form(0x18276)} activator={form(0x94FE9)}')
            g.move.assert_called_once_with('use 0162ff')
            g.reset_mock()
            g.wait.side_effect = [None, TimeoutError('plate')]
            with self.assertRaisesRegex(TimeoutError, 'plate'):
                course.sel_vanua(g)
            g.move.assert_not_called()
            g.save.assert_not_called()

    def test_gallery_opens_the_northern_gate_only_if_blocked(self):
        from unittest.mock import Mock, call, patch
        for opened in (False, True):
            g = Mock()
            if not opened:
                g.move.side_effect = [0, 1, TimeoutError('closed'), 2, 3, 4, 5]
            with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk') as walk:
                course.vanua_gallery(g)
            segments = [c.args[1] for c in walk.call_args_list]
            self.assertEqual(sum(segments, []), course.route('vanua-gallery'))
            self.assertEqual([points[-1] for points in segments[:3]],
                             [[7944,-3134,-616], [5706,2171,-936], [6898,2497,-936]])
            self.assertEqual(g.move.call_args_list, [call('use 009702'), call('use 024672'),
                call('step 7043 2506 -936', 5), *([] if opened else [call('idle'), call('use 02465d')]),
                call('aim 014f6d 15'), call('use 014f6d')])
            g.save.assert_called_once_with('SelVanuaSwitch')

    def test_gallery_defends_only_against_nearby_attackers_and_resumes(self):
        from unittest.mock import Mock
        for nearby in ('true', 'false'):
            g = Mock()
            g.since.side_effect = ['melee hit committed: actor=' + form(0x1C3DF) + ' id=1 victim=dynamic:player',
                                   'melee hit committed: actor=' + form(0x1C3E0) + ' id=2 victim=' + form(0x1C3DF)]
            g.wait.return_value = (None, nearby)
            course.defensive_walk(g, [(123,456,789)])
            self.assertEqual([c.args[0] for c in g.move.call_args_list],
                             ['step 123 456 789', 'blocker 01c3df 220', 'step 123 456 789'])
            if nearby == 'true':
                g.kill.assert_called_once_with('01c3df', 55, reach=115, counter=True)
            else:
                g.kill.assert_not_called()
                g.move.assert_called_with('step 123 456 789')

    def test_morimath_enters_through_the_western_door(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk') as walk:
            course.morimath(g)
        walk.assert_called_once_with(g, course.route('morimath'))
        g.move.assert_called_once_with('use 016300')
        g.wait.assert_called_with(g.move.return_value, 'Course player Miscarcand03 ', 90)
        g.save.assert_called_once_with('MorimathEntrance')

    def test_welkynd_stone_brackets_the_pickup_and_requires_the_guardians(self):
        from unittest.mock import Mock, call, patch
        import verify_miscarcand_stone as stone
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk') as walk:
            course.welkynd(g)
        self.assertEqual(walk.call_args_list[0].args[1][-1], [-1983,4368,-1576])
        self.assertEqual([c for c in g.method_calls if c[0] in ('move', 'save')], [
            call.move('use 024e76'), call.move('aim 01e6fc 0'), call.save('BeforeGreatStone'),
            call.move('use 01e6fc'), call.save('GreatWelkyndStone')])
        trace = Mock()
        with patch.object(stone, 'verify_events') as verify:
            stone.verify_pickup(trace)
        events = verify.call_args.args[1]
        events.remove('enable ref=' + form(0x18138))
        trace.read_text.return_value = '\n'.join(events)
        with self.assertRaisesRegex(ValueError, '018138'):
            stone.verify_pickup(trace)

    def test_king_key_requires_the_key_to_change_hands(self):
        from unittest.mock import Mock, call, patch
        from verify_miscarcand_escape import check_escape, QUEST, STONE, KEY, KING, GATE
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk'), \
                patch.object(course, 'loot_by_title') as loot:
            course.king_key(g)
        self.assertEqual(g.save.call_args_list, [call('KingsPassage'), call('MiscarcandKingKey')])
        self.assertEqual(loot.call_args.args[1][0][1], 'miscarcand key')
        key = {'base': form(KEY), 'count': 1}
        king = {'key': KING, 'inventory': [key]}
        player = {'cell': form(0x160A2), 'actor_values': {'health.current': 10},
                  'inventory': [{'base': form(STONE), 'count': 1}]}
        state = {'player': player, 'quests': [{'quest': QUEST, 'running': True, 'stage': 30}],
                 'references': [king, {'key': GATE, 'custom_state': {'locked': True}}]}
        check_escape(state, 'save', before=True, interior=True)
        player['inventory'].append(key)
        with self.assertRaisesRegex(ValueError, 'ownership'):
            check_escape(state, 'save', before=False, interior=True)
        king['inventory'].clear()
        check_escape(state, 'save', before=False, interior=True)

    def test_miscarcand_exit_unlocks_the_gate_and_requires_both_hidden_walls(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'defensive_walk') as walk:
            course.secret_exit(g)
        self.assertEqual(sum([c.args[1] for c in walk.call_args_list], []), course.route('kings-passage'))
        self.assertEqual(g.move.call_args_list, [call('use 0c58ba'), call('use 0162fc'), call('use 016123')])
        g.save.assert_called_once_with('EscapedMiscarcand')
        trace = Mock()
        for wall in ('09382c', '09382d'):
            trace.read_text.return_value = '\n'.join(event for event in course.SECRET_EXIT_EVENTS
                                                      if 'ref=' + course.FORM + wall not in event)
            with self.assertRaisesRegex(ValueError, wall):
                course.verify_events(trace, course.SECRET_EXIT_EVENTS)

    def test_stone_hall_waits_for_martin_and_jauffre(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        g.wait.return_value = (None, 'true')
        with patch.object(course.time, 'sleep'), patch.object(course, 'travel') as travel:
            course.stone_hall(g)
        travel.assert_called_once_with(g, 'Cloud Ruler Temple')
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['18a7e9', '18a7ea'])
        self.assertEqual(g.move.call_args_list[-2:], [call('use 031494'), call('aim 01e745 72')])
        self.assertEqual([c.args[1] for c in g.wait.call_args_list[-2:]],
                         [f'setstage quest={form(0x1E72E)} stage={n}' for n in (25, 27)])
        g.save.assert_called_once_with('StoneAtTemple')

    def test_blood_feast_defends_on_the_slope_then_enters_the_tower(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course, 'defensive_walk') as walk:
            course.blood_feast(g)
        walk.assert_called_once_with(g, course.route('deadlands')[76:])
        g.move.assert_called_once_with('use 0220a0')
        g.wait.assert_called_with(g.move.return_value, 'Course player OblivionMqKvatchCitadel ', 90)
        g.save.assert_called_once_with('Feast')

    def test_warning_waits_past_the_patrol_change_and_follows_jauffre(self):
        from unittest.mock import Mock, patch
        for room, door in [('Exterior', '031468'), ('WestWing', '03fe81'), ('EastWing', '000afe')]:
            with self.subTest(room=room), patch.object(course.time, 'sleep'), patch.object(course, 'travel'):
                g = Mock()
                g.wait.side_effect = lambda pos, pattern, *args: (None, '0' if 'hour' in pattern
                                                                  else 'CloudRulerTemple' + room)
                course.warning(g)
                g.rest.assert_called_once_with(10)
                self.assertEqual([c.args[0].split()[-1] for c in g.move.call_args_list[-2:]], [door, '01cb98'])
                g.save.assert_called_once_with('Warning')

    def test_jauffre_leaves_the_hall_during_the_approach(self):
        from unittest.mock import Mock
        from oblivion_campaign_runtime import RetryableAction
        g = Mock()
        g.wait.side_effect = [(None, 'CloudRulerTempleGreatHall'), (None, 'CloudRulerTempleEastWing'),
                              None, None]
        g.move.side_effect = [1, RetryableAction('2 talk 01cb98'), 3, 4, 5]
        g.since.return_value = 'actor=content:oblivion.esm:01cb98 phase=3->2 reason=door-transition-complete'
        self.assertEqual(course.approach_jauffre(g, follow_east=True), (5, 'CloudRulerTempleEastWing'))
        self.assertEqual([c.args[0] for c in g.move.call_args_list],
                         ['locate 01cb98', 'talk 01cb98', 'locate 01cb98', 'use 000afe', 'talk 01cb98'])
        g.wait.side_effect = [(None, 'CloudRulerTempleGreatHall')]
        g.move.side_effect = [1, RetryableAction('2 talk 01cb98')]
        g.since.return_value = 'actor=content:oblivion.esm:01e745 phase=3->2 reason=door-transition-complete'
        with self.assertRaises(RetryableAction):
            course.approach_jauffre(g, follow_east=True)

    def test_jauffre_returns_to_the_hall_as_bendu_leaves(self):
        from oblivion_campaign_runtime import RetryableAction
        for destination in ('GreatHall', 'Exterior02'):
            with self.subTest(destination=destination):
                g = unittest.mock.Mock()
                g.wait.side_effect = [(None, 'CloudRulerTempleExterior02'), None,
                                      (None, 'CloudRulerTemple' + destination), None, None]
                g.move.side_effect = [1, 2, RetryableAction('3 talk 01cb98'), 4, 5, 6]
                g.since.return_value = 'actor=' + form(0x1CB98) + ' phase=3->2 reason=door-transition-complete'
                if destination == 'GreatHall':
                    self.assertEqual(course.approach_jauffre(g, follow_outside=True),
                                     (6, 'CloudRulerTempleGreatHall'))
                    self.assertEqual([c.args[0] for c in g.move.call_args_list][-3:],
                                     ['locate 01cb98', 'use 031494', 'talk 01cb98'])
                else:
                    with self.assertRaises(RetryableAction):
                        course.approach_jauffre(g, follow_outside=True)

    def test_follow_jauffre_to_either_wing_and_return_with_the_key(self):
        from unittest.mock import Mock, patch
        for wing, doors in [('WestWing', ['03fe81', '03fe82']), ('EastWing', ['000afe', '000afd'])]:
            with self.subTest(wing=wing), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.return_value = (None, 'CloudRulerTemple' + wing)
                course.divines(g)
                self.assertEqual([c.args[0].split()[-1] for c in g.move.call_args_list],
                                 ['01e745', '01cb98', doors[0], '01cb98', doors[1]])
                self.assertEqual([c.args[0] for c in g.save.call_args_list], ['DivineBlood', 'SancreKey'])

    def test_hestra_retraces_the_rampart_or_takes_the_gate_stairs(self):
        from unittest.mock import Mock, patch
        for x, y, first in [(14610, 161632, 14347), (13967, 161613, 13967),
                            (15595, 162659, 15595), (14510, 163331, 14510)]:
            with self.subTest(x=x, y=y), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.side_effect = [(None, str(x), str(y)), (None, '17'), None]
                course.hestra(g)
                self.assertEqual(g.walk.call_args_list[0].args[0][0][0], first)
                self.assertEqual(g.walk.call_args.args[0], course.route('hestra'))
                g.save.assert_called_once_with('Armed')

    def test_spies_meets_jauffre_before_steffan_using_the_correct_exit(self):
        from unittest.mock import Mock, patch
        for room, steps in [
            ('GreatHall', ['01cb98', '031468']),
            ('WestWing', ['03fe81', '01cb98', '031468']),
            ('Exterior02', ['031468', '01cb98']),
        ]:
            with self.subTest(room=room), patch.object(course.time, 'sleep'):
                g = Mock()
                wrapped = room == 'WestWing'
                g.wait.side_effect = lambda pos, pattern, *args: (
                    None, ('092e8b' if wrapped else '020075') if '092e8b' in pattern else 'CloudRulerTemple' + room)
                course.spies(g)
                g.click.assert_any_call(926, 454 if wrapped else 437)
                self.assertEqual([c.args[1] for c in g.click.call_args_list if c.args[0] == 928],
                                 [555, 590] if wrapped else [555])
                expected = ['locate 01cb98'] + ['talk ' + ref for ref in steps + ['0375a0']]
                if wrapped:
                    expected.insert(expected.index('talk 031468'), 'use 03fe82')
                self.assertEqual([m.args[0] for m in g.move.call_args_list], expected)

    def test_temple_and_bridge_party_checks_dispatch_independently(self):
        from unittest.mock import call, patch
        from verify_bruma_gate_tower import BRIDGE
        temple = Path('TempleBound.omwsave')
        arrival = Path('TempleArrival.omwsave')
        bridge = Path('GuardDetail.omwsave')
        with patch.object(course, 'verified_states') as states, patch.object(course, 'check_party') as escort, \
                patch('verify_bruma_gate_tower.check_party') as guards:
            states.return_value = [(temple, self.state, False), (arrival, self.state, True)]
            course.verify_run(None, None, [arrival.stem])
            states.return_value = [(bridge, self.state, True)]
            course.verify_run(None, None, [bridge.stem])
        self.assertEqual(escort.call_args_list, [call(self.state, temple.stem), call(self.state, arrival.stem)])
        guards.assert_called_once_with(bridge, BRIDGE)

    def test_wait_for_both_companions_before_travel_from_weynon(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.return_value = (None, 'WeynonPrioryHouse', '0', '0')
        with patch.object(course.time, 'sleep'), patch.object(course, 'cross'), \
                patch.object(course, 'travel', side_effect=StopIteration), self.assertRaises(StopIteration):
            course.temple_road(g)
        checks = [c.args[1] for c in g.wait.call_args_list if 'door-transition-complete' in c.args[1]]
        self.assertEqual(len(checks), 2)
        self.assertIn(form(0x1E745), checks[0])
        self.assertIn(form(0x1CB98), checks[1])

    def test_cyrus_gets_time_to_assemble_before_the_gate_greeting(self):
        from unittest.mock import Mock, patch
        for cell, y, away in [('CloudRulerTempleExterior02', '162432', False),
                              ('CloudRulerTempleExterior02', '163009', True),
                              ('CloudRulerTempleGreatHall', '300', True)]:
            g = Mock()
            g.wait.side_effect = lambda pos, pattern, *args: (None, cell, '14530', y)
            with patch.object(course.time, 'sleep'):
                course.welcome(g)
            self.assertEqual([name for name, _, _ in g.method_calls if name in ('rest', 'walk')],
                             (['rest'] if away else []) + ['walk', 'rest', 'walk', 'walk'])
            stages = [c.args[1].split('stage=')[-1] for c in g.wait.call_args_list
                      if c.args[1].startswith('setstage quest=')]
            self.assertEqual(stages[:3], ['35', '36', '40'])
            self.assertEqual(g.walk.call_args_list[0].args[0], course.route("temple")[:7])
            g.save.assert_called_once_with('Reception')

    def test_unlock_rounds_the_fountain_until_the_second_scamp_attacks(self):
        from unittest.mock import Mock, patch
        hit = 'melee hit committed: actor=' + form(0x8DAA7) + ' id=1 victim=dynamic:player'
        for trace, walked in [([hit], 0), (['', hit], 0), (['', '', hit], 1), ([''] * 4, 2)]:
            g = Mock()
            g.wait.return_value = (None, 'true')
            g.since.side_effect = trace
            with patch.object(course.time, 'sleep'), patch.object(course, 'cross'), patch.object(course, 'march') as march:
                course.unlock(g)
            self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['08daa8', '08daa7'])
            self.assertEqual(march.call_args_list[0].args[1], course.route('locked')[walked:])
            self.assertEqual(march.call_args_list[1].args[1], course.route('ramp'))
            g.save.assert_called_once_with('Ramp')

    def test_plaza_waits_for_savlians_last_recovery(self):
        from unittest.mock import Mock, call, patch
        down = 'recovery body admitted: actor=' + course.SAVLIAN + ' state=4 restored=0'
        up = 'essential recovery completed: actor=' + course.SAVLIAN + ' phase=0'
        for trace, pending in [('', False), (down + up, False), (down + up + down, True)]:
            g = Mock()
            g.since.return_value = trace + ''.join(f'actor={ref} killer=guard ' for ref in course.ATTACKERS)
            with patch.object(course.time, 'sleep'):
                course.plaza(g)
            self.assertEqual(call(g.mark.return_value, up, 60) in g.wait.call_args_list, pending)
            g.save.assert_called_once_with('Cleared')

    def test_plaza_stays_below_the_wall_when_the_patrol_is_in_the_square(self):
        from unittest.mock import Mock, call, patch
        for x, z, climb in [('-144463', '11559', False), ('-145318', '11627', True),
                             ('-145156', '11693', True)]:
            g = Mock()
            g.since.return_value = ''.join(f'actor={ref} killer=guard ' for ref in course.ATTACKERS
                                            if ref != form(0x7200D))
            g.wait.return_value = (None, x, z)
            with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies') as fight:
                course.plaza(g)
            self.assertEqual(call(course.route('plaza')[9:]) in g.walk.call_args_list, climb)
            fight.assert_called_once_with(g, form(0x7200D))
            g.save.assert_called_once_with('Cleared')

    def test_plaza_orders_surviving_patrols_by_level(self):
        from unittest.mock import Mock, patch
        g = Mock()
        high, middle, low = list(reversed(course.ATTACKERS))[:3]
        g.since.return_value = ''.join(f'actor={ref} killer=guard ' for ref in course.ATTACKERS[:-3])
        g.wait.side_effect = [None, (None, '-145904', '11936'), (None, '-145692', '11693'),
                              (None, '-144462', '11559'), None]
        with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies') as fight:
            course.plaza(g)
        self.assertEqual([c.args[1] for c in fight.call_args_list], [low, middle, high])
        g.walk.assert_called_with(course.route('roof'))

    def test_chapel_descends_if_savlian_stops_on_the_parapet(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.return_value.groups.side_effect = [('-145660', '-12695', '11693'), ('-145510', '-13123', '11700')]
        with patch.object(course.time, 'sleep'):
            course.chapel(g)
        g.walk.assert_called_once_with(course.route('plaza')[11:7:-1])
        self.assertEqual([name for name, _, _ in g.method_calls if name in ('move', 'walk')],
                         ['move', 'walk', 'move'])

    def test_chapel_approach_from_roof_parapet_and_plaza(self):
        from unittest.mock import Mock, patch
        plaza = course.route('plaza')
        for xyz, expected in [((-145536, -13320, 11693), plaza[11:7:-1]),
                              ((-145904, -12878, 11936), course.route('roof')[2::-1] + plaza[10:7:-1]),
                              ((-144441, -14319, 11504), None)]:
            with self.subTest(position=xyz), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.return_value.groups.side_effect = [tuple(map(str, xyz)), ('-144206', '-13693', '11500')]
                course.chapel(g)
                if expected:
                    g.walk.assert_called_once_with(expected)
                else:
                    g.walk.assert_not_called()

    def test_detail_crossing_requires_each_follower_after_activation_begins(self):
        from unittest.mock import Mock, call, patch
        from verify_bruma_gate_tower import PARTY
        game = Mock()
        game.mark.return_value = 72
        with patch.object(course, 'cross') as cross:
            course.cross_with_detail(game, '056232', 'MQ10BrumaHall02')
            cross.assert_called_once_with(game, '056232', 'MQ10BrumaHall02')
        self.assertEqual(game.wait.call_args_list, [
            call(72, 'actor=' + guard + ' .*reason=door-transition-complete', 45) for guard in PARTY])

    def test_blade_checkpoint_requires_a_moving_blade(self):
        from verify_bruma_hall_ascent import BLADE, check_swing
        animation = {'obscript.animation_group': 'unequip', 'obscript.animation_playing': True,
                     'obscript.animation_progress': .125}
        state = dict(references=[dict(key=BLADE, custom_state=animation)])
        check_swing(state, 'Swing')
        for progress, playing in [(0, True), (1, True), (.5, False)]:
            animation.update({'obscript.animation_progress': progress, 'obscript.animation_playing': playing})
            with self.assertRaisesRegex(ValueError, 'mid-swing'):
                check_swing(state, 'Swing')

    def test_chamber_checks_spawn_rolls_and_leaves_last_fight_for_exit(self):
        from verify_bruma_hall_ascent import HALL_ENEMIES, OPTIONAL_ENEMIES, check_encounters
        first, second, third, last = HALL_ENEMIES
        ref = dict(key=third, base=OPTIONAL_ENEMIES[third], custom_state={})
        state = dict(references=[ref], native_actor_life=[dict(actor=k, phase=1) for k in (first, second)])
        with self.assertRaisesRegex(ValueError, third):
            check_encounters(state, 'chamber', HALL_ENEMIES[:3])
        ref['custom_state']['native.levelled_actor.empty'] = True
        check_encounters(state, 'chamber', HALL_ENEMIES[:3])
        with self.assertRaisesRegex(ValueError, last):
            check_encounters(state, 'exit')
        state['native_actor_life'].append(dict(actor=third, phase=0))
        with self.assertRaisesRegex(ValueError, third):
            check_encounters(state, 'chamber', HALL_ENEMIES[:3])

    def test_ramp_rechecks_party_but_requires_fight_only_on_arrival(self):
        from unittest.mock import call, patch
        tower = Path('Tower.omwsave')
        ramp = Path('HallsRamp.omwsave')
        with patch.object(course, 'verified_states') as states, patch('verify_bruma_gate_tower.check_party'), \
                patch('verify_bruma_rending_halls.check_fight') as fight, \
                patch('verify_bruma_rending_halls.check_ramp') as party:
            states.return_value = [(tower, self.state, False), (ramp, self.state, True)]
            course.verify_run(Path('first'), tower, ['HallsRamp'])
            states.return_value = [(ramp, self.state, False)]
            course.verify_run(Path('second'), ramp, ['Next'])
        fight.assert_called_once_with(tower, Path('first/process.log'))
        self.assertEqual(party.call_args_list, [call(ramp), call(ramp)])

    def test_athletics_gains_count_rollovers_only(self):
        trace = ''.join(f'Athletics use: usage=0 seconds=.07 experience={value}\n'
                        for value in ('19.1', '19.2', '5e-05', '20', '.0001'))
        self.assertEqual(course.athletics_gains(trace), 2)

    def test_training_continues_past_twelve_laps_until_three_gains(self):
        from unittest.mock import MagicMock, patch
        g = MagicMock()
        (g.out / 'events.jsonl').read_text.return_value = '{"event":"load-complete","save":"Dust.omwsave"}'
        gain = 'Athletics use: experience=20\nAthletics use: experience=.01\n'
        g.since.side_effect = [gain * 2] * 13 + [gain * 3]
        with patch('verify_azura_offering.level_progress', return_value=7), patch.object(course, 'cross'):
            course.training(g)
        hill = course.route('bruma-guild')
        self.assertEqual(sum(c.args[0] == hill for c in g.walk.call_args_list), 13)
        self.assertEqual([c.args[0] for c in g.shot.call_args_list], ['castle', 'guild'])
        g.save.assert_called_once_with('Trained')

    def test_training_skips_the_hill_when_ready(self):
        from unittest.mock import MagicMock, patch
        g = MagicMock()
        (g.out / "events.jsonl").read_text.return_value = '{"event":"load-complete","save":"Dust.omwsave"}'
        with patch('verify_azura_offering.level_progress', return_value=10), patch.object(course, 'cross') as cross:
            course.training(g)
        cross.assert_called_once_with(g, '04d4a3', 'BrumaMagesGuild')
        g.save.assert_called_once_with('Trained')

    def test_guild_rest_starts_on_either_floor(self):
        from unittest.mock import Mock, patch
        for height in (-341, -575):
            g = Mock()
            g.wait.return_value = (None, str(height))
            with self.subTest(height=height), patch.object(course.time, 'sleep'):
                course.guild_rest(g)
                self.assertEqual(g.walk.call_args_list[0].args[0] == course.GUILD_STAIRS, height > -500)
                self.assertEqual([c.args[0] for c in g.save.call_args_list], ['LevelTwo', 'Offering'])

    def test_dawn_defends_against_the_pursuing_acolyte_before_speaking_to_mels(self):
        from unittest.mock import Mock, patch
        hit = f'melee hit committed: actor={form(0x22E44)} id=4 victim=dynamic:player'
        for first in (hit, ''):
            g = Mock()
            g.since.side_effect = [first, hit]
            g.wait.side_effect = [None, (None, 'false')]
            with patch.object(course.time, 'sleep'), self.assertRaises(StopIteration):
                course.dawn(g)
            g.kill.assert_called_once_with('022e44', 55, reach=115, counter=True)
            self.assertEqual([c.args[0] for c in g.move.call_args_list][-2:], ['approach 097864', 'use 097864'])

    def test_dawn_only_uses_voice_after_refusal_and_waits_across_midnight(self):
        from unittest.mock import Mock, patch
        for refusal, hour in ((False, 5), (True, 23)):
            g = Mock()
            g.since.return_value = f'melee hit committed: actor={form(0x22E44)} id=4 victim=other'
            answers = iter(['098204', '01ebe9'] if refusal else ['01ebe9'])

            def respond(pos, pattern, *args):
                if '098204' in pattern:
                    return None, next(answers)
                if 'Course hour' in pattern:
                    return None, str(hour)

            g.wait.side_effect = respond
            with self.subTest(refusal=refusal), patch.object(course.time, 'sleep'):
                course.dawn(g)
                self.assertEqual('c' in [c.args[0] for c in g.key.call_args_list], refusal)
                if hour == 5:
                    g.rest.assert_not_called()
                else:
                    g.rest.assert_called_once_with(6)
                g.kill.assert_not_called()
                g.save.assert_called_once_with('ShrineDawn')

    def test_workings_checks_which_brother_died_as_well_as_the_total(self):
        from verify_gutted_mine import AZURA, BRETHREN, DAEDRA
        state = dict(quests=[dict(quest=AZURA, stage=20), dict(quest=DAEDRA, stage=15)],
                     script_instances=[dict(context=AZURA, unit='/quest/', locals=[dict(value=1)])],
                     native_death_counts=[dict(base=BRETHREN[form(0x98209)], count=1)],
                     player=dict(cell=form(0x15C40)), native_crime={})
        course.check_workings(state, {}, 1)
        with self.assertRaisesRegex(ValueError, 'number of freed'):
            course.check_workings(state, {}, 2)
        state['native_death_counts'][0]['base'] = BRETHREN[form(0x9820B)]
        with self.assertRaisesRegex(ValueError, 'death count'):
            course.check_workings(state, {}, 1)

        state['script_instances'][0]['locals'][0]['value'] = 4
        state['native_death_counts'] = [dict(base=BRETHREN[form(ref)], count=1)
                                        for ref in (0x98209, 0x9820B, 0x9820A, 0x98208)]
        course.check_workings(state, {}, 4)
        state['native_death_counts'][-1]['base'] = BRETHREN[form(0x98207)]
        course.check_workings(state, {}, 4)
        state['native_death_counts'].append(dict(base=BRETHREN[form(0x98208)], count=1))
        with self.assertRaisesRegex(ValueError, 'death count'):
            course.check_workings(state, {}, 4)

    def test_fourth_brother_interrupts_the_approach(self):
        from unittest.mock import Mock, patch
        attack = 'melee hit committed: actor=' + form(0x98207) + ' id=8 victim=dynamic:player'
        for delay in (0, 1, 2):
            g = Mock()
            g.wait.side_effect = [None, (None, 'true'), (None, '859', '2084'), None]
            g.since.side_effect = [''] * delay + [attack] * 4
            with self.subTest(delay=delay), patch.object(course.time, 'sleep'):
                course.last_brethren(g)
                steps = [c for c in g.move.call_args_list if c.args[0].startswith('step ')]
                self.assertEqual(len(steps), delay)
                self.assertNotIn('locate 098207', [c.args[0] for c in g.move.call_args_list])
                for step in steps:
                    self.assertRegex(attack, step.kwargs['interrupt'])
                self.assertEqual(g.kill.call_args_list[0].args[0], '098207')

    def test_orc_blocks_a_sentry_farther_west_at_the_same_crates(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, '855', '2318'), (None, '777', '2355'), None]
        g.since.return_value = ''
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098207', '098208'])
        self.assertNotIn('use 06e79b', [c.args[0] for c in g.move.call_args_list])

    def test_sentry_east_of_orc_at_same_crates_uses_southern_passage_once(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, '736', '2416'), (None, '891', '2427'), None]
        g.since.return_value = ''
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        moves = [c.args[0] for c in g.move.call_args_list]
        self.assertLess(moves.index('step 799 2321 -412'), moves.index('approach 098208'))
        self.assertEqual(moves.count('step 1307 2153 -416'), 1)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098208', '098207'])
        self.assertNotIn('use 06e79b', moves)

    def test_orc_by_crates_uses_southern_passage_after_sentry(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, '891', '2427'), (None, '1184', '2273'), None]
        g.since.return_value = ''
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098208', '098207'])
        commands = [c.args[0] for c in g.move.call_args_list]
        self.assertIn('step 1131 2212 -402', commands)
        self.assertIn('step 799 2321 -412', commands)
        self.assertNotIn('use 06e79b', commands)

    def test_planks_open_once_when_the_sentry_is_behind_them(self):
        from unittest.mock import Mock, patch
        for orc in ('963', '385'):
            g = Mock()
            g.wait.side_effect = [None, (None, 'true'), (None, orc, '2601'),
                                  (None, '654', '2415'), None, None, None, None]
            g.since.return_value = ''
            with patch.object(course.time, 'sleep'):
                course.last_brethren(g)
            self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098207', '098208'])
            moves = [c.args[0] for c in g.move.call_args_list]
            self.assertEqual(moves.count('use 06e79b'), 3)
            self.assertNotIn('step 1095 2690 -402', moves)

    def test_cast_through_the_gap_until_the_orc_dies_or_four_casts(self):
        from unittest.mock import Mock, patch
        for killed in (True, False):
            g = Mock()
            g.wait.side_effect = [None, (None, 'true'), (None, '1006', '2602'),
                                  (None, '654', '2324')] + [None] * 8
            dead = 'actor=' + form(0x98207) + ' killer=dynamic:player'
            g.since.side_effect = lambda _: dead if killed and sum(
                c.args == ('c',) for c in g.key.call_args_list) >= 3 else ''
            with patch.object(course.time, 'sleep'):
                course.last_brethren(g)
            moves = [c.args[0] for c in g.move.call_args_list]
            self.assertLess(moves.index('step 1095 2690 -402'), moves.index('aim 098207 60'))
            self.assertEqual(moves.count('aim 098207 58'), 3 if killed else 4)
            self.assertEqual([c.args[0] for c in g.kill.call_args_list],
                             ['098208'] if killed else ['098207', '098208'])

    def test_north_alcove_takes_the_bend_without_breaking_planks(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.return_value = (None, '963', '2601')
        g.since.return_value = ''
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        moves = [c.args[0] for c in g.move.call_args_list]
        self.assertIn('step 1238 2630 -404', moves)
        self.assertNotIn('use 06e79b', moves)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098208', '098207'])

    def test_north_sentry_uses_the_bend_after_the_orc_attacks(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, '1120', '2615'), None]
        g.since.return_value = 'melee hit committed: actor=' + form(0x98207) + ' id=8 victim=dynamic:player'
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        moves = [c.args[0] for c in g.move.call_args_list]
        self.assertLess(moves.index('step 1238 2630 -404'), moves.index('approach 098208'))
        self.assertNotIn('use 06e79b', moves)
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098207', '098208'])

    def test_east_aisle_sentry_uses_the_southern_bend_after_the_orc_attacks(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        g.wait.side_effect = [None, (None, 'true'), (None, '1236', '2262'), None]
        g.since.return_value = 'melee hit committed: actor=' + form(0x98207) + ' id=8 victim=dynamic:player'
        with patch.object(course.time, 'sleep'):
            course.last_brethren(g)
        moves = [c.args[0] for c in g.move.call_args_list]
        sentry = moves.index('approach 098208')
        orc = moves.index('aim 098207 60')
        self.assertEqual(moves[orc + 1:sentry], [
            'step 1658 2654 -416', 'step 1658 2533 -420', 'step 1436 2533 -420',
            'step 1410 2305 -420', 'step 1307 2153 -416',
        ])
        self.assertEqual([c.args[0] for c in g.kill.call_args_list], ['098207', '098208'])
        updated = g.mock_calls.index(call.wait(0, 'setstage quest=' + form(0x146A2) + ' stage=30'))
        self.assertLess(updated, g.mock_calls.index(call.key('Return')))
        self.assertLess(g.mock_calls.index(call.key('Return')), g.mock_calls.index(call.rest(1)))

    def test_return_to_mine_exit_starts_on_the_correct_side(self):
        from unittest.mock import Mock
        for x, y, first in [(1103, 2607, 1124), (403, 2510, 519), (1103, 2107, 1307)]:
            g = Mock()
            g.wait.return_value = (None, str(x), str(y))
            course.mine_mouth(g)
            self.assertEqual(g.walk.call_args_list[0].args[0][0][0], first)
            g.save.assert_called_once_with('MineMouth')

    def test_last_brethren_rests_only_after_both_fights(self):
        from unittest.mock import Mock, patch
        for joined in (False, True):
            g = Mock()
            g.wait.side_effect = [None, (None, 'true'), (None, '385' if not joined else '1400', '2601'),
                                  (None, '859', '2084'), None, None, None, None]
            g.since.return_value = ('melee hit committed: actor=' + form(0x98208) +
                                    ' id=10 victim=dynamic:player') if joined else ''
            with self.subTest(joined=joined), patch.object(course.time, 'sleep'):
                course.last_brethren(g)
                order = ['098207', '098208']
                self.assertEqual([k.args[0] for k in g.kill.call_args_list], order if joined else order[::-1])
                self.assertIn('locate 098207', [c.args[0] for c in g.move.call_args_list])
                self.assertEqual('step 376 2419 -420' in [c.args[0] for c in g.move.call_args_list], not joined)
                self.assertEqual([c.args[0] for c in g.move.call_args_list].count('use 06e79b'), 0 if joined else 3)
                self.assertEqual('approach 098208' in [c.args[0] for c in g.move.call_args_list], not joined)
                self.assertEqual([c[0] for c in g.method_calls if c[0] in ('kill', 'rest', 'save')],
                                 ['kill', 'save', 'kill', 'rest', 'save'])

    def test_bruma_entrance_respects_guard_kills_and_regroups_before_rest(self):
        from unittest.mock import Mock, patch, call
        first, second = form(0x6D705), form(0x6D706)
        g = Mock()
        g.wait.return_value = (None, 'true')
        g.since.return_value = f'native death callback: id=1 actor={first} killer=guard'
        with patch.object(course.time, 'sleep'), patch.object(course, 'cross'), patch.object(
                course, 'fight_with_allies') as fight, patch.object(course, 'defend_detail') as check:
            course.bruma_gate(g)
        self.assertEqual([c.args[0] for c in g.move.call_args_list if c.args[0].startswith('approach')],
                         ['approach 06d706', 'approach 06d707', 'approach 06d708'])
        fight.assert_any_call(g, second, 45)
        check.assert_called_once_with(g, (first, second, form(0x6D707), form(0x6D708)))
        self.assertLess(g.method_calls.index(call.move('trek 67220 66002 448', 50)), g.method_calls.index(call.rest(1)))

    def test_bruma_collapse_requires_one_stone_before_the_collapse(self):
        from tempfile import TemporaryDirectory
        from verify_bruma_gate_closure import check_award
        reward = f'additem owner=dynamic:player:01 list={form(0x5E1D9)} item={form(0x42089)} count=1'
        collapse = f'gate-collapse ref={form(0x26EBA)} played=true'
        with TemporaryDirectory() as tmp:
            log = Path(tmp) / 'process.log'
            log.write_text('\n'.join([reward, collapse]))
            self.assertEqual(check_award(log), form(0x42089))
            for events in [[collapse, reward], [reward, reward, collapse], [reward + '0', collapse]]:
                log.write_text('\n'.join(events))
                with self.assertRaises(ValueError):
                    check_award(log)

    def test_sigil_climb_stays_on_gallery_until_contact(self):
        from unittest.mock import Mock, patch
        upper = course.route('sigil-top')
        for contact, z in ((0, -186), (2, -186), (4, -186), (2, 205)):
            g = Mock()
            with self.subTest(contact=contact, z=z), patch.object(course, 'fight_with_allies', g.fight) as fight:
                g.wait.return_value = (None, str(z))
                g.since.side_effect = [''] * contact + ['melee selection: actor=' + course.SIGIL_DEFENDERS[2]]
                course.sigil_climb(g)
                self.assertEqual([c.args[1] for c in fight.call_args_list], list(course.SIGIL_DEFENDERS))
                actions = [name for name, _, _ in g.method_calls if name in ('fight', 'walk')]
                self.assertEqual(actions[3:5], ['walk', 'fight'] if z > 0 else ['fight', 'walk'])
                steps = [c.args[0] for c in g.move.call_args_list if c.args[0].startswith('step')]
                self.assertEqual(steps, ['step %s %s %s' % tuple(xyz) for xyz in upper[2:2 + contact]])
                self.assertEqual(g.walk.call_args.args[0], upper[2 + contact:])
                g.save.assert_called_once_with('BrumaStone')

    def test_sigil_key_rechecks_the_same_frame_without_neighboring_icons(self):
        from unittest.mock import Mock, patch
        g = Mock()
        with patch.object(course.time, 'sleep'), patch('oblivion_campaign_map.Text') as text, \
                patch('oblivion_campaign_map.screen') as screen:
            text.return_value.read.side_effect = ['Sicil Key', 'Sigil Key']
            course.loot_by_title(g, [('key', 'sigil key', (488,))], columns=(706,))
        screen.assert_called_once()
        screen.return_value.crop.assert_called_with((660, 520, 752, 543))
        g.shot.assert_called_once_with('key')

    def test_keeper_waits_for_the_full_detail_after_rounding_the_bend(self):
        from unittest.mock import Mock, call, patch
        from verify_bruma_sigil_keeper import KEEPER, PARTY
        g = Mock()
        with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies', g.fight), patch.object(
                course, 'loot_by_title'), patch.object(course, 'cross_with_detail'):
            course.sigil_keeper(g)
        g.assert_has_calls([
            call.walk([(428, -610, 5537), (551, -607, 5537), (644, -482, 5537),
                       (704, -307, 5536), (722, -124, 5536)]),
            *(call.wait(0, f'NPC Player defense: actor={guard} target={KEEPER}', 10) for guard in PARTY),
            call.fight(g, KEEPER, 55),
        ])

    def test_sigil_keeper_requires_transfer_of_the_only_key(self):
        from verify_bruma_sigil_keeper import DOOR, KEEPER, SIGIL_KEY, TOWER, check_key
        key = dict(base=SIGIL_KEY, count=1)
        keeper = dict(key=KEEPER, inventory=[key])
        lock = dict(key=DOOR, custom_state=dict(locked=True))
        life = dict(actor=KEEPER, phase=0)
        state = dict(player=dict(inventory=[]), references=[keeper, lock], native_actor_life=[life])
        check_key(state, 'HighBalcony', TOWER, False)
        life['phase'] = 1
        state['player']['inventory'].append(key)
        with self.assertRaisesRegex(ValueError, 'duplicate Sigil Key'):
            check_key(state, 'SigilKey', TOWER, True)
        keeper['inventory'].clear()
        check_key(state, 'SigilKey', TOWER, True)
        lock['custom_state']['locked'] = False
        with self.assertRaisesRegex(ValueError, 'door lock'):
            check_key(state, 'SigilKey', TOWER, True)

    def test_wide_tooltip_keys_and_bands_are_distinct(self):
        from unittest.mock import Mock
        examples = {'sigil key': '| Siail Kou!', 'miscarcand key': '~~ | Misearcand Ke!',
                    'kastav': '| Warden Kastanu’s Kon!', 'bands': '| Bands af the Chasen !'}
        reader = Mock()
        for title, label in examples.items():
            for text in (label, 'Dacedra Heart !', 'Wardens Robe', 'Key', 'Iron Mace'):
                reader.read.return_value = text
                matches = [name for name in course.WIDE_LOOT
                           if course.wide_loot_title(reader, Mock(), 706, 488, name)]
                self.assertEqual(matches, [title] if text == label else [])

    def test_cipher_remembers_a_wrapped_topic_list_for_both_return_visits(self):
        from unittest.mock import Mock, patch
        for reply, clicks in [('024e6c', [482]*3), ('022b3d', [482, 518, 518, 518])]:
            with self.subTest(reply=reply), patch.object(course, 'cross'), patch.object(course, 'travel'), \
                    patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.return_value = (None, reply)
                course.cipher(g)
                self.assertEqual([c.args[1] for c in g.click.call_args_list if c.args[0] == 955], clicks)
                self.assertEqual([c.args[1] for c in g.dialogue.call_args_list],
                                 ['024e6c', '024e6b', '022b3f', '024e81'])
                self.assertEqual([c.args[0] for c in g.rest.call_args_list], [24, 24])

    def test_raven_wide_font_still_requires_the_fourth_volume(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        with patch('oblivion_campaign_map.Text') as text, patch('oblivion_campaign_map.screen') as screen, \
                patch.object(course.time, 'sleep'):
            text.return_value.read.side_effect = [
                'mH eta Reersre Ko Oo', 'Sunken Sewers Kou =',
                'Dawn', 'Mythic Dawn Commentaries 3',
                'Nedhie Naess Cammontariog 1 |', 'Miuthic Dawn Cammeoentarics 4 |']
            course.loot_raven(g)
        self.assertEqual(screen.call_count, 3)
        self.assertEqual(g.x.call_args_list, [
            call('mousemove', 706, 572), call('click', 1), call('mousemove', 706, 444),
            call('mousemove', 706, 488), call('click', 1)])

    def test_raven_tooltips_prevent_taking_a_scroll_in_place_of_the_book(self):
        from unittest.mock import Mock, call, patch
        for scroll in (False, True):
            g = Mock()
            with self.subTest(scroll=scroll), patch('oblivion_campaign_map.Text') as text, \
                    patch('oblivion_campaign_map.screen'), patch.object(course.time, 'sleep'):
                reader = text.return_value
                reader.read.side_effect = (['. Sunken Sewers Key ='] + ['Minor Gnervation |', 'Minor Gnervation |'] * scroll
                                           + ['Mythic Dawn Commentaries 4 |'])
                course.loot_raven(g)
                self.assertEqual(g.x.call_args_list, [
                    call('mousemove', 706, 572), call('click', 1), call('mousemove', 706, 444),
                    *([call('mousemove', 706, 488)] if scroll else []), call('click', 1)])
                reader.delete.assert_called_once_with(reader.api)

    def test_scamps_do_not_swing_when_an_ally_finishes_the_target(self):
        from unittest.mock import Mock, patch
        g = Mock()
        spawns = ''.join(f'Native PlaceAtMe actor=dynamic:native-reference:{n} base={form(0x3E9CB)} '
                         f'requested={form(0x3ECF1)}\n' for n in range(3))
        kills = ''.join(f'actor=dynamic:native-reference:{n} killer={form(0x36264)}\n' for n in range(3))
        g.since.side_effect = [spawns, 'Course arrived 6 defend 03e9cb', spawns + kills]
        with patch.object(course.time, 'sleep'):
            course.scamps(g)
        g.x.assert_not_called()
        g.save.assert_called_once_with('Approach')

    def test_guard_loss_retries_before_committing_the_advance(self):
        from unittest.mock import Mock
        from oblivion_campaign_runtime import RetryableAction
        g = Mock()
        g.since.return_value = 'actor=' + form(0x3A842) + ' killer=dynamic:native-reference:12'
        with self.assertRaisesRegex(RetryableAction, 'Lost a guard'):
            course.scamps(g)
        g.save.assert_not_called()

    def test_blade_landing_waits_for_the_rear_guard(self):
        from unittest.mock import Mock, patch
        from verify_bruma_gate_tower import PARTY
        g = Mock()
        g.wait.side_effect = [(None, near) for near in ('true', 'true', 'false', 'true', 'true', 'true')]
        with patch.object(course.time, 'sleep') as sleep:
            course.wait_for_detail(g)
            sleep.assert_called_once_with(1)
            self.assertEqual([c.args[0] for c in g.move.call_args_list],
                             ['blocker ' + ref[-6:] + ' 1000' for ref in PARTY] * 2)
            g.wait.side_effect = None
            g.wait.return_value = (None, 'false')
            with self.assertRaisesRegex(TimeoutError, 'below the blade landing'):
                course.wait_for_detail(g)

    def test_blade_crossing_rounds_the_pillar_after_early_contact(self):
        from unittest.mock import Mock, patch
        from verify_bruma_hall_ascent import HALL_ENEMIES
        g = Mock()
        g.since.return_value = 'melee selection: actor=' + HALL_ENEMIES[-1]
        with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies') as fight, patch.object(
                course, 'cross_with_detail'):
            course.blade_crossing(g)
        fight.assert_called_once_with(g, HALL_ENEMIES[-1], 45, timeout=35)
        self.assertEqual(g.walk.call_args.args[0][:2], [(-5, -1182, 3050), (-11, -819, 3036)])
        self.assertEqual([c.args[0] for c in g.save.call_args_list], ['Swing', 'UpperExit', 'Balcony'])

    def test_upper_door_waits_for_trailing_guard_with_a_limit(self):
        from unittest.mock import Mock, patch
        from verify_bruma_gate_tower import PARTY
        g = Mock()
        near = ('-358', '580', '2987')
        far = ('-200', '390', '2987')
        with patch.object(course.time, 'sleep') as sleep:
            positions = g.wait.return_value.groups
            positions.side_effect = [near, near, far, near, near, near]
            course.regroup_at_upper_door(g)
            sleep.assert_called_once_with(1)
            self.assertEqual([c.args[0] for c in g.move.call_args_list],
                             ['locate ' + actor[-6:] for actor in PARTY] * 2)
            positions.side_effect = None
            positions.return_value = far
            with self.assertRaisesRegex(TimeoutError, 'outside the upper landing'):
                course.regroup_at_upper_door(g)
            g.walk.assert_called_once_with([(-727, 180, 2920)])

    def test_upper_tower_requires_explicit_empty_rolls_and_deaths_before_crossing(self):
        from unittest.mock import Mock, patch
        from verify_bruma_upper_tower import DEFENDERS, UPPER_DOOR, check_crossing, spawned_defenders
        for mask in range(4):
            active = tuple(a for i, a in enumerate(DEFENDERS) if mask & (1 << i))
            lives = [dict(actor=a, phase=0) for a in active]
            refs = [dict(key=a, enabled=True, deleted=False,
                         base=form(0x3E9CB if a in active else 0x34098),
                         custom_state={'native.levelled_actor.empty': a not in active}) for a in DEFENDERS]
            state = dict(references=refs, native_actor_life=lives)
            self.assertEqual(spawned_defenders(state, 'Balcony'), active)
            g = Mock()
            g.wait.return_value.groups.return_value = ('-358', '580', '2987')
            with patch.object(course, 'actors_on_load', return_value=lives), patch.object(
                    course, 'fight_with_allies') as fight, patch.object(course, 'cross_with_detail'):
                course.upper_tower(g)
            if DEFENDERS[1] in active:
                g.walk.assert_called_with([(-589,411,2986)])
            self.assertEqual(tuple(c.args[1] for c in fight.call_args_list), active)
            log = Mock()
            kills = ''.join(f'native death callback: actor={a} killer=guard\n' for a in active)
            crossing = f'result=teleport ref={UPPER_DOOR} destination=FormId:0x1056198'
            log.read_text.return_value = kills + crossing
            check_crossing(log, active)
            if active:
                log.read_text.return_value = crossing + kills
                with self.assertRaisesRegex(ValueError, 'missing fight'):
                    check_crossing(log, active)
        for change in [dict(custom_state={}), dict(base=form(0x34099)), dict(enabled=False), dict(deleted=True)]:
            refs[0] = dict(key=DEFENDERS[0], base=form(0x34098), enabled=True, deleted=False,
                           custom_state={'native.levelled_actor.empty': True})
            refs[0].update(change)
            with self.assertRaises(ValueError):
                spawned_defenders(state, 'Balcony')
            with self.assertRaises(ValueError):
                spawned_defenders(dict(state, native_actor_life=lives[1:]), 'Balcony')

    def test_tower_moves_ahead_when_burd_is_counterattacking(self):
        from unittest.mock import Mock, patch
        from verify_bruma_rending_halls import PARTY, DREMORA
        for target in PARTY[:2]:
            g = Mock()
            g.since.return_value = f'hostile-hit combat response: actor={target} target={DREMORA[0]}'
            with patch.object(course, 'fight_with_allies'), patch.object(
                    course, 'cross_with_detail'), patch.object(course, 'actors_on_load', return_value=[]):
                course.rending_halls(g)
            commands = [c.args[0] for c in g.move.call_args_list]
            self.assertEqual('focus 0561cf 60' in commands, target != PARTY[0])
            self.assertIn('focus 056214 60 96', commands)

    def test_rending_halls_engages_only_spawned_flankers_before_crossing(self):
        from unittest.mock import Mock, patch
        from verify_bruma_rending_halls import DREMORA
        for mask in range(4):
            g = Mock()
            g.since.return_value = ''.join(f'native death callback: actor={a} killer=guard' for a in DREMORA)
            flankers = [form(a) for i, a in enumerate((0x561CE, 0x56215)) if mask & (1 << i)]
            lives = [dict(actor=a, phase=0) for a in flankers]
            with patch.object(course, 'fight_with_allies', g.fight), patch.object(
                    course, 'cross_with_detail', g.cross), patch.object(course, 'actors_on_load', return_value=lives):
                course.rending_halls(g)
            flankers.insert(mask & 1, DREMORA[1])
            self.assertEqual([args[1] for name, args, _ in g.method_calls if name in ('fight', 'cross')],
                             [*flankers, '05622c'])

    def test_tower_retries_before_crossing_if_one_guard_only_defended_against_a_scamp(self):
        import re
        from unittest.mock import Mock, patch
        from verify_bruma_rending_halls import PARTY, DREMORA
        g = Mock()
        trace = ''.join(f'native death callback: actor={enemy} killer={PARTY[0]}\n' for enemy in DREMORA)
        for guard in PARTY:
            target = form(0x561CE) if guard == PARTY[-1] else DREMORA[0]
            trace += f'NPC Player defense: actor={guard} target={target} defended=dynamic:player\n'
        g.since.return_value = trace

        def wait(pos, pattern, timeout):
            if pattern.startswith('NPC Player defense') and not re.search(pattern, trace):
                raise TimeoutError(pattern)

        g.wait.side_effect = wait
        with patch.object(course, 'actors_on_load', return_value=[]), patch.object(
                course, 'cross_with_detail') as cross, self.assertRaisesRegex(TimeoutError, PARTY[-1]):
            course.rending_halls(g)
        cross.assert_not_called()
        g.save.assert_not_called()

    def test_tower_holds_the_last_dremora_for_the_detail(self):
        import re
        from unittest.mock import Mock, patch
        from verify_bruma_rending_halls import PARTY, DREMORA
        for dead in (True, False):
            g = Mock()
            g.since.return_value = ''.join(f'native death callback: actor={enemy} killer={PARTY[0]}'
                                           for enemy in (DREMORA if dead else DREMORA[:1]))
            patterns = []
            def engage(*args):
                patterns.extend(c.args[1] for c in g.wait.call_args_list if 'NPC Player defense' in c.args[1])
            with patch.object(course, 'fight_with_allies', side_effect=engage), patch.object(
                    course, 'cross_with_detail'), patch.object(course, 'actors_on_load', return_value=[]):
                course.rending_halls(g)
            self.assertEqual(len(patterns), 0 if dead else len(PARTY))
            for guard, pattern in zip(PARTY, patterns):
                for target in DREMORA:
                    self.assertRegex(f'NPC Player defense: actor={guard} target={target} ', pattern)
                self.assertIsNone(re.search(pattern, f'NPC Player defense: actor={guard} target={form(0x56215)} '))
                self.assertRegex(f'native death callback: actor={DREMORA[1]} killer={guard}', pattern)

    def test_turret_intercepts_roadside_attackers_before_pursuing_the_patrol(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.return_value = (None, 'true')
        g.since.return_value = ''
        with patch.object(course, 'defeated_on_load', return_value=set()), patch.object(
                course, 'fight_with_allies') as fight, patch.object(course, 'defend_detail'):
            course.turret(g)
        route = [args[0] for name, args, _ in g.method_calls if name in ('move', 'walk')]
        self.assertLess(route.index('approach 055a6e'), route.index('trek 74938 71683 363'))
        self.assertLess(route.index('trek 74938 71683 363'), route.index('approach 055a6f'))
        self.assertEqual([c.args[1] for c in fight.call_args_list],
                         [form(0x55A6E), form(0x55A6F), form(0x17695D)])

    def test_turret_skips_previous_and_allied_kills(self):
        from unittest.mock import Mock, patch
        g = Mock()
        g.wait.return_value = (None, 'true')
        earlier, ally, target = course.TURRET_ENEMIES
        g.since.return_value = f'native death callback: actor={ally} killer={form(0x3A842)}'
        with patch.object(course, 'defeated_on_load', return_value={earlier}), \
                patch.object(course, 'fight_with_allies') as fight, patch.object(course, 'defend_detail'):
            course.turret(g)
        fight.assert_called_once_with(g, target, 45)
        g.save.assert_called_once_with('NorthRoad')

    def test_bridge_circles_back_to_the_crest_after_a_southern_pursuit(self):
        import re
        from unittest.mock import Mock, patch
        from verify_bruma_gate_tower import GATE_ENEMIES
        g = Mock()
        g.since.return_value = ''
        g.wait.side_effect = lambda pos, pattern, *args: (
            re.search(pattern, 'Course location  (75284, 67643, 430)') if 'location' in pattern else (None, 'true'))
        with patch.object(course, 'defeated_on_load', return_value=set(GATE_ENEMIES[:2])), patch.object(
                course, 'defend_detail'), patch.object(course, 'fight_with_allies'), patch.object(course.time, 'sleep'):
            course.bruma_bridge(g)
        moves = [c.args[0] for c in g.move.call_args_list]
        self.assertLess(moves.index('approach 06d70a'), moves.index('trek 74893 69292 451'))
        g.save.assert_called_once_with('GuardDetail')

    def test_bridge_rechecks_guards_after_regrouping(self):
        from unittest.mock import MagicMock, patch
        from oblivion_campaign_runtime import RetryableAction
        from verify_bruma_gate_tower import GATE_ENEMIES
        import re
        for x, y, climb, cleared in [(73901, 68944, False, 2), (75111, 68508, True, 0), (73901, 68944, False, 1)]:
            kills = ''.join(f'native death callback: actor={ref} killer={form(0x36264)}\n'
                            for ref in GATE_ENEMIES[cleared:])
            g = MagicMock()
            g.wait.side_effect = lambda pos, pattern, *args: (
                re.search(pattern, f'Course location  ({x}, {y}, 375)') if 'location' in pattern else (None, 'true'))
            g.since.side_effect = [kills] * (3 if cleared == 2 else 4) + [kills + f'actor={form(0x3A841)} killer={form(0x55A6E)}']
            with self.subTest(climb=climb, cleared=cleared), patch.object(course.time, 'sleep'), patch.object(
                    course, 'defeated_on_load', return_value=set(GATE_ENEMIES[:cleared])), patch.object(
                    course, 'fight_with_allies'):
                with self.assertRaisesRegex(RetryableAction, 'Lost a guard'):
                    course.bruma_bridge(g)
                self.assertEqual(any((74893,69292,451) in c.args[0] for c in g.walk.call_args_list), climb)
                self.assertEqual(g.rest.call_count, 1 if cleared == 2 else 2)
                g.shot.assert_called_once_with('bridge')
                g.save.assert_not_called()

    def test_burd_can_change_rooms_during_the_approach(self):
        from unittest.mock import Mock, patch
        for destination in ('BrumaCastleGreatHall', 'BrumaCastleBarracks'):
            g = Mock()
            cells = iter(['BrumaCastleBarracks', destination])
            g.wait.side_effect = lambda pos, pattern, *args: (None, next(cells) if 'location' in pattern else 'false')
            with self.subTest(destination=destination), patch.object(course.time, 'sleep'):
                course.authorization(g)
                commands = [call.args[0] for call in g.move.call_args_list]
                self.assertEqual('use 03d94d' in commands, destination == 'BrumaCastleBarracks')
                self.assertEqual(commands[-1], 'talk 036264')
                g.save.assert_called_once_with('Authorized')

    def test_passage_skips_crab_defeated_before_loading(self):
        import json
        from tempfile import TemporaryDirectory
        from unittest.mock import Mock, patch
        with TemporaryDirectory() as tmp, patch.object(course, 'fight_with_allies') as fight, patch.object(course.time, 'sleep'):
            g = Mock(out=Path(tmp))
            g.wait.return_value = (None, 'true')
            g.since.return_value = 'actor=' + form(0x32A17) + ' package=' + form(0x22B8F) + ' reason=door-transition-complete'
            (g.out / 'events.jsonl').write_text(json.dumps(dict(event='load-complete', live='initial.json')))
            (g.out / 'initial.json').write_text(json.dumps(dict(native_actor_life=[
                dict(actor=form(0x6AF1D), phase=1), dict(actor=form(0x6B60C), phase=0)])))
            course.works(g)
            self.assertEqual([call.args for call in fight.call_args_list],
                             [(g, form(0x6AF1B), 20), (g, form(0x6B60C), 20)])
            g.save.assert_called_once_with('Works')
            fight.reset_mock()
            g.since.return_value += ' native death callback: actor=' + form(0x6AF1B) + ' killer=' + form(0x32A17)
            course.works(g)
            fight.assert_called_once_with(g, form(0x6B60C), 20)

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

    def test_guard_on_gallery_is_fought_before_climbing_to_stone(self):
        from unittest.mock import Mock, call, patch
        for z in (-187, 220):
            with self.subTest(z=z), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.side_effect = [None, (None, 'true'), (None, str(z))]
                course.stone(g)
                climb = g.mock_calls.index(call.walk(course.route('stone')))
                attack = g.mock_calls.index(call.kill('093ef7', 58))
                self.assertEqual(attack < climb, z < 0)
                g.save.assert_called_once_with('Stone')

    def test_wait_for_the_crowd_only_once_when_baurus_stops_on_the_street(self):
        import re
        from unittest.mock import Mock, patch
        sample = 'Course player ICElvenGardensDistrict02 (27307.1, 70405.1, 3609)\n'
        for trace, expected in [(sample * 11, 0), (sample * 12, 1),
                                (sample * 11 + sample.replace('27307', '27370'), 0),
                                (sample.replace('27307', '26640') * 12, 0)]:
            with self.subTest(trace=trace), patch.object(course.time, 'sleep'):
                g = Mock()
                g.since.side_effect = [trace, trace, 'transition']
                course.follow_baurus(g, 0, re.compile('transition'))
                self.assertEqual(g.rest.call_count, expected)
                g.wait.assert_called_once_with(0, 'transition')

    def test_follow_baurus_until_a_late_door_transition(self):
        import re
        from unittest.mock import Mock, patch
        game = Mock()
        door = re.compile('door-transition-complete')
        game.since.side_effect = [''] * 84 + [door.pattern]
        with patch.object(course.time, 'sleep'):
            course.follow_baurus(game, 17, door)
        self.assertEqual(game.move.call_count, 84)
        game.wait.assert_called_once_with(17, door.pattern)

    def test_lower_hall_defends_the_stairs_once_and_skips_a_dead_goblin(self):
        import re
        from unittest.mock import Mock, patch
        game = Mock()
        hall = 'Course player ImperialSewersElvenGardens03 (5570, -3890, 5423)'
        game.since.side_effect = [hall, hall, 'door-transition-complete']
        with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies') as fight, \
                patch.object(course, 'defeated_on_load', return_value={form(0xCB200)}):
            course.follow_baurus(game, 0, re.compile('door-transition-complete'))
        self.assertEqual([action.args[1] for action in fight.call_args_list], [form(0xCB1FF)])
        self.assertEqual(game.walk.call_count, 1)

    def test_pass_baurus_only_after_a_stall_on_the_sewer_stairs(self):
        import re
        from unittest.mock import Mock, patch
        sample = 'Course player ImperialSewersElvenGardens01 (3545.5, 880.8, 5313)\n'
        for trace, expected in [(sample * 11, 0), (sample * 12, 2),
                                (sample.replace('880.8', '652.1') * 12, 3),
                                (sample.replace('880.8', '652.1') * 11 + sample, 0),
                                (sample.replace('Gardens01', 'Gardens03') * 12, 0),
                                (sample * 11 + sample.replace('880.8', '1020.0'), 0)]:
            with self.subTest(trace=trace), patch.object(course.time, 'sleep'):
                g = Mock()
                g.since.side_effect = [trace, trace, 'meeting']
                course.follow_baurus(g, 0, re.compile('meeting'))
                self.assertEqual(g.walk.call_count, expected)
                vaults = [c.args[0] for c in g.move.call_args_list if c.args[0].startswith('vault')]
                self.assertEqual(vaults, ['vault 3500 1127 5409'] if expected else [])
                g.wait.assert_called_once_with(0, 'meeting')

    def test_wheel_defends_against_each_attacker_once_and_waits_for_baurus(self):
        import re
        from unittest.mock import Mock, call, patch
        opened = 'playgroup ref=' + form(0x830AC) + ' group=Forward played=true'
        for attackers in ([], ['08319d', '06af19']):
            g = Mock()
            trace = ['Course drawn true', 'melee hit committed: actor=' + form(0x8319B) + ' victim=' + form(0x32A17)]
            trace.extend('melee hit committed: actor=' + course.FORM + actor + ' id=5 victim=dynamic:player'
                         for actor in attackers * 2)
            trace.append(opened)
            g.wait.side_effect = lambda pos, pattern, *args: re.search(pattern, '\n'.join(trace))
            with patch.object(course.time, 'sleep'), patch.object(course, 'fight_with_allies') as fight:
                course.wheel(g)
            self.assertEqual(fight.call_args_list, [call(g, course.FORM + actor, 20) for actor in attackers])
            g.wait.assert_called_with(0, opened, 100)
            g.save.assert_called_once_with('Sluice')

    def test_baurus_can_meet_us_on_either_side_of_the_gate(self):
        from tempfile import TemporaryDirectory
        from verify_baurus_sewer_escort import BAURUS, ENTRANCE, QUEST, verify_route
        door = 'M5 door activation: result=teleport ref='
        dialogue = 'Native dialogue menu: actor=' + BAURUS + ' info='
        meeting = [dialogue + form(0x22B8B), 'setstage quest=' + QUEST + ' stage=75',
                   dialogue + form(0x22CF0)]
        gate = door + form(0x2C394)
        with TemporaryDirectory() as tmp:
            log = Path(tmp) / 'process.log'
            for middle in ([gate, *meeting], [*meeting, gate], meeting, [gate]):
                log.write_text('\n'.join([door + form(0x2C246), *middle, door + ENTRANCE,
                                          'Loading cell ImperialSewersElvenGardens01']))
                if len(middle) == 4:
                    verify_route(log)
                else:
                    with self.assertRaisesRegex(ValueError, 'Missing'):
                        verify_route(log)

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

    def test_ilend_interrupt_resumes_the_same_step(self):
        from unittest.mock import Mock, call, patch
        g = Mock()
        point = (634, 462, 392)
        step = 'step 634 462 392'
        g.since.return_value = ''
        course.bridge_step(g, point)
        g.move.assert_called_once_with(step, interrupt=course.ILEND)
        g.key.assert_not_called()
        g.reset_mock()
        g.since.return_value = f'Native dialogue menu: actor={form(0x98138)} info={form(0x9811C)} choices=1'
        with patch('run_main_quest.time.sleep'):
            course.bridge_step(g, point)
        self.assertEqual(g.move.call_args_list, [call(step, interrupt=course.ILEND), call(step)])
        self.assertEqual(g.key.call_args_list, [call('1'), call('1')])
        self.assertEqual([c.args[1] for c in g.dialogue.call_args_list], ['09811c', '098154', '1778cf'])

    def test_stop_swinging_when_savlian_finishes_the_dremora(self):
        from unittest.mock import Mock
        g = Mock()
        g.since.side_effect = ['', f'native death callback: id=60 actor={form(0x7200E)} killer={form(0x28A7A)}']
        course.fight_with_allies(g, form(0x7200E))
        g.move.assert_called_once()
        g.x.assert_not_called()
