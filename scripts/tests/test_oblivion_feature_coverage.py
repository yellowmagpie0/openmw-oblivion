import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_script_coverage as scripts
from oblivion_features import summarize


class ScriptCoverage(unittest.TestCase):
    host = """
    OblivionScriptManager::call(
    if (name == "x") return 0;
    {"pcexpelled", ESM4::FactionFlag::PlayerExpelled},
    throw ObScript::RuntimeError("OBSV100", "unsupported");
    if (name == "y") {}
    """

    def test_scope_and_suffix_dispatch(self):
        dispatch, _ = scripts.handlers(self.host)
        self.assertEqual(set(dispatch), {'x', 'getpcexpelled', 'setpcexpelled'})

    def test_earlier_revision_excluded_and_role_counts_checked(self):
        unit = dict(owner='content:base:000007', plugin='Base', editor_id='', id='original',
                    static_calls=[dict(name='x', line=2, event='OnLoad')])
        replacement = dict(unit, plugin='AddOn', id='override',
                           static_calls=[dict(name='Y', line=3, event='GameMode')])
        roles = [dict(name='x', command_uses=1, condition_uses=0),
                 dict(name='y', command_uses=0, condition_uses=1)]
        report = dict(coverage=roles, units=[unit, replacement])
        rows, missing = scripts.command_rows(report, {('base', 7): 'addon'}, self.host)
        self.assertEqual([r['uses'] for r in rows], [0, 1])
        self.assertEqual(missing, [dict(feature='y', site='override GameMode L3', later_calls='-')])
        roles[1]['condition_uses'] = 2
        with self.assertRaisesRegex(ValueError, 'roles'):
            scripts.command_rows(report, {}, self.host)

    def test_trace_labels_require_chapter_receipts_and_keep_deferred_separate(self):
        import json
        import tempfile
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'journal').mkdir()
            chapter = dict(run='run', chapter='scene', input_sha256='before', sha256='after', difficulty=0)
            (root / 'journal/results.json').write_text(json.dumps(dict(passed=True, chapters=[chapter])))
            folder = root / 'run/scene'
            folder.mkdir(parents=True)
            (folder / 'verified.json').write_text(json.dumps(chapter))
            (folder / 'process.log').write_text('[I] M7 ObScript: activate-script ref=first\n'
                                                 '[I] M7 ObScript: activate-default ref=last\n'
                                                 '[I] M7 ObScript: deferred command=cast unit=one\n'
                                                 '[I] M7 ObScript: dispatch event=onhit\n')
            logs = scripts.campaign_logs(root, ['journal'])
            tables = scripts.command_traces(logs, {'activate', 'cast'})
            self.assertEqual([(t['feature'], t['labels']) for t in tables['traces']], [('activate', 2)])
            self.assertEqual(tables['deferred'][0]['unit'], 'one')
            (folder / 'verified.json').write_text(json.dumps(dict(chapter, sha256='other')))
            with self.assertRaisesRegex(ValueError, 'verification differ'):
                list(scripts.campaign_logs(root, ['journal']))

    def test_unknowns_and_uses_counted_separately(self):
        rows = [dict(uses=uses, implementation='branch', evidence='unknown', priority='P2') for uses in (3, 0)]
        totals = summarize(rows)
        self.assertEqual(totals['evidence'], {'unknown': 2})
        self.assertEqual(totals['evidence_uses'], {'unknown': 3})


