import copy
import json
from pathlib import Path
import subprocess
import unittest

from scripts.tes4_m15_fixture_preflight import blocking_dodge_source, approach_witness, forward_source_stage, pending_npc_power_source
from scripts.tes4_m15_fixture_preflight import applied_side_power_source, right_power_spacing_setup
from scripts.tes4_m15_fixture_preflight import pending_backward_overlap_source, applied_backward_interruption_source
from scripts.tes4_m15_fixture_preflight import pending_physical_backward_interruption_source
from scripts.tes4_m15_fixture_preflight import joined_power_capture_setup, validate_recoil_contact_waits, standing_capture_setup, recovery_query_setup
from scripts.tes4_m15_fixture_preflight import validate_gamepad_stick_inputs, regenerated_fatigue_endpoint, is_current_fixture_schema, creature_disease_course_state
from scripts.tes4_m15_fixture_preflight import creature_gamepad_recovery_setup, creature_gamepad_setup_only
from scripts.tes4_m15_fixture_preflight import gamepad_controller_ready_actions
from scripts.tes4_m15_fixture_preflight import creature_gamepad_reference_tail
from scripts.tes4_m15_fixture_preflight import gamepad_view_ready_actions


class FixturePreflightTests(unittest.TestCase):
    def test_creature_passive_sources_distinguish_cold_pending_and_applied_ownership(self):
        from tes4_m15_fixture_preflight import creature_passive_course_state
        actor = 'content:fixture.esp:000802'
        effects = [dict(spell='content:oblivion.esm:000100', spell_type=4,
                        effects=[[0, int.from_bytes(b'WKSH', 'little'), 68, -20, 20],
                                 [1, int.from_bytes(b'RSFI', 'little'), 61, 33, 33]])]
        state = dict(native_actor_values=[])
        self.assertTrue(creature_passive_course_state(state, actor, effects, stage='cold')['passed'])
        bad_effects = copy.deepcopy(effects); bad_effects[0]['effects'][0][4] = None
        with self.assertRaises(ValueError):
            creature_passive_course_state(state, actor, bad_effects, stage='cold')
        values = [[0, None, None, None] for _ in range(72)]
        state['native_actor_values'] = [dict(actor=actor, owner=1, process=0, values=values,
                                           passive_abilities=[])]
        self.assertTrue(creature_passive_course_state(state, actor, effects, stage='pending')['passed'])
        row = state['native_actor_values'][0]
        row.update(process=1, passive_abilities=copy.deepcopy(effects))
        values[68][1], values[61][1] = -20, 33
        before = copy.deepcopy(state)
        self.assertTrue(creature_passive_course_state(state, actor, effects, stage='applied')['passed'])
        self.assertEqual(state, before)
        for fault in ['unknown', 'quantity', 'duplicate', 'wrong_channel', 'missing', 'low', 'extra']:
            bad = copy.deepcopy(state); target = bad['native_actor_values'][0]
            if fault == 'unknown': target['passive_abilities'] = None
            if fault == 'quantity': target['passive_abilities'][0]['effects'][0][4] = None
            if fault == 'duplicate': target['values'][61][1] = 66
            if fault == 'wrong_channel': target['values'][61] = [33, None, None, None]
            if fault == 'missing': target['values'][61][1] = None
            if fault == 'low': target['process'] = 0
            if fault == 'extra': target['passive_abilities'] += copy.deepcopy(effects)
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                creature_passive_course_state(bad, actor, effects, stage='applied')
        for stage in ['cold', 'pending', 'invalid']:
            with self.subTest(stage=stage), self.assertRaises(ValueError):
                creature_passive_course_state(state, actor, effects, stage=stage)

    def test_gamepad_view_waits_for_rendered_world_and_aborts_failed_prerequisite(self):
        source = [dict(type='gamepad_button', value='rightstick', hold_seconds=.08),
                  dict(type='wait_log', pattern='M15 course view: thirdPerson=true')]
        before = copy.deepcopy(source)
        result = gamepad_view_ready_actions(source)
        self.assertEqual(source, before)
        self.assertEqual(result[1], source[0])
        self.assertTrue(result[0]['after_start'])
        self.assertIn('visible=true', result[0]['pattern'])
        self.assertTrue(result[2]['abort_on_failure'])
        self.assertEqual(gamepad_view_ready_actions(result), result)
        # An actual saved third-person continuation must never toggle again.
        fresh = gamepad_view_ready_actions(source[1:])
        self.assertEqual(len(fresh), 1)
        self.assertTrue(fresh[0]['abort_on_failure'])
        self.assertEqual(gamepad_view_ready_actions([]), [])

    def gamepad_tail_manifests(self):
        fresh = dict(virtual_gamepad=True, files=[dict(path='observer.lua', content='same actor/geometry')],
            actions=[dict(type='gamepad_axis', axis='left_trigger', value=0),
                     dict(type='screenshot', name='combined-target-hit.png')]
                    + [dict(type='key_held', value='F5') for _ in range(5)])
        reference = copy.deepcopy(fresh)
        reference['actions'][2:2] = [dict(type='gamepad_axis', axis='right_x', value=-.24),
            dict(type='wait_log', pattern='M15 course geometry:.*farFacing=true', after_start=True),
            dict(type='gamepad_axis', axis='right_x', value=0),
            dict(type='wait_log', pattern='M15 course geometry:.*nearWall=true', after_start=True)]
        return fresh, reference

    def test_gamepad_continuation_reuses_reference_heading_without_replaying_recovery(self):
        fresh, reference = self.gamepad_tail_manifests(); before = copy.deepcopy((fresh, reference))
        result = creature_gamepad_reference_tail(fresh, reference)
        self.assertEqual((fresh, reference), before)
        self.assertEqual(result['actions'][:2], fresh['actions'][:2])
        self.assertEqual(result['actions'][2:], reference['actions'][2:])
        self.assertEqual(sum(a.get('value') == 'F5' for a in result['actions']), 5)
        self.assertEqual(creature_gamepad_reference_tail(result, reference), result)

    def test_gamepad_reference_tail_rejects_mismatched_or_unguarded_sources(self):
        for fault in range(5):
            fresh, reference = self.gamepad_tail_manifests()
            if fault == 0: reference['virtual_gamepad'] = False
            if fault == 1: reference['files'][0]['content'] = 'different actor/geometry'
            if fault == 2: reference['actions'].pop()
            if fault == 3: reference['actions'].insert(2, dict(type='mouse_move', x=1600, y=0))
            if fault == 4:
                reference['actions'] = [a for a in reference['actions'] if 'nearWall' not in a.get('pattern', '')]
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                creature_gamepad_reference_tail(fresh, reference)

    def test_held_gamepad_waits_for_open_before_pressure_and_world_load(self):
        source = [dict(type='gamepad_axis', axis='left_trigger', value=1),
                  dict(type='wait_log', pattern='Applied TES4 runtime state:')]
        original = copy.deepcopy(source)
        result = gamepad_controller_ready_actions(source)
        self.assertEqual(source, original)
        self.assertEqual(result[1:], source)
        self.assertEqual(result[0]['pattern'], 'Detected game controller: Xbox 360 Controller')
        self.assertTrue(result[0]['abort_on_failure'])
        self.assertEqual(gamepad_controller_ready_actions(result), result)

    def test_ready_gamepad_and_keyboard_courses_keep_their_controls(self):
        ready = [dict(type='wait_log', pattern='Detected game controller: Xbox 360 Controller'),
                 dict(type='gamepad_button', value='rightstick')]
        keyboard = [dict(type='key_held', value='F5')]
        self.assertEqual(gamepad_controller_ready_actions(ready), ready)
        self.assertEqual(gamepad_controller_ready_actions(keyboard), keyboard)

    def creature_recovery_manifest(self):
        return dict(name='Creature course', virtual_gamepad=True, expected_log=['contact'], forbidden_log=[],
            files=[dict(path='scripts/m15_course_observer.lua', content='''
local activationDistance=(t+util.vector3(0,0,40)-camera.getPosition()):length()
local viewEnd=camera.getViewTransform():inverse():apply(util.vector3(0,0,-150))
local faced=nearby.castRenderingRay(camera.getPosition(),viewEnd,{{ignore=self}})
return activationDistance
''')], actions=[dict(type='mouse_move', x=0, y=-1760),
                dict(type='wait_log', pattern='M15 course activation preflight: reachable=true'),
                dict(type='gamepad_button', value='a'), dict(type='mouse_move', x=0, y=1760)])

    def test_creature_gamepad_aim_is_observed_and_sticks_release_without_mutation(self):
        manifest = self.creature_recovery_manifest(); original = copy.deepcopy(manifest)
        result = creature_gamepad_recovery_setup(manifest, baseline_pitch=.9, recovery_look=-1760)
        self.assertEqual(manifest, original)
        self.assertEqual(validate_gamepad_stick_inputs(result, .1), 2)
        sticks = [a['value'] for a in result['actions'] if a['type'] == 'gamepad_axis']
        self.assertEqual(sticks, [-.22, 0, .22, 0])
        waits = [a for a in result['actions'] if a['type'] == 'wait_log' and a.get('after_start')]
        self.assertEqual(len(waits), 2)
        self.assertIn('M15 Creature gamepad aim: target=true', [a['pattern'] for a in waits])
        prefix = creature_gamepad_setup_only(result)
        self.assertFalse(any(a['type'] == 'gamepad_button' for a in prefix['actions']))
        self.assertIn('M15 melee hit committed:', prefix['forbidden_log'])
        self.assertNotIn('contact', prefix['expected_log'])

    def test_creature_gamepad_focus_uses_production_camera_boom_distance(self):
        result = creature_gamepad_recovery_setup(self.creature_recovery_manifest(),
            baseline_pitch=.9, recovery_look=-1760)
        observer = result['files'][0]['content'].replace('{{', '{').replace('}}', '}')
        setup = '''
local boom,hitDistance=0,0
local function vector(z) return setmetatable({z=z},{__sub=function(a,b) return vector(a.z-b.z) end,
 __index={length=function(a) return math.abs(a.z) end}}) end
target={};self={}
camera={MODE={ThirdPerson=2},getMode=function() return boom>0 and 2 or 1 end,
 getThirdPersonDistance=function() return boom end,getPitch=function() return .9 end,
 getPosition=function() return vector(0) end,
 getViewTransform=function() return {inverse=function() return {apply=function(_,v) return v end} end} end}
util={vector3=function(_,_,z) return vector(z) end}
nearby={castRenderingRay=function(_,to,options)
 assert(options.ignore==self and -to.z==150+boom)
 return {hitObject=hitDistance<=150+boom and target or nil,hitPos=vector(-hitDistance)} end}
local function inspect()
'''
        # Lua local function recursion needs its name in scope before the initializer.
        setup = setup.replace('local function vector(z)', 'function vector(z)')
        checks = '''
end
for _,offset in ipairs({0,240}) do
 boom=offset
 hitDistance=offset+149;assert(inspect()==149)
 hitDistance=offset+150;assert(inspect()==150)
 hitDistance=offset+151;assert(inspect()==math.huge)
end
'''
        run = subprocess.run(['luajit', '-'], input=setup + observer + checks,
                             text=True, capture_output=True)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(run.stdout.count('aim: target=true'), 2)
        self.assertEqual(run.stdout.count('aim: target=false'), 4)

    def test_creature_gamepad_preflight_rejects_unknown_controls_or_partial_aim(self):
        for pitch in [float('nan'), 2, True]:
            with self.assertRaises(ValueError):
                creature_gamepad_recovery_setup(self.creature_recovery_manifest(),
                    baseline_pitch=pitch, recovery_look=-1760)
        for fault in range(3):
            manifest = self.creature_recovery_manifest()
            if fault == 0: manifest['virtual_gamepad'] = False
            if fault == 1: manifest['actions'].pop()
            if fault == 2: manifest['files'][0]['content'] = ''
            with self.assertRaises(ValueError):
                creature_gamepad_recovery_setup(manifest, baseline_pitch=.9, recovery_look=-1760)
        with self.assertRaises(ValueError): creature_gamepad_setup_only(dict(actions=[]))

    def test_disease_course_distinguishes_cold_selected_none_and_applied_owners(self):
        player, actor, spell = 'dynamic:player:0000000000000001', 'content:test.esp:000802', 'content:oblivion.esm:098416'
        row = dict(actor=player, owner=0, passive_abilities=[], values=[[40, 0, 0, 0] for _ in range(72)])
        state = dict(player=dict(reference=player), native_actor_values=[row])
        self.assertEqual(creature_disease_course_state(state, actor, spell, cold=True)['source'], 'cold-pending')
        carrier = dict(actor=actor, owner=1, process=1, leveled_contact_spells=[])
        state['native_actor_values'].append(carrier)
        self.assertEqual(creature_disease_course_state(state, actor, spell, selected=False)['source'], 'none')
        carrier['leveled_contact_spells'] = [spell]
        self.assertEqual(creature_disease_course_state(state, actor, spell, selected=True)['source'], 'selected')
        row['passive_abilities'] = [dict(spell=spell, spell_type=1,
            effects=[[0, int.from_bytes(b'DRAT', 'little'), 1, -5, 5]])]
        row['values'][1][1] = -5
        original = copy.deepcopy(state)
        self.assertTrue(creature_disease_course_state(state, actor, spell, selected=True, applied=True)['applied'])
        self.assertEqual(state, original)
        for mutation in (lambda x: x['native_actor_values'][0].update(passive_abilities=None),
                         lambda x: x['native_actor_values'][0]['passive_abilities'][0].update(spell_type=4),
                         lambda x: x['native_actor_values'][0]['values'][1].__setitem__(1, 0),
                         lambda x: x['native_actor_values'][1].update(leveled_contact_spells=[]),
                         lambda x: x['native_actor_values'][1].update(leveled_contact_spells=None)):
            bad = copy.deepcopy(state); mutation(bad)
            with self.assertRaises(ValueError): creature_disease_course_state(bad, actor, spell, applied=True)
        with self.assertRaises(ValueError): creature_disease_course_state(state, actor, spell, applied=False)
        with self.assertRaises(ValueError): creature_disease_course_state(state, actor, spell, cold=True)
        with self.assertRaises(ValueError): creature_disease_course_state(state, actor, spell, selected=False, applied=True)

    def test_regenerated_npc_fatigue_comparison_preserves_raw_state_and_other_fields(self):
        actor = 'content:test.esm:000001'
        row = dict(actor=actor, owner=1, process=1, process_action=-1, process_knocked_state=0,
                   values=[[0, 0, 0, 0] for _ in range(72)])
        row['values'][8] = [73, 0, 0, -7]
        row['values'][10] = [160, 0, 0, -4.76837158203125e-6]
        state = dict(native_actor_values=[row], physical_actions=dict(next=6, pending=[]), physical_action_owners=[])
        original = copy.deepcopy(state)
        compared, witness = regenerated_fatigue_endpoint(state, actor)
        self.assertEqual(state, original)
        self.assertEqual(witness['active_query'], 160)
        self.assertEqual(witness['low_query'], 160)
        self.assertLess(abs(witness['damage']), witness['maximum_absolute_residue'])
        expected = copy.deepcopy(state['native_actor_values']); expected[0]['values'][10][3] = 0
        self.assertEqual(compared, expected)
        self.assertEqual(compared[0]['values'][8], row['values'][8])
        row['values'][10][3] = 0
        self.assertEqual(regenerated_fatigue_endpoint(state, actor)[0], state['native_actor_values'])

    def test_regenerated_fatigue_rejects_observable_or_active_debt(self):
        actor = 'content:test.esm:000001'
        row = dict(actor=actor, owner=1, process=1, process_action=-1, process_knocked_state=0,
                   values=[[0, 0, 0, 0] for _ in range(72)])
        row['values'][10] = [160, 0, 0, 0]
        state = dict(native_actor_values=[row], physical_actions=dict(next=6, pending=[]), physical_action_owners=[])
        for debt in [-.001, -1e-5, 1e-7, None, True, float('nan'), float('inf')]:
            changed = copy.deepcopy(state); changed['native_actor_values'][0]['values'][10][3] = debt
            with self.subTest(debt=debt), self.assertRaises(ValueError):
                regenerated_fatigue_endpoint(changed, actor)
        for base in [0, 160.5]:
            changed = copy.deepcopy(state); changed['native_actor_values'][0]['values'][10][0] = base
            with self.subTest(base=base), self.assertRaises(ValueError):
                regenerated_fatigue_endpoint(changed, actor)
        for key, value in [('owner', 0), ('process', 0), ('process_action', 6), ('process_knocked_state', 1)]:
            changed = copy.deepcopy(state); changed['native_actor_values'][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                regenerated_fatigue_endpoint(changed, actor)
        for field, value in [('native_actor_values', []), ('physical_action_owners', [dict(id=5, actor=actor)]),
                             ('physical_actions', dict(next=6, pending=[5]))]:
            changed = copy.deepcopy(state); changed[field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                regenerated_fatigue_endpoint(changed, actor)

    def test_stick_guard_preserves_valid_commands_releases_and_trigger_policy(self):
        manifest = dict(actions=[dict(type='gamepad_axis', axis=axis, value=value)
            for axis, value in [('left_x', -.35), ('right_x', .22), ('right_y', .35),
                                ('right_y', 0), ('left_trigger', .05)]])
        original = copy.deepcopy(manifest)
        self.assertEqual(validate_gamepad_stick_inputs(manifest, .1), 3)
        self.assertEqual(manifest, original)

    def test_stick_guard_rejects_retained_pitch_failure_before_runtime(self):
        for value in [.1, -.1, .05, -.05]:
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, 'dead zone'):
                validate_gamepad_stick_inputs(dict(actions=[
                    dict(type='gamepad_axis', axis='right_y', value=value)]), .1)

    def test_stick_guard_rejects_malformed_values_and_dead_zones(self):
        for value in [None, True, float('nan'), float('inf'), -1.1, 1.1]:
            with self.subTest(value=value), self.assertRaises(ValueError):
                validate_gamepad_stick_inputs(dict(actions=[
                    dict(type='gamepad_axis', axis='left_y', value=value)]), .1)
        for dead_zone in [None, True, float('nan'), float('inf'), -.1, 1]:
            with self.subTest(dead_zone=dead_zone), self.assertRaises(ValueError):
                validate_gamepad_stick_inputs(dict(actions=[]), dead_zone)

    def test_dodge_source_requires_actual_consumed_in_flight_action(self):
        from scripts.tests.test_tes4_runtime_state import Tes4RuntimeStateTests
        state = Tes4RuntimeStateTests().dodge_state()
        # The codec fixture also carries unrelated old pending actions; a
        # normal-input continuation course must start with a quiet ledger.
        state['physical_actions']['pending'] = []
        state['physical_action_owners'] = []
        self.assertEqual(blocking_dodge_source(state)['group'], 11)
        for fault in range(6):
            broken = copy.deepcopy(state); row = broken['native_melee_states'][0]
            if fault == 0: row.pop('dodge')
            if fault == 1: row['dodge']['body']['time'] = row['dodge']['body']['begin']
            if fault == 2: row['dodge']['body']['time'] = row['dodge']['body']['end']
            if fault == 3: row['dodge']['first_person'] = None
            if fault == 4: broken['physical_actions']['pending'] = [row['dodge']['action']]
            if fault == 5: next(v for v in broken['native_actor_values']
                if v['actor'] == broken['player']['reference'])['process_action'] = 6
            with self.subTest(fault=fault), self.assertRaises(ValueError): blocking_dodge_source(broken)

    def test_recoil_wait_guard_accepts_recovery_and_preserves_manifest(self):
        manifest = dict(recoil_contact_waits=[dict(actor='player', cause=3)], actions=[
            dict(type='wait_log', pattern='M15 reaction recovered: actor=player cause=3 action=-1'),
            dict(type='wait_log', pattern='M15 melee finished: actor=npc id=3 action=-1')])
        original = copy.deepcopy(manifest)
        self.assertEqual(validate_recoil_contact_waits(manifest), 1)
        self.assertEqual(manifest, original)
        self.assertEqual(validate_recoil_contact_waits(dict(actions=[])), 0)

    def test_recoil_wait_guard_rejects_retained_wrong_completion_event(self):
        manifest = dict(recoil_contact_waits=[dict(actor='player', cause=3)], actions=[
            dict(type='wait_log', pattern='M15 melee finished: actor=player id=3 action=-1')])
        with self.assertRaisesRegex(ValueError, 'Recoil contact cannot await ordinary completion: 3'):
            validate_recoil_contact_waits(manifest)

    def test_recoil_wait_guard_rejects_malformed_actor_cause_metadata(self):
        for declarations in [None, {}, [None], [dict(actor='', cause=3)],
                             [dict(actor='player', cause=True)], [dict(actor='player', cause=0)],
                             [dict(actor='player', cause=2**64)], [dict(actor='player')]]:
            with self.subTest(declarations=declarations), self.assertRaises(ValueError):
                validate_recoil_contact_waits(dict(actions=[], recoil_contact_waits=declarations))

    def test_joined_framing_preserves_original_save_and_gameplay_requirements(self):
        data = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((data / 'oblivion_m15_combined_melee.json').read_text())
        original = copy.deepcopy(manifest)
        spaced = right_power_spacing_setup(manifest, json.loads((data / 'm15_right_power_setup.json').read_text()))
        recipe = json.loads((data / 'm15_forward_capture.json').read_text())['joined_course']
        framed = joined_power_capture_setup(spaced, recipe, (data / 'm15_forward_capture_guard.lua').read_text())
        self.assertEqual(manifest, original)
        saves = lambda value: [a for a in value['actions'] if a.get('value') == 'F5']
        self.assertEqual(saves(framed), saves(original))
        backsteps = [a for a in framed['actions'] if a['type'] == 'key_held' and a.get('value') == 's']
        self.assertEqual(backsteps, [dict(type='key_held', value='s', hold_seconds=recipe['left_backstep_seconds'])])
        self.assertEqual(framed['forbidden_log'], original['forbidden_log'])
        self.assertTrue(set(original['expected_log']).issubset(framed['expected_log']))
        broken = copy.deepcopy(spaced)
        broken['files'] = [f for f in broken['files'] if not f['path'].endswith('m15_course_observer.lua')]
        with self.assertRaises((ValueError, StopIteration)):
            joined_power_capture_setup(broken, recipe, '')

    def test_active_forward_capture_preserves_gameplay_and_requires_applied_whole_body(self):
        data = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((data / 'oblivion_m15_combined_melee.json').read_text())
        original = copy.deepcopy(manifest)
        spaced = right_power_spacing_setup(manifest,
            json.loads((data / 'm15_right_power_setup.json').read_text()))
        recipe = json.loads((data / 'm15_forward_capture.json').read_text())['joined_course']
        recipe.pop('settled_capture')
        recipe['active_forward_capture'] = True
        framed = joined_power_capture_setup(spaced, recipe, '')
        self.assertEqual(manifest, original)
        saves = lambda value: [a for a in value['actions'] if a.get('value') == 'F5']
        self.assertEqual(saves(framed), saves(original))
        self.assertEqual(framed['forbidden_log'], original['forbidden_log'])
        self.assertTrue(set(original['expected_log']).issubset(framed['expected_log']))
        i = next(i for i, a in enumerate(framed['actions'])
                 if a.get('name') == 'combined-forward-power.png')
        self.assertEqual(framed['actions'][i-1]['pattern'],
                         'M15 joined forward frame: applied=true visible=true')
        self.assertTrue(framed['actions'][i-1]['after_start'])
        self.assertEqual(framed['actions'][i+1]['value'], 'F5')
        observer = next(f['content'] for f in framed['files']
                        if f['path'].endswith('m15_course_observer.lua'))
        self.assertIn('joinedCameraProbe.framedVisible(target,screen)', observer)
        self.assertNotIn('newSettled', observer)
        for invalid in [1, None, 'true']:
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                joined_power_capture_setup(spaced, dict(recipe, active_forward_capture=invalid), '')
        with self.assertRaises(ValueError):
            joined_power_capture_setup(spaced, dict(recipe, settled_capture={}), '')

    def test_joined_settled_capture_keeps_gameplay_gates_and_photographs_before_save_io(self):
        data = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((data / 'oblivion_m15_combined_melee.json').read_text())
        original = copy.deepcopy(manifest)
        recipe = json.loads((data / 'm15_forward_capture.json').read_text())['joined_course']
        limits = dict(window_seconds=9.75, minimum_seconds=1.5, quiet_seconds=.5,
                      maximum_bounds_speed=5, retreat_distance=150, body_clearance=60)
        recipe = dict(recipe, settled_capture=limits)
        spaced = right_power_spacing_setup(manifest, json.loads((data / 'm15_right_power_setup.json').read_text()))
        framed = joined_power_capture_setup(spaced, recipe, '')
        self.assertEqual(manifest, original)
        saves = lambda value: [a for a in value['actions'] if a.get('value') == 'F5']
        self.assertEqual(saves(framed), saves(original))
        self.assertEqual(framed['forbidden_log'], original['forbidden_log'])
        self.assertTrue(set(original['expected_log']).issubset(framed['expected_log']))
        i = next(i for i,a in enumerate(framed['actions']) if a.get('name') == 'combined-forward-power.png')
        self.assertEqual(framed['actions'][i-1]['pattern'],
                         'M15 joined settled: ready=true window=true visible=true')
        self.assertEqual(framed['actions'][i+1]['value'], 'F5')
        self.assertIn('M15 joined settled retreat: ready=true',
                      [a.get('pattern') for a in framed['actions'][:i]])
        for key,value in [('quiet_seconds', 0), ('window_seconds', 2),
                          ('body_clearance', float('nan')), ('maximum_bounds_speed', True)]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                joined_power_capture_setup(manifest,
                    dict(recipe, settled_capture=dict(limits, **{key:value})), '')

    def recovery_manifest(self):
        data = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((data / 'oblivion_m15_combined_melee.json').read_text())
        course = json.loads((data / 'm15_essential_recovery_course.json').read_text())
        manifest['actions'] = course['resume_actions']
        return manifest, course['recovery_query_observation']

    def test_recovery_queries_are_read_only_and_preserve_original_return(self):
        manifest, recipe = self.recovery_manifest()
        original = copy.deepcopy(manifest)
        observed = recovery_query_setup(manifest, recipe)
        self.assertEqual(manifest, original)
        events = next(f['content'] for f in observed['files'] if f['path'] == 'test-data/events.txt')
        self.assertIn('at 0.1 command content:oblivion.esm:01fc43 GetKnockedState', events)
        self.assertIn('at 60 command player GetWeaponAnimType', events)
        added = [a for a in observed['actions'] if a not in original['actions']]
        self.assertEqual(len(added), 1)
        self.assertEqual(added[0]['type'], 'wait_log')
        self.assertIn('result=1', added[0]['pattern'])
        self.assertIn('result=0', added[0]['pattern'])
        self.assertEqual([a for a in observed['actions'] if a not in added], original['actions'])
        self.assertEqual(observed['forbidden_log'], original['forbidden_log'])
        self.assertTrue(set(original['expected_log']).issubset(observed['expected_log']))

    def test_recovery_query_setup_rejects_mutations_and_invalid_windows(self):
        manifest, recipe = self.recovery_manifest()
        for command in ['DamageAV', 'SetAV', 'Kill', 'StartCombat', 'SetPos']:
            invalid = copy.deepcopy(recipe)
            invalid['queries'][1]['command'] = command
            with self.subTest(command=command), self.assertRaises(ValueError):
                recovery_query_setup(manifest, invalid)
        for times in [[0,60], [.1,2], [.1,float('inf')], [True,60]]:
            with self.subTest(times=times), self.assertRaises(ValueError):
                recovery_query_setup(manifest, dict(recipe, times=times))
        invalid = copy.deepcopy(recipe)
        invalid['queries'][0]['expected'] = [0,0]
        with self.assertRaises(ValueError):
            recovery_query_setup(manifest, invalid)

    def camera_guard(self, checks):
        module = Path(__file__).resolve().parents[1] / 'data/oblivion_compat/m15_forward_capture_guard.lua'
        setup = r'''
local now, pixelX, pixelY, depth, hitId, calls, blocked = 0, 20, 20, -1, 42, 0, false
local vectorMeta = {}
local function vector(x,y,z) return setmetatable({x=x,y=y,z=z},vectorMeta) end
vectorMeta.__add=function(a,b) return vector(a.x+b.x,a.y+b.y,a.z+b.z) end
local self = {}
local boundsCenter, boundsHalf = vector(4,5,6), vector(20,30,70)
local target = setmetatable({}, {
 __index=function(_,k)
  if k=='id' then return 42
  elseif k=='getBoundingBox' then return function() return {center=boundsCenter,halfSize=boundsHalf} end
  elseif k=='position' then error('Visibility must follow rendered bounds, not the actor foot anchor') end
 end,
 __newindex=function() error('Camera probe must not mutate the actor') end})
package.loaded['openmw.self']=self
package.loaded['openmw.util']={vector3=vector}
package.loaded['openmw.core']={getSimulationTime=function() return now end}
package.loaded['openmw.camera']={
 worldToViewportVector=function() return {x=pixelX,y=pixelY} end,
 getViewTransform=function() return {apply=function() return {z=depth} end} end,
 getPosition=function() return vector(0,0,0) end}
package.loaded['openmw.nearby']={
 COLLISION_TYPE={World=1,HeightMap=2,Door=4},
 castRay=function(_,_,options) assert(options.collisionType==7);return {hit=blocked} end,
 castRenderingRay=function(_,_,options)
 assert(options.ignore==self);calls=calls+1
 return {hitObject=hitId and {id=hitId} or nil} end}
local module=assert(loadfile(arg[1]))()
local screen={x=1280,y=720}
'''
        result = subprocess.run(['luajit', '-', str(module)], input=setup + checks,
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_forward_camera_requires_projected_target_mesh_and_live_window(self):
        self.camera_guard(r'''
local guard=module.new(2)
local visible, active=guard(target,screen);assert(visible and active)
blocked=true;calls=0;visible,active=guard(target,screen)
assert(not visible and active and calls==0) -- A displaced mesh behind a wall is not visible.
blocked=false
for _,id in ipairs({43,false}) do
 hitId=id;visible,active=guard(target,screen);assert(not visible and active)
end
hitId=42
for _,x in ipairs({-1,1280}) do
 pixelX=x;calls=0;visible,active=guard(target,screen)
 assert(not visible and active and calls==0)
end
pixelX=20;depth=1;calls=0;assert(not guard(target,screen) and calls==0)
depth=-1;now=2;calls=0;visible,active=guard(target,screen)
assert(not visible and not active and calls==0)
assert(module.visible(target,screen)) -- Recovery visibility is independent of effect lifetime.
now=-1;visible,active=guard(target,screen);assert(not visible and not active)
''')

    def test_settled_camera_waits_for_continuous_quiet_rendered_bounds(self):
        self.camera_guard(r'''
local guard=module.newSettled(5,1,.5,5)
assert(not guard(target))
now=1;boundsCenter=vector(40,5,6);assert(not guard(target))
now=1.25;assert(not guard(target))
now=1.5;assert(not guard(target))
now=1.75;assert(guard(target))
now=2;boundsHalf=vector(20,30,90);assert(not guard(target))
now=2.25;assert(not guard(target))
now=2.75;assert(guard(target))
now=5;local ready,active=guard(target);assert(not ready and not active)
''')

    def test_settled_camera_rejects_bad_windows_and_a_reversed_clock(self):
        self.camera_guard(r'''
for _,args in ipairs({{0,0,.5,5},{2,1,1,5},{5,-1,.5,5},{5,1,0,5},
 {5,1,.5,0},{5,1,.5,math.huge},{5,1,.5,0/0},{'5',1,.5,5}}) do
 assert(not pcall(module.newSettled,unpack(args)))
end
local guard=module.newSettled(5,1,.5,5)
guard(target);now=1;guard(target);now=1.5;assert(guard(target))
now=1.25;assert(not guard(target))
now=-1;local ready,active=guard(target);assert(not ready and not active)
''')

    def test_full_body_camera_rejects_a_cropped_corner_and_occlusion(self):
        self.camera_guard(r'''
assert(module.framedVisible(target,screen))
package.loaded['openmw.camera'].worldToViewportVector=function(anchor)
 return {x=20,y=anchor.z<0 and -1 or 20}
end
assert(module.visible(target,screen))
assert(not module.framedVisible(target,screen))
package.loaded['openmw.camera'].worldToViewportVector=function() return {x=20,y=20} end
blocked=true;assert(not module.framedVisible(target,screen))
''')

    def test_standing_guard_rejects_cropped_head_even_with_visible_torso(self):
        self.camera_guard(r'''
assert(module.upperVisible(target,screen))
pixelY=15;assert(not module.upperVisible(target,screen))
pixelY=20
local api=package.loaded['openmw.camera']
api.worldToViewportVector=function(anchor) return {x=20,y=anchor.z>50 and -1 or 20} end
assert(not module.upperVisible(target,screen))
api.worldToViewportVector=function() return {x=20,y=20} end
blocked=true;assert(not module.upperVisible(target,screen))
blocked=false;hitId=43;assert(not module.upperVisible(target,screen))
''')

    def test_standing_guard_handles_an_arm_shifted_box_without_accepting_missing_head(self):
        self.camera_guard(r'''
local api=package.loaded['openmw.nearby']
api.castRenderingRay=function(_,anchor,options)
 assert(options.ignore==self)
 return {hitObject=anchor.x>12 and anchor.x<16 and {id=42} or nil}
end
assert(module.upperVisible(target,screen)) -- Centre rays miss the head and torso.
api.castRenderingRay=function(_,anchor)
 return {hitObject=anchor.x>12 and anchor.x<16 and anchor.z<40 and {id=42} or nil}
end
assert(not module.upperVisible(target,screen)) -- A visible chest cannot replace the head band.
''')

    def test_standing_capture_preserves_contacts_saves_and_restores_pitch(self):
        data = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((data / 'oblivion_m15_combined_melee.json').read_text())
        course = json.loads((data / 'm15_essential_recovery_course.json').read_text())
        manifest['actions'] = course['reference_actions']
        original = copy.deepcopy(manifest)
        recipe = dict(mouse_radians_per_unit=1/5120, restore_pitch=.4203128516674042,
                      captures=['essential-before.png', 'essential-recovered.png', 'essential-return.png'])
        framed = standing_capture_setup(manifest, recipe, (data / 'm15_forward_capture_guard.lua').read_text())
        self.assertEqual(manifest, original)
        original_actions = iter(original['actions'])
        for expected in original_actions:
            self.assertIn(expected, framed['actions'])
        self.assertEqual([a for a in framed['actions'] if a.get('value') == 'F5'],
                         [a for a in original['actions'] if a.get('value') == 'F5'])
        self.assertEqual(framed['expected_log'], original['expected_log'])
        self.assertEqual(framed['forbidden_log'], original['forbidden_log'])
        for name in recipe['captures']:
            i = next(i for i,a in enumerate(framed['actions']) if a.get('name') == name)
            self.assertEqual(framed['actions'][i-1]['pattern'], 'M15 standing camera: visible=true')
            self.assertIn('standing restore:', framed['actions'][i+3]['pattern'])
        with self.assertRaises(ValueError):
            standing_capture_setup(manifest, dict(recipe, restore_pitch=float('nan')), '')

    def test_forward_camera_rejects_nonfinite_or_empty_source_windows(self):
        self.camera_guard(r'''
for _,window in ipairs({0,-1,math.huge,0/0,'2',true}) do
 assert(not pcall(module.new,window))
end
''')

    def test_measured_camera_motion_uses_view_geometry_and_actual_pitch(self):
        self.camera_guard(r'''
local api=package.loaded['openmw.camera']
api.getPitch=function() return .25 end
api.getViewTransform=function() return {apply=function() return vector(1,1,-1) end} end
local x,y=module.motion(target,'frame',1/5120)
assert(x==4021 and y==-3151)
x,y=module.motion(target,'level',1/5120);assert(x==0 and y==-1280)
local observed={position=vector(0,0,0),getBoundingBox=function()
 return {center=vector(0,0,0),halfSize=vector(30,40,20)} end}
x,y=module.motion(observed,'aim',1/5120);assert(x==4021 and y==0)
self.position=vector(0,0,0)
self.rotation={apply=function() return vector(0,1,0) end}
api.getPosition=function() return vector(0,0,120) end
observed.position=vector(0,100,0)
x,y=module.motion(observed,'upper',1/5120);assert(x==0 and y==-269)
assert(not pcall(module.motion,target,'unknown',1/5120))
''')

    def side_source(self):
        return dict(player=dict(reference='player'),
            physical_actions=dict(next=12, pending=[]), physical_action_owners=[], native_actor_ragdolls=[],
            native_melee_states=[dict(actor='player', strike=dict(id=11, kind=5,
                contact_committed=True, power_phase=1)),
                dict(actor='target', reaction=dict(contact_id=11, kind=2, inactive=False))])

    def test_applied_side_source_rejects_pending_or_mixed_ownership(self):
        state = self.side_source()
        self.assertEqual(applied_side_power_source(state, 'target')['stage'], 'applied-contact')
        changes = [lambda s: s['physical_actions'].update(next=13),
            lambda s: s['physical_actions']['pending'].append(11),
            lambda s: s['physical_action_owners'].append(dict(id=11)),
            lambda s: s['native_actor_ragdolls'].append(dict(actor='target')),
            lambda s: s['native_melee_states'][0]['strike'].update(contact_committed=False),
            lambda s: s['native_melee_states'][0]['strike'].update(power_phase=0),
            lambda s: s['native_melee_states'][1]['reaction'].update(contact_id=9),
            lambda s: s['native_melee_states'][1]['reaction'].update(inactive=True)]
        for change in changes:
            with self.subTest(change=change):
                state = self.side_source()
                change(state)
                with self.assertRaises(ValueError):
                    applied_side_power_source(state, 'target')

    def right_setup(self):
        root = Path(__file__).resolve().parents[1] / 'data/oblivion_compat'
        manifest = json.loads((root / 'oblivion_m15_combined_melee.json').read_text())
        recipe = json.loads((root / 'm15_right_power_setup.json').read_text())
        return manifest, recipe

    def test_right_setup_preserves_gameplay_assertions_and_prior_course(self):
        manifest, recipe = self.right_setup()
        before = copy.deepcopy(manifest)
        corrected = right_power_spacing_setup(manifest, recipe)
        self.assertEqual(manifest, before)
        for key in ['expected_log', 'forbidden_log']:
            self.assertEqual(corrected[key], manifest[key])
        left = next(i for i, a in enumerate(manifest['actions'])
                    if a.get('name') == 'combined-left-power.png')
        self.assertEqual(corrected['actions'][:left + 1], manifest['actions'][:left + 1])
        right = next(i for i, a in enumerate(manifest['actions'])
                     if a.get('pattern', '').endswith('group=onehandattackrightpower'))
        corrected_right = next(i for i, a in enumerate(corrected['actions'])
                     if a.get('pattern', '').endswith('group=onehandattackrightpower'))
        tail = copy.deepcopy(manifest['actions'][right:])
        self.assertEqual(tail[1], dict(type='mouse_move', x=-1608, y=0))
        tail[1] = dict(type='mouse_move', x=recipe['windup_mouse_x'], y=0)
        self.assertEqual(corrected['actions'][corrected_right:], tail)
        patterns = [a.get('pattern', '') for a in corrected['actions'][left:corrected_right]]
        self.assertIn('M15 course right spacing: retreated=true ready=true', patterns)

    def test_invalid_right_setup_does_not_mutate_source(self):
        manifest, recipe = self.right_setup()
        for change in [dict(retreat_distance=float('nan')), dict(minimum_distance=150),
                       dict(maximum_angle=10), dict(maximum_distance=105),
                       dict(windup_mouse_x=-1608), dict(windup_mouse_x=True)]:
            with self.subTest(change=change), self.assertRaises(ValueError):
                right_power_spacing_setup(manifest, {**recipe, **change})
        corrected = right_power_spacing_setup(manifest, recipe)
        with self.assertRaises(ValueError):
            right_power_spacing_setup(corrected, recipe)

    def state(self):
        return dict(
            player=dict(reference='player'),
            native_actor_values=[dict(actor='target', values=[[0]] * 48 + [[0]],
                process_knocked_state=0, process_action=-1,
                melee_paralysis=[dict(cause=9, duration=10, elapsed=0,
                    applied=False, terminated=False, removed=False)])],
            native_melee_states=[dict(actor='player', strike=dict(id=9, contact_committed=True))],
            native_actor_ragdolls=[], physical_actions=dict(next=10, pending=[]))

    def test_pending_and_applied_source(self):
        state = self.state()
        self.assertEqual(forward_source_stage(state, 'target'), 'pending')
        row = state['native_actor_values'][0]
        row['values'][48] = [1]
        row['melee_paralysis'][0].update(applied=True, elapsed=2)
        row['process_knocked_state'] = 3
        state['native_actor_ragdolls'] = [dict(actor='target')]
        self.assertEqual(forward_source_stage(state, 'target'), 'applied')
        row['melee_paralysis'] = []
        row['values'][48] = [0]
        self.assertIsNone(forward_source_stage(state, 'target'))

    def test_invalid_pending_sources_rejected(self):
        changes = [
            lambda s: s['native_actor_values'][0]['melee_paralysis'][0].update(duration=float('nan')),
            lambda s: s['native_actor_values'][0]['melee_paralysis'][0].update(elapsed=1),
            lambda s: s['native_actor_values'][0]['melee_paralysis'][0].update(removed=True),
            lambda s: s['native_actor_values'][0]['values'].__setitem__(48, [1]),
            lambda s: s['physical_actions']['pending'].append(dict(id=9)),
            lambda s: s['native_melee_states'][0]['strike'].update(contact_committed=False),
            lambda s: s['native_actor_ragdolls'].append(dict(actor='target')),
            lambda s: s['native_actor_values'][0]['melee_paralysis'].append(
                copy.deepcopy(s['native_actor_values'][0]['melee_paralysis'][0])),
        ]
        for change in changes:
            with self.subTest(change=change):
                state = self.state()
                change(state)
                with self.assertRaises(ValueError):
                    forward_source_stage(state, 'target')

    def test_partial_applied_sources_rejected(self):
        for scalar, knocked, bodies in [(0, 3, 1), (1, 0, 1), (1, 3, 0), (1, 3, 2), (float('nan'), 3, 1)]:
            with self.subTest(scalar=scalar, knocked=knocked, bodies=bodies):
                state = self.state()
                row = state['native_actor_values'][0]
                row['melee_paralysis'][0]['applied'] = True
                row['values'][48] = [scalar]
                row['process_knocked_state'] = knocked
                state['native_actor_ragdolls'] = [dict(actor='target')] * bodies
                with self.assertRaises(ValueError):
                    forward_source_stage(state, 'target')

    def power_source(self):
        return dict(player=dict(reference='player'),
            native_actor_values=[dict(actor='npc', process_action=2, melee_paralysis=[])],
            native_melee_states=[dict(actor='npc', ai_intent=dict(target='player', style='style'),
                reaction=None, strike=dict(id=2, kind=2, animation_group='onehandattackpower',
                    contact_committed=False, power_phase=0, animation_time=.1,
                    sequence_timing=dict(output_time=.1)))],
            physical_actions=dict(next=3, pending=[2]), physical_action_owners=[dict(id=2, actor='npc')],
            native_combat_engagements=[dict(first='npc', second='player')], native_actor_ragdolls=[])

    def test_pending_npc_power_source_requires_real_windup_ownership(self):
        state = self.power_source()
        self.assertIs(pending_npc_power_source(state, 'npc', 'style'), state['native_melee_states'][0]['strike'])
        with self.assertRaises(ValueError):
            pending_npc_power_source(state, 'player', 'style')

    def test_applied_late_foreign_or_partial_npc_power_sources_rejected(self):
        changes = [
            lambda s:s['native_melee_states'][0]['strike'].update(contact_committed=True),
            lambda s:s['native_melee_states'][0]['strike'].update(power_phase=1),
            lambda s:s['native_melee_states'][0]['strike'].update(animation_time=float('nan')),
            lambda s:s['native_melee_states'][0]['strike'].update(kind=0),
            lambda s:s['native_melee_states'][0]['strike'].update(sequence_timing=None),
            lambda s:s['native_melee_states'][0]['ai_intent'].update(target='other'),
            lambda s:s['native_melee_states'][0]['ai_intent'].update(style='other'),
            lambda s:s['native_actor_values'][0].update(process_action=-1),
            lambda s:s['physical_actions'].update(pending=[]),
            lambda s:s['physical_action_owners'][0].update(actor='other'),
            lambda s:s.update(native_combat_engagements=[]),
            lambda s:s['native_actor_ragdolls'].append(dict(actor='npc')),
            lambda s:s['native_actor_values'][0]['melee_paralysis'].append(dict(applied=False)),
        ]
        for change in changes:
            with self.subTest(change=change):
                state = self.power_source(); change(state)
                with self.assertRaises(ValueError):
                    pending_npc_power_source(state, 'npc', 'style')

    def backward_overlap(self):
        state = self.power_source()
        victim = state['native_melee_states'][0]
        victim['strike'].update(id=4, kind=0, animation_group='onehandattackleft',
                                power_phase=None, ordinary_phase=0)
        victim['input'] = dict(input_held=True, require_release=False)
        player = copy.deepcopy(victim)
        player.update(actor='player', ai_intent=None)
        player['strike'].update(id=3, kind=4, animation_group='onehandattackbackpower', power_phase=0)
        state['native_melee_states'].append(player)
        av = copy.deepcopy(state['native_actor_values'][0]); av['actor'] = 'player'
        state['native_actor_values'].append(av)
        state['physical_actions'] = dict(next=5, pending=[3, 4])
        state['physical_action_owners'] = [dict(id=3, actor='player'), dict(id=4, actor='npc')]
        return state

    def test_backward_overlap_requires_two_pending_owners_and_victim_input(self):
        proof = pending_backward_overlap_source(self.backward_overlap(), 'npc', 'style')
        self.assertEqual(proof, dict(stage='pending-backward-and-victim', cause=3,
                                     interrupted=4, victim_input_held=True))

    def test_backward_overlap_rejects_late_foreign_or_incapacitated_sources(self):
        changes = [
            lambda s:s['physical_actions'].update(pending=[3]),
            lambda s:s['physical_action_owners'][1].update(actor='other'),
            lambda s:s['native_melee_states'][0]['strike'].update(contact_committed=True),
            lambda s:s['native_melee_states'][0]['strike'].update(ordinary_phase=1),
            lambda s:s['native_melee_states'][0]['input'].update(input_held=False),
            lambda s:s['native_melee_states'][0]['ai_intent'].update(target='other'),
            lambda s:s['native_melee_states'][1]['strike'].update(power_phase=1),
            lambda s:s['native_actor_values'][0].update(process_knocked_state=2),
            lambda s:s['native_actor_ragdolls'].append(dict(actor='npc')),
        ]
        for change in changes:
            with self.subTest(change=change):
                state = self.backward_overlap(); change(state)
                with self.assertRaises(ValueError):
                    pending_backward_overlap_source(state, 'npc', 'style')

    def backward_interruption(self):
        state = self.backward_overlap()
        state['physical_actions'] = dict(next=5, pending=[])
        state['physical_action_owners'] = []
        state['native_melee_states'] = []
        state['native_actor_values'][0]['process_knocked_state'] = 1
        state['native_getup_playback'] = [dict(actor='npc', physical_hit=dict(cause=3, applied=True, force=85))]
        state['native_actor_ragdolls'] = [dict(actor='npc', bodies=[{} for _ in range(18)])]
        state['native_actor_life'] = [dict(actor='npc', phase=0)]
        state['actor_ai'] = [dict(actor='npc', restrained=True)]
        return state

    def test_applied_backward_interruption_requires_withdrawal_and_real_body(self):
        proof = applied_backward_interruption_source(self.backward_interruption(), 'npc')
        self.assertTrue(proof['victim_contact_withdrawn'])
        self.assertEqual(proof['body_count'], 18)

    def test_applied_backward_interruption_rejects_pending_foreign_and_unapplied_sources(self):
        changes = [
            lambda s:s['physical_actions'].update(pending=[4]),
            lambda s:s['native_getup_playback'][0]['physical_hit'].update(cause=4),
            lambda s:s['native_getup_playback'][0]['physical_hit'].update(applied=False),
            lambda s:s['native_actor_ragdolls'][0]['bodies'].pop(),
            lambda s:s['native_actor_values'][0].update(process_knocked_state=0),
            lambda s:s['native_actor_life'][0].update(phase=2),
            lambda s:s['actor_ai'][0].update(restrained=False),
            lambda s:s['native_melee_states'].append(self.backward_overlap()['native_melee_states'][0]),
        ]
        for change in changes:
            with self.subTest(change=change):
                state = self.backward_interruption(); change(state)
                with self.assertRaises(ValueError):
                    applied_backward_interruption_source(state, 'npc')

    def pending_physical_backward(self):
        state = self.backward_overlap()
        state['physical_actions'] = dict(next=5, pending=[4])
        state['physical_action_owners'] = [dict(id=4, actor='npc')]
        state['native_melee_states'][1]['strike'].update(contact_committed=True, power_phase=1)
        state['native_actor_values'][0]['process_knocked_state'] = 2
        state['native_actor_life'] = [dict(actor='npc', phase=0)]
        state['native_getup_playback'] = [dict(actor='npc', physical_hit=dict(cause=3, applied=False, force=85))]
        return state

    def test_pending_physical_backward_distinguishes_committed_damage_from_body_application(self):
        proof = pending_physical_backward_interruption_source(self.pending_physical_backward(), 'npc')
        self.assertTrue(proof['damage_committed'])
        self.assertFalse(proof['body_applied'])

    def test_pending_physical_backward_rejects_replay_mixed_stages_and_foreign_owners(self):
        changes = [
            lambda s:s['native_melee_states'][1]['strike'].update(contact_committed=False),
            lambda s:s['native_melee_states'][0]['strike'].update(contact_committed=True),
            lambda s:s['physical_action_owners'][0].update(actor='other'),
            lambda s:s['native_getup_playback'][0]['physical_hit'].update(cause=4),
            lambda s:s['native_getup_playback'][0]['physical_hit'].update(applied=True),
            lambda s:s['native_actor_ragdolls'].append(dict(actor='npc', bodies=[{}]*18)),
            lambda s:s['native_actor_life'][0].update(phase=2),
        ]
        for change in changes:
            with self.subTest(change=change):
                state = self.pending_physical_backward(); change(state)
                with self.assertRaises(ValueError):
                    pending_physical_backward_interruption_source(state, 'npc')

    def geometry(self, x, y, distance=120, facing=1, blocked='true', near='false'):
        return (f'M15 course geometry: x={x} y={y} distance={distance} facing={facing} '
                f'blocked100={blocked} blocked125={blocked} nearWall={near}')

    def trace(self):
        return '\n'.join([
            self.geometry(790, 50), self.geometry(790, 92),
            self.geometry(790, 92, near='true'),
            'M15 melee miss committed: actor=dynamic:player:0000000000000001 id=5 fatigue_cost=7.8',
            self.geometry(680, 92, distance=95, blocked='false')])

    def test_reachable_approach(self):
        result = approach_witness(self.trace(), wall_x=785, wall_y=92, close_range=110)
        self.assertEqual(list(result.values()), [1, 2, 3, 5])

    def test_unreachable_or_invalid_approaches(self):
        for thresholds in [dict(wall_x=800, wall_y=92, close_range=110),
                           dict(wall_x=785, wall_y=104, close_range=110),
                           dict(wall_x=785, wall_y=92, close_range=80),
                           dict(wall_x=float('nan'), wall_y=92, close_range=110)]:
            with self.subTest(thresholds=thresholds), self.assertRaises(ValueError):
                approach_witness(self.trace(), **thresholds)
        with self.assertRaises(ValueError):
            approach_witness(self.trace().replace('blocked125=false', 'blocked125=true'),
                             wall_x=785, wall_y=92, close_range=110)
        with self.assertRaises(ValueError):
            approach_witness('\n'.join(reversed(self.trace().splitlines())),
                             wall_x=785, wall_y=92, close_range=110)

    def test_late_target_movement_is_not_an_approach_witness(self):
        trace = self.trace().replace('distance=95', 'distance=120')
        trace += '\nM15 melee action: actor=dynamic:player:0000000000000001 id=6 action=2\n'
        trace += self.geometry(680, 92, distance=70, blocked='false')
        with self.assertRaises(ValueError):
            approach_witness(trace, wall_x=785, wall_y=92, close_range=110)


class CurrentFixtureSchemaTests(unittest.TestCase):
    def test_reviewed_current_schema_preserves_minimum_and_rejects_future_or_stale_targets(self):
        for minimum in (59, 74):
            self.assertTrue(is_current_fixture_schema(80, 80, minimum))
            self.assertTrue(is_current_fixture_schema(81, 81, minimum))
            self.assertTrue(is_current_fixture_schema(82, 82, minimum))
            self.assertTrue(is_current_fixture_schema(83, 83, minimum))
            self.assertTrue(is_current_fixture_schema(84, 84, minimum))
            self.assertTrue(is_current_fixture_schema(85, 85, minimum))
            self.assertTrue(is_current_fixture_schema(86, 86, minimum))
            self.assertTrue(is_current_fixture_schema(87, 87, minimum))
            self.assertTrue(is_current_fixture_schema(88, 88, minimum))
            self.assertTrue(is_current_fixture_schema(89, 89, minimum))
            self.assertTrue(is_current_fixture_schema(90, 90, minimum))
            self.assertTrue(is_current_fixture_schema(91, 91, minimum))
            self.assertTrue(is_current_fixture_schema(92, 92, minimum))
            self.assertTrue(is_current_fixture_schema(93, 93, minimum))
            self.assertTrue(is_current_fixture_schema(94, 94, minimum))
            self.assertTrue(is_current_fixture_schema(95, 95, minimum))
            self.assertTrue(is_current_fixture_schema(97, 97, minimum))
            self.assertTrue(is_current_fixture_schema(98, 98, minimum))
            self.assertTrue(is_current_fixture_schema(99, 99, minimum))
            self.assertTrue(is_current_fixture_schema(100, 100, minimum))
            self.assertTrue(is_current_fixture_schema(101, 101, minimum))
            self.assertTrue(is_current_fixture_schema(102, 102, minimum))
            self.assertTrue(is_current_fixture_schema(103, 103, minimum))
            self.assertTrue(is_current_fixture_schema(104, 104, minimum))
            self.assertTrue(is_current_fixture_schema(105, 105, minimum))
            for version in range(106, 139):
                self.assertTrue(is_current_fixture_schema(version, version, minimum))
            self.assertTrue(is_current_fixture_schema(79, 79, minimum))
            self.assertTrue(is_current_fixture_schema(78, 78, minimum))
            self.assertTrue(is_current_fixture_schema(77, 77, minimum))
            for target, current in ((77, 78), (78, 77), (132, 137), (137, 138), (140, 140), (minimum - 1, minimum - 1),
                                    (True, 1), (78., 78), (78, 78.)):
                self.assertFalse(is_current_fixture_schema(target, current, minimum))
