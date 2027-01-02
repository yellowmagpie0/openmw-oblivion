from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_campaign_map as campaign_map


class MapTest(unittest.TestCase):
    @patch.object(campaign_map.time, 'sleep')
    def test_browse_world_map_and_confirm_the_requested_destination(self, sleep):
        game = Mock()
        game.wait.side_effect = [
            (None, '10', 'Cheydinhal - East Gate'),
            (None, '11', 'Cheydinhal - West Gate'),
            (None, 'Cheydinhal - West Gate'),
            (None,),
        ]

        campaign_map.travel(game, 'Cheydinhal - West Gate')

        self.assertEqual(game.key.call_args_list, [
            call('F4'), call('Page_Down'), call('Page_Down'), call('Return'),
        ])
        self.assertEqual(game.click.call_args_list, [call(198, 600), call(640, 361)])
        game.wait.assert_called_with(game.mark.return_value, 'Course player ', 90)

    @patch.object(campaign_map.time, 'sleep')
    def test_distinguishes_same_named_markers_and_stops_at_wrap(self, sleep):
        game = Mock()
        game.wait.side_effect = [
            (None, '14', 'Imperial City'),
            (None, '15', 'Imperial City'),
            (None, '14', 'Imperial City'),
        ]

        with self.assertRaisesRegex(RuntimeError, 'Cannot find Weynon Priory'):
            campaign_map.travel(game, 'Weynon Priory')

        self.assertEqual(game.key.call_args_list, [
            call('F4'), call('Page_Down'), call('Page_Down'), call('Page_Down'),
        ])

    @patch.object(campaign_map.time, 'sleep')
    def test_reopens_world_tab_when_first_browse_has_no_receipt(self, sleep):
        game = Mock()
        game.wait.side_effect = [TimeoutError, (None, '21', 'Kvatch'), (None, 'Kvatch'), (None,)]

        campaign_map.travel(game, 'Kvatch')

        self.assertEqual(game.click.call_args_list, [call(198, 600), call(198, 600), call(640, 361)])

    @patch.object(campaign_map.time, 'sleep')
    def test_wrong_arrival_is_rejected(self, sleep):
        game = Mock()
        game.wait.side_effect = [(None, '21', 'Kvatch'), (None, 'Skingrad')]

        with self.assertRaisesRegex(RuntimeError, 'Wrong destination Skingrad'):
            campaign_map.travel(game, 'Kvatch')

    @patch.object(campaign_map.time, 'sleep')
    def test_arrival_returns_to_play_after_the_configured_quest_notice(self, sleep):
        notice = 'setstage quest=content:oblivion.esm:0133bf stage=10'
        for observation in (notice, 'Course player '):
            with self.subTest(observation=observation):
                game = Mock()
                game.since.return_value = ''
                game.wait.side_effect = [(None, '42', 'Weynon Priory'), (None, 'Weynon Priory'),
                                         (observation,), (None,)]
                campaign_map.travel(game, 'Weynon Priory', arrival_notice=notice)
                keys = ['F4', 'Page_Down', 'Return']
                if observation == notice:
                    keys.append('Return')
                    game.wait.assert_called_with(game.mark.return_value, 'Course player ', 90)
                self.assertEqual(game.key.call_args_list, [call(key) for key in keys])