class ConditionCoverage(unittest.TestCase):
    def test_separate_quest_sections_and_legacy_conditions(self):
        from oblivion_condition_coverage import conditions
        data = bytes([6]) + bytes(7) + bytes([58, 0, 17, 42]) + bytes(12)
        fields = [dict(name=name, payload=data[:20] if name == 'CTDT' else data)
                  for name in ('CTDA', 'INDX', 'QSDT', 'CTDT', 'QSTA', 'CTDA')]
        self.assertEqual(list(conditions('QUST', fields)), [
            ('QUST-dialogue', 58, 6, 'CTDA'), ('QUST-entry', 58, 6, 'CTDT'), ('QUST-target', 58, 6, 'CTDA')])
        with self.assertRaisesRegex(ValueError, 'unassigned'):
            list(conditions('QUST', [fields[1], fields[0]]))
        with self.assertRaisesRegex(ValueError, 'CTDA'):
            list(conditions('PACK', [dict(name='CTDA', payload=data[:20])]))

    def test_condition_traces_distinguish_zero_value_from_unsupported(self):
        import tempfile
        from oblivion_condition_coverage import dialogue_traces
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / 'sample.log'
            path.write_text('[I] Native dialogue condition: function=72 subject=0 actual=0 status=0\n'
                            '[I] Native dialogue condition: function=41 subject=1 actual=0 status=2\n'
                            '[W] Skipping native dialogue response with unresolved condition: content:base:000001\n')
            tables = dialogue_traces([({'log': 'sample.log'}, path)], {72: 'id', 41: 'clothes'})
            self.assertEqual({r['feature']: r['status'] for r in tables['traces']},
                             {'id': 'value', 'clothes': 'unsupported'})
            self.assertEqual(tables['skipped'][0]['info'], 'content:base:000001')

    def test_numeric_dispatch_alias_and_separate_idle_path(self):
        from oblivion_condition_coverage import dispatch
        native, labels, paths = dispatch()
        self.assertEqual(native[224], ('GetIsPlayerBirthsign', True))
        self.assertIn(224, paths['dialogue'])
        self.assertEqual(labels[197], 'GetPCEnemyofFaction')
        self.assertNotIn(197, paths['dialogue'])
        self.assertIn(36, paths['native-idle'])
        self.assertNotIn(36, paths['dialogue'])


class EventCoverage(unittest.TestCase):
    def test_dispatch_is_per_unit_not_per_declaration_or_other_override(self):
        from collections import Counter
        from oblivion_event_coverage import event_rows
        source = 'begin OnPackageEnd A\nend\nbegin OnPackageDone B\nend\n'
        unit = dict(owner='content:base:000001', plugin='base', id='original',
                    editor_id='Horse', context='object', source=source)
        traces = Counter({('original', 'onpackagedone'): 4, ('replacement', 'onpackagedone'): 2})
        bindings = {}
        rows, _, _ = event_rows([unit, dict(unit, plugin='addon', id='replacement')],
                                {('base', 1): 'addon'}, traces, bindings)
        self.assertEqual((rows[0]['uses'], rows[0]['traced_units'], rows[0]['dispatches']), (2, 1, 2))
        self.assertEqual(bindings['original', 'onpackagedone'], 'superseded')

    def test_filtered_alias_empty_block_and_result_entry(self):
        from oblivion_event_coverage import event_rows
        unit = dict(owner='content:base:000001', plugin='base', id='test', editor_id='', context='object',
                    source='begin OnPackageEnd Test\nend\nbegin OnAlarm Player, 1\nreturn\nend\n')
        rows, empty, missing = event_rows([unit, dict(unit, source='; blank\n'),
                                           dict(unit, context='quest-result', source='return\n')], {})
        by_key = {r['feature']: r for r in rows}
        done = by_key['object/onpackagedone']
        self.assertEqual((done['end_alias'], done['filtered'], done['empty_body']), (1, 1, 1))
        self.assertEqual(by_key['quest-result/__result']['uses'], 1)
        self.assertEqual(empty['object'], 1)
        self.assertEqual([m['args'] for m in missing], [2])


class FieldCoverage(unittest.TestCase):
    def test_skip_of_tail_and_partial_population_are_not_whole_fields(self):
        from oblivion_field_coverage import field_status
        self.assertEqual(field_status('Reference', 1, 16, 1, 4), 'partial')
        self.assertEqual(field_status('Race', 15, 100, 5, 5), 'partial')
        self.assertEqual(field_status('Reference', 2, 8, 2, 8), 'skipped')
        with self.assertRaisesRegex(ValueError, 'more skipped'):
            field_status('Race', 2, 8, 3, 8)

    def test_reviewed_loader_fields_have_consumer_owners(self):
        from oblivion_features import reviews
        from oblivion_field_coverage import OWNERS
        for pair, review in reviews('fields').items():
            self.assertIn(pair.split('/')[0], OWNERS)
            self.assertRegex(review['next'], r'^[B-H]([1-9]|10)$')
        self.assertEqual(reviews('fields')['LVLC/LVLO']['implementation'], 'partial')

    def test_tool_and_runtime_registration_are_independent(self):
        from oblivion_field_coverage import registration
        tool = ('case ESM4::REC_LSCR: readTypedRecord<ESM4::RawRecord>(params, reader);'
                'case ESM4::REC_ANIO: readTypedRecord<ESM4::AnimObject>(params, reader);')
        result = registration({'LSCR', 'ANIO'}, tool, 'Store<ESM4::LoadScreen>')
        self.assertEqual(result['LSCR'], ('RawRecord', 'LoadScreen'))
        self.assertEqual(result['ANIO'], ('AnimObject', '-'))


