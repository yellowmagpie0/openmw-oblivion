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

    @patch.object(course, 'leave_arvena')
    def test_garden_watch_lands_before_waiting(self, leave):
        from unittest.mock import call
        game = Mock()
        game.since.return_value = 'setstage quest=' + course.FORM + '035713 stage=80'
        game.wait.return_value = (None, '15')
        with patch.object(course.time, 'sleep', game.sleep):
            course.garden_watch(game)
        game.assert_has_calls([call.move('vault -192418 -28357 407'), call.sleep(1), call.move('clock')])
        game.rest.assert_called_once_with(5)

    @patch.object(course, 'leave_arvena')
    @patch('run_dark_brotherhood.wait_until')
    @patch.object(course.time, 'sleep')
    def test_office_trip_retraces_the_aisle_around_the_training_targets(self, sleep, wait, leave):
        from unittest.mock import call
        game = Mock()
        with patch.object(course, 'enter', game.enter):
            course.shop_contract(game)
            course.shop_watch(game)
        game.assert_has_calls([call.enter(game, '0308d5', 'AnvilFightersGuild'),
                               call.walk(course.GUILD_STAIRS[::-1]),
                               call.enter(game, '009bc7', 'AnvilFightersGuildDinningHall')])
        game.assert_has_calls([call.enter(game, '009c29', 'AnvilFightersGuild'),
                               call.walk(course.GUILD_STAIRS), call.enter(game, '03090f', 'AnvilMainGate')])

    def test_shop_contract_requires_promotion_journal_and_access(self):
        self.state["player"]["cell"] = form(0x4F8C8)
        self.player['factions'] = [(form(0x2228F), 1)]
        quest = dict(quest=form(0x35714), stage=10, running=True, journal=[{'stage': 10}])
        self.state['quests'].append(quest)
        flags = self.state['cell_public_flags'] = {form(0x308D0): True}
        course.check_shop(self.state, 10, 0x4F8C8)
        for obj, key, bad in [(self.player, 'factions', [(form(0x2228F), 0)]),
                              (quest, 'running', False), (quest, 'stage', 20), (quest, 'journal', []),
                              (flags, form(0x308D0), False), (self.state['player'], 'cell', form(0x308C3))]:
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(ValueError):
                course.check_shop(self.state, 10, 0x4F8C8)

    def test_shop_briefing_enables_all_three_burglars(self):
        self.state['player']['cell'] = form(0x308D0)
        self.player['factions'] = [(form(0x2228F), 1)]
        self.state['quests'].append(dict(quest=form(0x35714), stage=20, running=True,
                                        journal=[{'stage': 10}, {'stage': 20}]))
        self.state['cell_public_flags'] = {form(0x308D0): True}
        refs = self.state['references'] = [dict(key=form(ref), enabled=True)
                                           for ref in (0x35738, 0x35739, 0x3573A)]
        course.check_briefing(self.state)
        for ref in refs:
            with patch.dict(ref, enabled=False), self.assertRaisesRegex(ValueError, 'burglars'):
                course.check_briefing(self.state)

    @patch.object(course, 'check_briefing')
    def test_do_not_attack_until_all_three_are_inside_and_hostile(self, briefing):
        refs = self.state['references'] = [dict(key=form(ref), cell=form(0x308D0))
                                           for ref in (0x35738, 0x35739, 0x3573A)]
        actors = self.state['native_actor_values'] = [
            dict(actor=r['key'], values=[None] * 33 + [[100]]) for r in refs]
        course.check_intruders(self.state)
        briefing.assert_called_once_with(self.state)
        with patch.dict(refs[1], cell=form(0xAC27)), self.assertRaisesRegex(ValueError, 'hostile'):
            course.check_intruders(self.state)
        actors[2]['values'][33][0] = 5
        with self.assertRaisesRegex(ValueError, 'hostile'):
            course.check_intruders(self.state)

    @patch.object(course, 'check_shop')
    def test_stakeout_requires_three_thieves_no_bounty_and_a_living_shopkeeper(self, shop):
        player, norbert = 'dynamic:player', form(0x35725)
        self.state['player']['reference'] = player
        rep = {'bounty_accumulator': 0}
        self.state['native_actor_values'] = [dict(actor=player, reputation=rep)]
        dead = self.state['native_actor_life'] = [
            dict(actor=form(ref), phase=1, killer=player) for ref in (0x35738, 0x35739, 0x3573A)]
        dead[1]['killer'] = norbert
        course.check_burglars(self.state)
        shop.assert_called_once_with(self.state, 30, 0x308D0)
        with patch.dict(rep, bounty_accumulator=40), self.assertRaisesRegex(ValueError, 'Bounty'):
            course.check_burglars(self.state)
        for bad in [dead[:-1], dead + [dict(actor=norbert, phase=1, killer=player)]]:
            with patch.dict(self.state, native_actor_life=bad), self.assertRaisesRegex(ValueError, 'Norbert'):
                course.check_burglars(self.state)

    @patch.object(course, 'reward_stats')
    def test_shop_reward_requires_completion_access_gold_fame_and_no_bounty(self, stats):
        self.state['player']['reference'] = 'dynamic:player'
        quest = dict(quest=form(0x35714), stage=100, running=False,
                     journal=[{'stage': s} for s in (10, 20, 30, 100)])
        self.state['quests'].append(quest)
        flags = self.state['cell_public_flags'] = {form(0x308D0): False}
        rep = {'bounty_accumulator': 0}
        self.state['native_actor_values'] = [dict(actor='dynamic:player', reputation=rep)]
        before = (131, 6, 16)
        stats.return_value = (231, 7, 16)
        course.check_shop_reward(self.state, before)
        for obj, key, bad in [(quest, 'running', True), (quest, 'journal', []),
                              (flags, form(0x308D0), True), (rep, 'bounty_accumulator', 40)]:
            with patch.dict(obj, {key: bad}), self.assertRaises(ValueError):
                course.check_shop_reward(self.state, before)
        for paid in [(230, 7, 16), (231, 6, 16)]:
            stats.return_value = paid
            with self.assertRaisesRegex(ValueError, 'rewards'):
                course.check_shop_reward(self.state, before)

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

    def test_hunt_requires_active_escort_before_arrival(self):
        actor = form(0xBC72)
        self.rats.update(stage=50, running=True, journal=[{'stage': i} for i in range(10, 51, 10)])
        variable = {'value': 1}
        self.state['script_instances'] = [{'context': actor, 'unit': form(0x36634) + '@1', 'locals': [variable]}]
        ai = {'actor': actor, 'package': form(0x36632), 'phase': 3}
        self.state['actor_ai'] = [ai]
        course.check_hunt(self.state, 0x36632, 1, completed=False)
        ai['phase'] = 7
        with self.assertRaisesRegex(ValueError, 'phase'):
            course.check_hunt(self.state, 0x36632, 1, completed=False)
        ai.update(package=form(0x36633), phase=2)
        with self.assertRaisesRegex(ValueError, 'variable'):
            course.check_hunt(self.state, 0x36633, 3)
        variable['value'] = 3
        course.check_hunt(self.state, 0x36633, 3)

    def test_follow_hunter_to_the_right_floor(self):
        for height, nearby, moves in [
            ('73', 'false', ['use 01b99e', 'blocker 00bc72 120', 'use 01b99f']),
            ('73', 'true', ['use 01b99e', 'blocker 00bc72 120']),
            ('-198', 'false', ['use 01b99b']),
        ]:
            with self.subTest(height=height, nearby=nearby), patch.object(course.time, 'sleep'):
                g = Mock()
                g.wait.side_effect = [(None, height), None, (None, nearby), None]
                course.find_hunter(g)
                self.assertEqual([c.args[0] for c in g.move.call_args_list], ['locate 00bc72'] + moves)
                if nearby == 'true':
                    self.assertEqual(g.walk.call_args.args[0], [(-315,11,68)])

    def test_mountain_lions_topic_with_and_without_shrine_rumor(self):
        from unittest.mock import call
        for rumor in (True, False):
            with self.subTest(rumor=rumor), patch.object(course.time, 'sleep'), patch.object(
                    course, 'enter'), patch.object(course, 'find_hunter'):
                g = Mock()
                g.wait.side_effect = [None, None, None if rumor else TimeoutError()]
                course.pinarus(g)
                expected = [call(941, 461)]
                if not rumor:
                    expected.append(call(941, 435))
                    g.dialogue.assert_called_once_with(g.move.return_value, '03662b')
                self.assertEqual(g.click.call_args_list, expected + [call(988, 655)])
                g.save.assert_called_once_with('HuntAccepted')

    def test_dock_gate_follows_pinarus_across_both_doors(self):
        from unittest.mock import call
        for upstairs in (True, False):
            with self.subTest(upstairs=upstairs), patch.object(course, 'enter') as enter, patch.object(
                    course, 'open_room') as room:
                g = Mock()
                g.wait.side_effect = [(None, '69' if upstairs else '-198'),
                                      (None, 'AnvilExterior02' if upstairs else 'AnvilDockGate'), None]
                course.dock_gate(g)
                self.assertEqual(room.called, upstairs)
                self.assertEqual(enter.call_args_list, [call(g, '0c52cb', 'AnvilExterior02'),
                                                        call(g, '006b97', 'AnvilDockGate')])
                self.assertEqual('door-transition-complete' in g.wait.call_args.args[1], upstairs)
                g.save.assert_called_once_with('DockGate')

    def test_stop_following_when_pinarus_starts_the_hunt(self):
        g = Mock()
        greeting = 'Native dialogue menu: actor=' + form(0xBC72) + ' info=' + form(0x3661B)
        g.since.side_effect = ['', '', '', greeting]
        with patch.object(course.time, 'sleep'):
            course.coastal_trail(g)
        self.assertEqual(g.move.call_count, 2)
        for action in g.move.call_args_list:
            self.assertEqual(action.args[0], 'approach 00bc72')
            self.assertRegex(greeting, action.kwargs['interrupt'])
        g.shot.assert_called_once_with('pride')
        g.save.assert_called_once_with('HuntStarted')

    def test_contract_waits_for_arvena_to_unlock_her_door(self):
        with patch.object(course.time, 'sleep'):
            g = Mock()
            course.rat_contract(g)
        calls = g.method_calls
        unlock = next(i for i, c in enumerate(calls) if c[0] == 'wait' and '0308d6 locked=0' in c.args[1])
        self.assertEqual(calls[unlock + 1], unittest.mock.call.move('talk 0308d6', 75))

    def test_hunt_requires_four_lions_and_a_living_partner(self):
        self.state['player']['reference'] = form(0x14)
        dead = self.state['native_actor_life'] = [
            {'actor': ref, 'killer': form(0xBC72 if i else 0x14), 'phase': 1}
            for i, ref in enumerate(course.LIONS)]
        course.check_pride(self.state)
        dead[-1]['phase'] = 0
        with self.assertRaisesRegex(ValueError, 'four lions'):
            course.check_pride(self.state)
        dead[-1]['phase'] = 1
        dead.append({'actor': form(0xBC72), 'killer': course.LIONS[0], 'phase': 1})
        with self.assertRaisesRegex(ValueError, 'survive'):
            course.check_pride(self.state)

    def test_hunt_journal_includes_stage_55(self):
        self.state['player']['cell'] = form(0x5697)
        self.membership['stage'] = 100
        self.player['factions'] = [[form(0x2228F), 0]]
        self.state['cell_public_flags'] = {form(0x308C3): True, form(0x4CE5C): True}
        self.rats.update(stage=55, journal=[{'stage': i} for i in (10, 20, 30, 40, 50, 55)])
        course.check_entry(self.state, 55, True, cell=0x5697)
        self.rats['journal'].pop()
        with self.assertRaisesRegex(ValueError, 'history'):
            course.check_entry(self.state, 55, True, cell=0x5697)

    def test_only_the_hunt_greeting_can_interrupt_combat(self):
        for greeted in (True, False):
            with self.subTest(greeted=greeted), patch.object(course.time, 'sleep'), patch(
                    'run_main_quest.fight_with_allies', side_effect=TimeoutError()):
                g = Mock()
                g.wait.return_value = (None, 'true')
                g.since.return_value = ('Native dialogue menu: actor=' + form(0xBC72) + ' info='
                                        + form(0x3661A if greeted else 0x3661B))
                if greeted:
                    course.lion_hunt(g)
                    g.save.assert_called_once_with('PrideDefeated')
                else:
                    with self.assertRaises(TimeoutError):
                        course.lion_hunt(g)
                    g.save.assert_not_called()

    def test_report_the_hunt_on_arvenas_current_floor(self):
        for height, doors in [('69', ['04ce82', '04ce83']), ('-198', [])]:
            with self.subTest(height=height), patch.object(course.time, 'sleep'), patch.object(
                    course, 'travel'), patch.object(course, 'open_room') as room:
                g = Mock()
                g.wait.return_value = (None, height)
                course.hunters_return(g)
                self.assertEqual([c.args[1] for c in room.call_args_list], doors)
                g.dialogue.assert_called_once_with(g.move.return_value, '036624')
                g.save.assert_called_once_with('AnotherLion')

    def test_second_lion_requires_both_kills(self):
        self.state['player']['reference'] = form(0x14)
        dead = self.state['native_actor_life'] = [
            {'actor': form(0x4CED7), 'killer': form(0x14), 'phase': 1}]
        with patch.object(course, 'check_entry') as entry:
            with self.assertRaisesRegex(ValueError, 'second lion'):
                course.check_lion(self.state, 65)
            dead.append(dict(dead[0], actor=form(0x4CED8)))
            course.check_lion(self.state, 65)
            entry.assert_called_with(self.state, 65, True, cell=0x4CE5C)

    def test_first_lion_returns_to_arvena_second_stops_in_cellar(self):
        with patch.object(course.time, 'sleep'):
            for action, actor, checkpoint, exits in [
                    (course.basement_lion, '04ced7', 'PinarusRequested', True),
                    (course.second_lion, '04ced8', 'SecondLion', False)]:
                g = Mock()
                g.wait.return_value = (None, '69')
                action(g)
                self.assertEqual(g.kill.call_args.args[0], actor)
                g.save.assert_called_with(checkpoint)
                self.assertEqual('talk 04cf45' in [c.args[0] for c in g.move.call_args_list], exits)

    def test_quill_cargo_distinguishes_inventory_and_individual_drops(self):
        from verify_fighters_guild_quill_drop import ACTOR, LOOKOUT_CELL, VENISON
        self.rats['stage'] = 70
        portion = {'base': VENISON, 'count': 5}
        refs = self.state['references'] = [{'key': ACTOR, 'inventory': [portion]}]
        self.assertEqual(course.cargo(self.state), (70, 5, {}))
        self.rats['stage'] = 80
        portion['count'] -= 1
        key = 'dynamic:native-reference:00000001'
        refs.append({'key': key, 'base': VENISON, 'cell': LOOKOUT_CELL, 'position': [1, 2, 3],
                     'custom_state': {}, 'deleted': False})
        self.assertEqual(course.cargo(self.state), (80, 4, {key: (LOOKOUT_CELL, [1, 2, 3], 1)}))

    def test_witness_requires_one_portion_at_the_lookout(self):
        from verify_fighters_guild_quill_drop import LOOKOUT_CELL
        drop = (LOOKOUT_CELL, [-192833.9, -28288.2, 375], 1)
        with patch.object(course, 'cargo', return_value=(80, 4, {'one': drop})):
            course.check_drop(self.state)
        for result in [(70, 4, {'one': drop}), (80, 5, {'one': drop}), (80, 4, {}),
                       (80, 4, {'one': drop, 'two': drop}), (80, 4, {'one': (LOOKOUT_CELL, [0, 0, 0], 1)})]:
            with self.subTest(result=result), patch.object(course, 'cargo', return_value=result):
                with self.assertRaises(ValueError):
                    course.check_drop(self.state)

    def test_confession_needs_the_follow_up_topic(self):
        from unittest.mock import call
        with patch.object(course.time, 'sleep'):
            g = Mock()
            g.wait.side_effect = [None, TimeoutError()]
            course.confession(g)
        g.key.assert_called_once_with('1')
        self.assertEqual(g.click.call_args_list, [call(941, 435), call(941, 411), call(988, 655)])
        self.assertEqual([c.args[1] for c in g.dialogue.call_args_list], ['036619', '03663d', '036623'])
        g.save.assert_called_once_with('QuillConfessed')

    def test_reward_requires_each_gain_and_the_next_contract(self):
        shop = {'quest': form(0x35714), 'running': True, 'stage': 0}
        self.state['quests'].append(shop)
        with patch.object(course, 'check_entry') as entry, patch.object(course, 'reward_stats') as stats:
            for paid in [(130, 6, 16), (131, 5, 16), (131, 6, 15)]:
                stats.return_value = paid
                with self.assertRaisesRegex(ValueError, 'rewards'):
                    course.check_payment(self.state, (31, 5, 15))
            stats.return_value = (131, 6, 16)
            course.check_payment(self.state, (31, 5, 15))
            entry.assert_called_with(self.state, 100, False, cell=0x308C3)
            shop['running'] = False
            with self.assertRaisesRegex(ValueError, 'Shopkeeper'):
                course.check_payment(self.state, (31, 5, 15))
