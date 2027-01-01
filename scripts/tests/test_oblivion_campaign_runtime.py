import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_campaign_runtime as runtime


class SelectionTest(unittest.TestCase):
    @patch.object(runtime.time, 'sleep')
    def test_wait_uses_one_hour_key_increments_and_checks_elapsed_time(self, sleep):
        for hours in (1, 8, 21, 24):
            with self.subTest(hours=hours):
                game = Mock()
                game.wait.return_value = (None, '0')
                runtime.Game.rest(game, hours)
                if hours == 1:
                    game.x.assert_not_called()
                else:
                    game.x.assert_called_once_with('key', '--repeat', hours - 1, '--delay', 120, 'Up')
                self.assertEqual(game.key.call_args_list, [call('t'), call('Return')])
                game.click.assert_not_called()
                game.wait.assert_called_with(game.mark.return_value, rf'completed={hours} total={hours}\b', 150)

    def test_death_between_actions_is_not_hidden_by_the_next_log_mark(self):
        process = Mock()
        process.poll.return_value = None
        game = runtime.Game(self.out, process)
        game.log.write_text('arrived\nnative death call')
        game.wait(0, 'arrived')
        with game.log.open('a') as log:
            log.write('back: id=208 actor=dynamic:player:0001 killer=other\n')
        with self.assertRaisesRegex(runtime.RetryableAction, 'native death callback'):
            game.wait(game.mark(), 'saved', 1)

    def test_previous_success_does_not_satisfy_a_new_action(self):
        process = Mock()
        process.poll.return_value = None
        game = runtime.Game(self.out, process)
        game.log.write_text('é arrived 1\n')
        pos = game.mark()
        with game.log.open('a') as log:
            log.write('arrived 2\n')
        self.assertEqual(game.wait(pos, r'arrived (\d)', 1)[1], '2')

    def test_save_reports_an_engine_failure_even_when_the_menu_acknowledges_the_request(self):
        process = Mock()
        process.poll.return_value = None
        game = runtime.Game(self.out, process)
        game.log.touch()
        (self.out / 'observer').mkdir()
        write = runtime.write

        def respond(path, value):
            write(path, value)
            if value:
                game.log.write_text('Failed to save game: unidentified standing reference\nCourse saved Tournament\n')

        with patch.object(runtime, 'write', side_effect=respond):
            with self.assertRaisesRegex(RuntimeError, 'unidentified standing reference'):
                game.save('Tournament')
        self.assertEqual((self.out / 'observer/save.txt').read_text().strip(), '')

    def test_companion_death_stops_the_action_before_the_defeat_dialog_times_out(self):
        process = Mock()
        process.poll.return_value = None
        game = runtime.Game(self.out, process)
        martin = runtime.FORM + '01e745'
        game.protected_actor = martin
        game.log.write_text(f'native death callback: id=1 actor=other killer={martin} handled=true\narrived')
        self.assertTrue(game.wait(0, 'arrived', 1))
        game.log.write_text(f'native death callback: id=2 actor={martin} killer=other handled=true\narrived')
        with self.assertRaisesRegex(runtime.RetryableAction, 'Lost companion'):
            game.wait(0, 'arrived', 1)
        game.protected_actor = None
        self.assertTrue(game.wait(0, 'arrived', 1))

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = Path(folder.name)
        self.source = self.out / 'start'
        self.source.write_text('beginning')
        self.calls = []

    def attempt(self, directory, seed, chapter):
        directory.mkdir()
        self.calls.append((chapter, seed.read_text()))
        if chapter == 'second' and len(self.calls) == 2:
            (directory / 'partial').write_text('never resume here')
            raise runtime.RetryableAction('blocked door')
        result = directory / 'checkpoint'
        result.write_text(chapter)
        info = dict(sha256=runtime.digest(result), input_sha256=runtime.digest(seed))
        (directory / 'verified.json').write_text(json.dumps(info))
        return result

    def run_pair(self, attempt, retries=1, rewinds=0):
        runtime.run_selection(self.out, self.source, {'first': ['A'], 'second': ['B']},
                              attempt, retries, 'Main quest', rewinds=rewinds)

    def test_counter_only_interrupts_for_target_hitting_the_player(self):
        for actor in ('098209', '09820a'):
            game = Mock()
            hit = f'melee hit committed: actor={runtime.FORM}{actor} id=3 victim=dynamic:player'
            death = f'actor={runtime.FORM}098209 killer=dynamic:player'
            game.since.side_effect = ['', hit, death]
            runtime.Game.kill(game, '098209', 58, counter=True)
            first = game.move.call_args_list[0]
            self.assertEqual(bool(first.kwargs['interrupt'].search(hit)), actor == '098209')
            self.assertEqual(game.move.call_count, 2 if actor == '098209' else 1)
            game.x.assert_called_once()

    def test_only_requested_chapters_enable_subtitles_in_private_profile(self):
        chapters = {'first': (None, ['A']), 'second': (None, ['B'])}
        settings = self.out / 'config/settings.cfg'
        settings.parent.mkdir()
        for chapter in chapters:
            settings.write_text('[Game]\ndifficulty = 0\n')
            argv = ['play', '--output', str(self.out), '--inside', '--through', chapter]
            with patch.object(sys, 'argv', argv), patch.object(runtime, 'play') as play:
                runtime.run_course(__file__, 'Test', 'main', 'Main quest', chapters, Mock(),
                                   self.source, 0, subtitle_chapters=('second',))
                play.assert_called_once()
            self.assertIn('difficulty = 0', settings.read_text())
            self.assertEqual('[GUI]\nsubtitles = true' in settings.read_text(), chapter == 'second')

    def test_compressed_snapshots_preserve_event_hashes_and_state_checks(self):
        save = self.out / 'userdata/end.omwsave'
        save.parent.mkdir()
        save.write_bytes(b'end')
        events = []
        for tick, path in enumerate([self.source, save], 1):
            live = self.out / f'live-1-{tick}.json'
            live.write_text(json.dumps({'tick': tick}))
            events.append(dict(event='load-complete' if tick == 1 else 'save-complete', result='committed',
                               pid=10, tick=tick, save=str(path), save_sha256=runtime.digest(path),
                               live=live.name, live_sha256=runtime.digest(live)))
        (self.out / 'events.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in events))
        with patch('verify_noon_inscription.load_save', return_value={'tick': 2}) as load:
            def verify():
                return list(runtime.verified_states(self.out, self.source, ['end']))

            states = verify()
            runtime.compress_snapshots(self.out)
            self.assertFalse(live.exists())
            self.assertEqual(verify(), states)
            load.return_value = {}
            with self.assertRaisesRegex(ValueError, 'runtime states disagree'):
                verify()
            live.with_suffix('.json.gz').write_bytes(gzip.compress(b'{}'))
            with self.assertRaisesRegex(ValueError, 'Evidence hash mismatch'):
                verify()

    def test_compression_never_overwrites_an_archive_or_removes_unrelated_files(self):
        original = self.out / 'live-1-9.json'
        original.write_bytes(b'original')
        other = self.out / 'live-notes.json'
        other.write_bytes(b'notes')
        runtime.compress_snapshots(self.out)
        self.assertEqual(other.read_bytes(), b'notes')
        original.write_bytes(b'new')
        with self.assertRaises(FileExistsError):
            runtime.compress_snapshots(self.out)
        self.assertEqual(original.read_bytes(), b'new')
        self.assertEqual(gzip.decompress(original.with_suffix('.json.gz').read_bytes()), b'original')

    def test_compress_only_verified_chapters_when_requested(self):
        chapters = {'first': (None, ['A'])}
        for index, (env, flags, expected) in enumerate([('0', [], False), ('1', [], True),
                                                        ('0', ['--compress-live'], True)]):
            out = self.out / str(index)
            with patch.object(sys, 'argv', ['play', '--output', str(out), *flags]), patch.dict(
                    runtime.os.environ, OPENMW_CAMPAIGN_COMPRESS_LIVE=env), patch.object(
                    runtime, 'run_selection') as select, patch.object(runtime, 'run_chapter') as run, patch.object(
                    runtime, 'compress_snapshots') as compress:
                runtime.run_course(__file__, 'Test', 'main', 'Main quest', chapters, Mock(), self.source, 0)
                attempt = select.call_args.args[3]
                run.side_effect = [ValueError('bad save'), self.source]
                with self.assertRaisesRegex(ValueError, 'bad save'):
                    attempt(out / 'first', self.source, 'first')
                compress.assert_not_called()
                self.assertEqual(attempt(out / 'first', self.source, 'first'), self.source)
                self.assertEqual(compress.called, expected)

    def test_explicit_timeout_overrides_both_chapter_and_default_limits(self):
        chapters = {'training': (None, ['A']), 'sleep': (None, ['B'])}
        for extra, expected in [([], [4500, 1800]), (['--chapter-timeout', '60'], [60, 60])]:
            out = self.out / str(expected[0])
            with patch.object(sys, 'argv', ['play', '--output', str(out), *extra]), patch.object(
                    runtime, 'run_selection') as select, patch.object(runtime, 'run_chapter') as run:
                runtime.run_course(__file__, 'Test', 'main', 'Main quest', chapters, Mock(),
                                   self.source, 0, timeout_overrides={'training': 4500})
                attempt = select.call_args.args[3]
                for chapter in chapters:
                    attempt(out / chapter, self.source, chapter)
                self.assertEqual([c.args[-1] for c in run.call_args_list], expected)

    @patch('oblivion_campaign_report.publish')
    def test_retry_uses_only_last_verified_save(self, publish):
        self.run_pair(self.attempt)
        self.assertEqual(self.calls, [('first', 'beginning'), ('second', 'first'), ('second', 'first')])
        self.assertTrue((self.out / 'failed/second/1/partial').exists())
        progress = json.loads((self.out / 'progress.json').read_text())
        self.assertTrue(progress['passed'])
        self.assertEqual(progress['completed'], ['first', 'second'])
        self.assertEqual(publish.call_args.kwargs['failures'][0]['reason'], 'blocked door')

    @patch('oblivion_campaign_report.publish')
    def test_rewind_replays_prior_chapter_and_keeps_original_evidence(self, publish):
        def attempt(directory, seed, chapter):
            result = self.attempt(directory, seed, chapter)
            if len(self.calls) == 3:
                result.write_text('replacement')
                info = dict(input_sha256=runtime.digest(seed), sha256=runtime.digest(result))
                (directory / 'verified.json').write_text(json.dumps(info))
            return result

        self.run_pair(attempt, retries=0, rewinds=1)
        self.assertEqual(self.calls, [('first', 'beginning'), ('second', 'first'),
                                      ('first', 'beginning'), ('second', 'replacement')])
        failure, = publish.call_args.kwargs['failures']
        self.assertEqual(failure['replay'], 'first')
        old = self.out / failure['superseded'] / 'checkpoint'
        self.assertEqual(old.read_text(), 'first')
        self.assertEqual(runtime.digest(old), failure['input_sha256'])
        progress = json.loads((self.out / 'progress.json').read_text())
        self.assertEqual(progress['completed'], ['first', 'second'])
        self.assertEqual(progress['attempt'], 2)

    def test_rewind_budget_is_shared_across_chapters(self):
        failed = set()

        def blocked(directory, seed, chapter):
            if chapter != 'first' and chapter not in failed:
                failed.add(chapter)
                directory.mkdir()
                raise runtime.RetryableAction(chapter)
            return self.attempt(directory, seed, chapter)

        with self.assertRaisesRegex(runtime.RetryableAction, 'third'):
            runtime.run_selection(self.out, self.source, dict(first=[], second=[], third=[]),
                                  blocked, 0, 'Main quest', rewinds=1)
        result = json.loads((self.out / 'results.json').read_text())
        self.assertEqual(result['completed'], ['first', 'second'])
        self.assertEqual([f.get('replay') for f in result['failures']], ['first', None])

    def test_persistent_stall_only_rewinds_once_and_keeps_all_attempts(self):
        def blocked(directory, seed, chapter):
            if chapter == 'first':
                return self.attempt(directory, seed, chapter)
            directory.mkdir()
            raise runtime.RetryableAction('blocked')

        with self.assertRaisesRegex(runtime.RetryableAction, 'blocked'):
            self.run_pair(blocked, retries=1, rewinds=3)
        result = json.loads((self.out / 'results.json').read_text())
        self.assertEqual(len(self.calls), 2)
        self.assertEqual([f['attempt'] for f in result['failures']], [1, 2, 3, 4])
        self.assertTrue(all((self.out / f['evidence']).is_dir() for f in result['failures']))
        self.assertEqual(result['completed'], ['first'])

    def test_rewind_never_crosses_start(self):
        def blocked(directory, seed, chapter):
            directory.mkdir()
            raise runtime.RetryableAction('no prior chapter')

        with self.assertRaisesRegex(runtime.RetryableAction, 'no prior chapter'):
            self.run_pair(blocked, retries=0, rewinds=1)
        self.assertEqual(json.loads((self.out / 'results.json').read_text())['completed'], [])

    def test_rewind_rejects_a_changed_checkpoint(self):
        def corrupt(directory, seed, chapter):
            if chapter == 'first':
                return self.attempt(directory, seed, chapter)
            directory.mkdir()
            seed.write_text('changed')
            raise runtime.RetryableAction('blocked')

        with self.assertRaisesRegex(ValueError, 'Input changed'):
            self.run_pair(corrupt, retries=0, rewinds=1)
        self.assertEqual(len(self.calls), 1)

    def test_semantic_failure_after_verified_chapter_never_rewinds(self):
        def invalid(directory, seed, chapter):
            if chapter == 'first':
                return self.attempt(directory, seed, chapter)
            raise ValueError('invalid save')

        with self.assertRaisesRegex(ValueError, 'invalid save'):
            self.run_pair(invalid, retries=2, rewinds=2)
        self.assertEqual(len(self.calls), 1)

    def test_exhaustion_records_failure(self):
        with self.assertRaises(runtime.RetryableAction):
            self.run_pair(self.attempt, 0)
        result = json.loads((self.out / 'results.json').read_text())
        self.assertFalse(result['passed'])
        self.assertEqual(result['completed'], ['first'])
        self.assertTrue((self.out / result['failures'][0]['evidence'] / 'partial').exists())

    def test_semantic_failure_is_final(self):
        action = Mock(side_effect=ValueError('missing amulet'))
        with self.assertRaisesRegex(ValueError, 'missing amulet'):
            self.run_pair(action, 2)
        action.assert_called_once()
        self.assertEqual(json.loads((self.out / 'results.json').read_text())['status'], 'failed')

    def test_tampered_seed_cannot_be_retried(self):
        def corrupt(directory, seed, chapter):
            directory.mkdir()
            seed.write_text('changed')
            raise runtime.RetryableAction('blocked door')

        with self.assertRaisesRegex(ValueError, 'Input changed'):
            self.run_pair(corrupt)

    def test_time_limit_kills_private_session(self):
        process = Mock(pid=123)
        process.wait.side_effect = runtime.subprocess.TimeoutExpired('gamescope', 5)
        with patch.object(runtime, 'setup'), patch.object(runtime.subprocess, 'Popen') as start, \
                patch.object(runtime.os, 'killpg') as stop:
            start.return_value.__enter__.return_value = process
            with self.assertRaises(runtime.subprocess.TimeoutExpired):
                runtime.run_chapter(self.out / 'chapter', self.source, self.out, self.out,
                                    'first', __file__, ['A'], Mock(), 0, 5)
            self.assertTrue(start.call_args.kwargs['start_new_session'])
            stop.assert_called_once_with(123, runtime.signal.SIGKILL)

    def test_capture_timeout_preserves_original_error_and_retry_policy(self):
        (self.out / 'observer').mkdir()
        for error, code, retry in [(TimeoutError('approach'), 0, True),
                                   (TimeoutError('approach'), -11, False),
                                   (ValueError('verification'), 0, False)]:
            with self.subTest(error=error, code=code), patch.object(runtime.subprocess, 'Popen') as start, \
                    patch.object(runtime.Game, 'shot', side_effect=runtime.subprocess.TimeoutExpired('import', 15)), \
                    patch.object(runtime.traceback, 'print_exc') as report:
                start.return_value.poll.return_value = None
                start.return_value.returncode = code
                with self.assertRaises(type(error)) as caught:
                    runtime.play(self.out, self.source, self.out, Mock(side_effect=error), 'main')
                self.assertIs(caught.exception, error)
                self.assertEqual(report.call_count, 2)
                marker = self.out / 'retryable.txt'
                self.assertEqual(marker.exists(), retry)
                if retry:
                    self.assertEqual(marker.read_text().strip(), 'approach')
                    marker.unlink()

    def test_modal_shutdown_preserves_retry_but_crash_does_not(self):
        (self.out / 'observer').mkdir()
        for code, retry in ((-9, True), (-11, False), (1, False)):
            with self.subTest(code=code), patch.object(runtime.subprocess, 'Popen') as start, \
                    patch.object(runtime.Game, 'shot'):
                process = start.return_value
                process.poll.return_value = None
                process.returncode = code
                if code < 0:
                    process.wait.side_effect = [runtime.subprocess.TimeoutExpired('openmw', 15), code]
                action = Mock(side_effect=runtime.RetryableAction('death'))
                with patch.object(runtime.traceback, 'print_exc'), self.assertRaises(runtime.RetryableAction):
                    runtime.play(self.out, self.source, self.out, action, 'main')
                self.assertEqual((self.out / 'retryable.txt').exists(), retry)