class MagicCoverage(unittest.TestCase):
    def test_script_attachment_is_not_an_extra_effect(self):
        from oblivion_magic_coverage import parse_effects
        effect = [dict(name='EFID', payload=b'SEFF'), dict(name='EFIT', payload=b'SEFF' + bytes(20)),
                  dict(name='SCIT', payload=bytes(4))]
        self.assertEqual(parse_effects(effect), [
            dict(code='SEFF', delivery='self', area=False, timed=False, scripted=True, script_id=0)])
        self.assertIsNone(parse_effects(effect[:2])[0]['script_id'])
        effect[2]['payload'] = bytes.fromhex('04 0e 00 01') + bytes(12)
        self.assertEqual(parse_effects(effect)[0]['script_id'], 0x01000e04)
        with self.assertRaisesRegex(ValueError, 'missing EFIT'):
            parse_effects(effect[:1])
        with self.assertRaisesRegex(ValueError, 'mismatch'):
            parse_effects(effect[1:])

    def test_script_link_requires_a_winning_script(self):
        from oblivion_magic_coverage import script_binding
        scripts = {'content:base.esm:000001'}
        definitions = {'base.esm': {1: 'SCPT', 2: 'LAND', 3: 'SCPT'}}
        for key, status in enumerate(('record', 'wrong-type-LAND', 'deleted', 'unresolved'), 1):
            self.assertEqual(script_binding(f'content:base.esm:{key:06x}', scripts, definitions), status)

    def test_charged_melee_is_narrower_than_effect_recognition(self):
        from oblivion_magic_coverage import melee_candidate
        self.assertTrue(melee_candidate(['SEFF', 'ABHE', 'FIDG'], False))
        self.assertTrue(melee_candidate(['SLNC', 'ABSK'], False))
        self.assertTrue(melee_candidate(['STRP', 'DGHE'], True))
        self.assertFalse(melee_candidate(['PARA', 'DRHE'], False))
        self.assertFalse(melee_candidate(['SEFF', 'DIAR'], False))


class PackageCoverage(unittest.TestCase):
    def test_selection_is_not_completion_or_evidence_for_a_later_override(self):
        import json
        from oblivion_ai_coverage import package_traces
        key = 'content:oblivion.esm:0693fc'
        packs = {key: dict(plugin='Addon.esp', package_type='CastMagic', package_type_raw=11)}
        event = dict(event='selection', package=key, actor='caster', tier=1, reason='source=1 type=11')
        rows, counts = package_traces(map(json.dumps, [
            dict(event, package='null'), event, event,
            dict(event, event='phase', reason='effect-action-deferred-to-m16')]), packs)
        self.assertEqual(counts['null_selections'], 1)
        self.assertEqual(counts['winning']['packages'], 0)
        self.assertEqual(counts['overridden']['packages'], 1)
        self.assertEqual(rows[0]['low'], 2)
        self.assertEqual(rows[0]['boundary_line'], 4)
        self.assertEqual(rows[0]['complete'], 0)
        with self.assertRaisesRegex(ValueError, 'selection type'):
            package_traces([json.dumps(dict(event, reason='type=4'))], packs)

    def test_script_sites_keep_repeated_uses_and_reject_unresolved_arguments(self):
        from oblivion_ai_coverage import script_packages
        unit = dict(source='a.AddScriptPackage walk\r\nb.addscriptpackage WALK ; home', id='unit', editor_id='',
                    static_calls=[dict(name='addscriptpackage', event='GameMode', line=i) for i in (1, 2)])
        self.assertEqual(list(script_packages(unit)), [('walk', 'unit GameMode L1'), ('walk', 'unit GameMode L2')])
        with self.assertRaisesRegex(ValueError, 'unresolved'):
            list(script_packages(dict(unit, source='; addscriptpackage walk')))

    def test_query_positions_include_terminal_and_unmapped(self):
        from oblivion_ai_coverage import QUERIES, procedure_rows
        from collections import Counter
        source = QUERIES.read_text()
        rows = list(procedure_rows(source, Counter({0: 3, 4: 2})))
        self.assertEqual(rows[44]['positions'], 40)
        self.assertEqual(rows[44]['candidate_packs'], 5)
        self.assertEqual(rows[11]['positions'], 0)
        self.assertEqual(rows[4]['candidate_packs'], 2)
        with self.assertRaisesRegex(ValueError, 'invalid native'):
            list(procedure_rows(source.replace('{{0, 44}', '{{0, 45}'), Counter()))


