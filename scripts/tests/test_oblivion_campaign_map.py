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