class CreatureCoverage(unittest.TestCase):
    def test_contact_exposure_counts_each_reachable_leaf_once(self):
        from oblivion_creature_coverage import contact_exposure
        start = dict(key='ref', cell='cell', location='name', base='root', editor='list',
                     type='LVLC', disabled='False', parent='False', limits='unsupported-child')
        lists = {'root': {'child', 'bad'}, 'child': {'bad', 'safe', 'root'}}
        rows = list(contact_exposure([start, dict(start, base='safe')], lists, {'bad'}))
        self.assertEqual(len(rows), 1)
        self.assertEqual((rows[0]['leaves'], rows[0]['rejected'], rows[0]['next']), (2, 1, 'F8'))

    def test_animation_alias_playback_cannot_identify_a_file(self):
        import tempfile
        from oblivion_creature_coverage import animation_traces
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / 'process.log'
            log.write_text('[I] M11 animation loaded: ref=x group=death1 source=stagger.kf controllers=3 skipped_tracks=2\n'
                           '[I] M11 animation playing: ref=x group=Death1 start=0 stop=1 bound_controllers=3\n')
            logs = [(dict(journal='journal', chapter='chapter'), log)]
            tables, stats = animation_traces(logs, {'stagger.kf'})
            self.assertEqual(stats['with_skips'], 1)
            self.assertEqual(stats['bound_stems'], 1)
            self.assertEqual(tables['traces'][1]['path'], '-')
            self.assertEqual(tables['traces'][1]['requested'], 'death1')
            with self.assertRaisesRegex(ValueError, 'unknown KF'):
                animation_traces(logs, set())

    def test_nested_variant_and_death_fallback(self):
        from oblivion_creature_coverage import catalog, death_clip
        groups = catalog(['root/specialanims/attack.kf', 'root/attack.kf', 'root/stagger.kf'])
        self.assertEqual(groups['attack'], 'root/attack.kf')
        self.assertEqual(death_clip(groups), 'stagger')
        self.assertEqual(death_clip(dict(groups, deathidle='idle', death='native')), 'death')
        self.assertEqual(death_clip({}), '-')

    def test_sound_inheritance_and_cycle(self):
        from oblivion_creature_coverage import weapon_sound
        data = dict(parent=dict(flags=256, sounds=[dict(type=9)], sound_base='null'),
                    child=dict(flags=0, sounds=[], sound_base='parent'))
        self.assertEqual(weapon_sound('child', data), 'weapon')
        data['child']['sound_base'] = 'child'
        self.assertEqual(weapon_sound('child', data), 'unresolved')


class ActivationCoverage(unittest.TestCase):
    def test_stale_command_owner_rejected_after_implementation(self):
        import tempfile
        key = 'content:base.esm:000002'
        unit = dict(owner=key, editor_id='Opponent', plugin='Base.esm', static_calls=[dict(name='resethealth')])
        with tempfile.TemporaryDirectory() as temp:
            table = Path(temp) / 'routes.tsv'
            table.write_text(f'key\teditor\tnext\treason\n{key}\tOpponent\tB1\tforfeit\n')
            self.assertEqual(scripts.site_owners(dict(units=[unit]), {}, {}, table), {key: 'B1'})
            with self.assertRaisesRegex(ValueError, 'stale'):
                scripts.site_owners(dict(units=[unit]), {}, {'resethealth'}, table)

    def test_exterior_placement_uses_floor_for_negative_coordinates(self):
        from oblivion_activation_coverage import reference_grid
        import struct
        self.assertEqual(reference_grid([dict(name='DATA', payload=struct.pack('<ff', -0.5, 8192))]), '-1,2')

    def test_stock_keeps_short_item_entries_and_reports_wrong_leaf_types(self):
        from oblivion_activation_coverage import stock_sources
        from types import SimpleNamespace
        root, child, light = ('content:base.esm:%06x' % i for i in range(1, 4))
        records = [
            ('CONT', root, 'base.esm', None, [dict(name='CNTO', payload=bytes([2]) + bytes(7))]),
            ('LVLI', child, 'base.esm', None, [dict(name='LVLO', payload=bytes(4) + bytes([n]) + bytes(3))
                                              for n in (2, 3)])]
        official = SimpleNamespace(records=lambda tags: records, masters={'base.esm': []})
        cont, item = stock_sources(official, {root: dict(type='CONT', placed=3, variant='respawn'),
                                              light: dict(type='LIGH', variant='fixed')})
        self.assertEqual(cont['list_links'], 1)
        self.assertFalse(cont['cycle'])
        self.assertTrue(item['cycle'])
        self.assertEqual(item['unmatched'], light)
        self.assertEqual(item['short'], 2)

    def test_defaults_and_marker_precedence(self):
        from oblivion_activation_coverage import variant
        self.assertEqual(variant('ACTI', [], {'ontrigger', 'onactivate'}), 'activate')
        self.assertEqual(variant('ACTI', [dict(name='FULL', payload=b'Test')], set()), 'named-default')
        self.assertEqual(variant('FURN', [dict(name='MNAM', payload=(3 << 30).to_bytes(4, 'little'))], set()), 'bed')
        self.assertEqual(variant('FURN', [dict(name='MNAM', payload=bytes(4))], set()), 'null')
        self.assertEqual(variant('LIGH', [dict(name='DATA', payload=bytes(12) + b'\2\0\0\0')], set()), 'carry')

    def test_rejection_and_nesting_diagnostics(self):
        from oblivion_activation_coverage import list_limits, rejected_levels
        self.assertEqual(rejected_levels('YNNYYC'), '5 10 50')
        with self.assertRaisesRegex(ValueError, 'results'):
            rejected_levels('YYY')
        root = dict(level_mask='NNNNNN', multiple=0, nested='deer', template='null')
        deer = dict(root, nested='-', multiple=2, script='null')
        self.assertEqual(list_limits(root, {'deer': deer}), 'unsupported-child')
        self.assertEqual(list_limits(deer, {}), 'entry-count')
        child = dict(deer, template='actor', level_mask='YYYYYY')
        self.assertEqual(list_limits(root, {'deer': child}), 'nested-template')

    def test_short_list_entry_is_retained_as_discarded(self):
        from oblivion_activation_coverage import list_choices
        fields = [dict(name='LVLO', payload=bytes(n)) for n in (8, 12)]
        self.assertEqual(list_choices(fields), ([bytes(12)], 1))
        with self.assertRaisesRegex(ValueError, 'LVLC'):
            list_choices([dict(name='LVLO', payload=bytes(10))])


class MenuCoverage(unittest.TestCase):
    def test_capture_labels_and_reduced_sources_remain_distinct(self):
        from oblivion_menu_coverage import capture_inventory, visual_reference
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as folder:
            root = Path(folder)
            rows = list(capture_inventory(root, {
                root / 'replay1705/wide/new/menu.png': 'keyboard',
                root / 'dlc1705/wide/new/menu.png': 'controller',
                root / 'dlc1705/wide/continue/menu.png': 'keyboard'}))
            self.assertEqual([r['visits'] for r in rows], [1, 2])
            entry = dict(reference='absent.png', retained_reference='pair.jpg')
            with self.assertRaisesRegex(ValueError, 'missing PC'):
                visual_reference(root, entry)
            (root / 'pair.jpg').write_bytes(b'fixture')
            self.assertEqual(visual_reference(root, entry)[:2], ('retained', 'pair.jpg'))
            self.assertEqual(visual_reference(root, dict(reference=None)), ('none', '-', '-'))

    def test_devices_only_since_previous_capture(self):
        from oblivion_menu_coverage import action_counts
        from pathlib import Path
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as name:
            folder = Path(name)
            actions = []
            for device in ('gamepad_button', 'key', 'sleep'):
                path = folder / (device + '.png')
                path.touch()
                actions.extend([dict(type=device, passed=True), dict(type='screenshot', passed=True,
                                image_inspection=dict(passed=True, path=str(path)))])
            visit = dict(actions=actions, passed=True, actions_complete=True)
            counts, captures = action_counts(visit, folder)
            self.assertEqual(counts['screenshot'], 3)
            self.assertEqual(list(captures.values()), ['controller', 'keyboard', 'none'])
            path.unlink()
            with self.assertRaisesRegex(ValueError, 'unverified screenshot'):
                action_counts(visit, folder)


class MediaCoverage(unittest.TestCase):
    def test_decoder_open_and_lip_validation_are_separate_from_winning_info(self):
        from oblivion_media_coverage import voice_traces
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as folder:
            log = Path(folder) / 'openmw.log'
            path = 'sound/voice/oblivion.esm/wood elf/f/line_00000002_1.mp3'
            lip = path[:-4] + '.lip'
            log.write_text('[I] Loading content file Oblivion.esm\n[I] M10 native voice index: infos=1\n'
                           f'[I] M10 voice playback: {path}\n[I] M10 voice playback: {path}\n'
                           f'[I] M11 lip companion: ref=x voice={path} lip={lip} duration_ticks=5\n')
            key = 'content:oblivion.esm:000002'
            logs = [(dict(journal='base', chapter='new'), log)]
            info = {key: dict(plugin='Addon.esp', subject_match='unknown')}
            counts, tables = voice_traces(logs, {path, lip}, info)
            self.assertEqual((counts['opens'], counts['files'], counts['headers']), (2, 1, 1))
            self.assertEqual(counts['superseded'], 2)
            self.assertEqual(tables['playback'][0]['folder'], 'wood elf/f')
            with self.assertRaisesRegex(ValueError, 'companion absent'):
                voice_traces(logs, {path}, info)

    def test_icon_search_avoids_world_textures_and_keeps_reduced_images(self):
        from oblivion_media_coverage import lookup
        files = {'textures/mace.dds', 'textures/menus80/icons/mace.dds'}
        self.assertEqual(lookup('WEAP', 'ICON', 'Icons/Mace.tga', files, []),
                         ('alternative', 'textures/menus80/icons/mace.dds', 1))
        self.assertEqual(lookup('WEAP', 'ICON', 'Mace.dds', {'textures/mace.dds'}, [])[0], 'absent')
        self.assertEqual(lookup('IDLE', 'MODL', 'IdleAnims', files, [])[0], 'group')
        self.assertEqual(lookup('EFSH', 'ICON', '', files, [])[0], 'empty')

    def test_conditional_speakers_exclude_or_and_target(self):
        import struct
        from oblivion_media_coverage import direct_subject
        def check(flags, actor):
            return dict(name='CTDA', payload=struct.pack('<B3xfIIII', flags, 1., 72, actor, 0, 0))
        self.assertEqual(direct_subject([check(0, 12)]), 12)
        self.assertEqual(direct_subject([check(1, 10), check(0, 12)]), 0)
        self.assertEqual(direct_subject([check(2, 12)]), 0)
        self.assertEqual(direct_subject([check(0, 10), check(0, 12)]), 0)

    def test_voice_folder_chain_and_unrelated_full_sequences(self):
        from oblivion_media_coverage import voice_folder, voice_index, voice_rows
        races = {'a': ('first', ['a', 'b']), 'b': ('second', ['null', 'null'])}
        self.assertEqual(voice_folder(('a', 0), races), '')
        self.assertEqual(voice_folder(('a', 1), races), 'second/f')
        audio = [f'sound/voice/base/{race}/f/p_00000001_{n}.mp3'
                 for race, n in [('first', 1), ('first', 2), ('second', 1), ('second', 12)]]
        index, other = voice_index(audio + ['sound/voice/base/other.mp3'])
        self.assertEqual(len(other), 1)
        info = {'content:base:000001': ('base', 'q', 'speaker', [2, 1])}
        row, = voice_rows(info, {'speaker': ('a', 1)}, races, index, set())
        self.assertEqual((row['any_folder'], row['subject_match']), ('complete', 'gap'))
