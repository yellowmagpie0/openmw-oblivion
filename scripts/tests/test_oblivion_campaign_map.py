from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_campaign_map as campaign_map


class MapTest(unittest.TestCase):
    @patch.object(campaign_map.time, 'sleep')
    @patch.object(campaign_map, 'screen')
    @patch.object(campaign_map, 'Text')
    def test_last_row_and_arrival_confirmation(self, reader, screen, sleep):
        screen.return_value.crop.side_effect = lambda box: box
        labels = {(1170, 239, 1245, 258): '— Local', (822, 242, 1142, 259): 'Wildeye Stables'}
        reader.return_value.read.side_effect = lambda box: labels.get(box, '')
        game = Mock()
        game.wait.return_value = {1: 'Wildeye Stables'}
        campaign_map.travel(game, 'Wildeye Stables')
        game.click.assert_any_call(935, 250)
        game.wait.assert_called_with(game.mark.return_value, 'Course player ', 90)

        game.wait.return_value = {1: 'Whitmond Farm'}
        with self.assertRaisesRegex(RuntimeError, 'Wrong destination'):
            campaign_map.travel(game, 'Wildeye Stables')
        self.assertEqual(reader.return_value.delete.call_count, 2)

    @patch.object(campaign_map.time, 'sleep')
    @patch.object(campaign_map, 'screen')
    @patch.object(campaign_map, 'Text')
    def test_offset_penultimate_destination(self, reader, screen, sleep):
        screen.return_value.crop.side_effect = lambda box: box
        labels = {(1170, 239, 1245, 258): 'Local', (822, 224, 1142, 241): 'Weynon Priory'}
        reader.return_value.read.side_effect = lambda box: labels.get(box, '')
        game = Mock()
        game.wait.return_value = {1: 'Weynon Priory'}
        campaign_map.travel(game, 'Weynon Priory')
        game.click.assert_any_call(935, 232)

    @patch.object(campaign_map.time, 'sleep')
    @patch.object(campaign_map, 'screen')
    @patch.object(campaign_map, 'Text')
    def test_skip_other_gate_in_same_city(self, reader, screen, sleep):
        screen.return_value.crop.side_effect = lambda box: box
        labels = {(1170, 239, 1245, 258): 'Local', (822, 68, 1142, 85): 'Cheydinhal - East Gate',
                  (822, 86, 1142, 103): 'Cheydinhal — West Gate'}
        reader.return_value.read.side_effect = lambda box: labels.get(box, '')
        game = Mock()
        game.wait.return_value = {1: 'Cheydinhal - West Gate'}
        campaign_map.travel(game, 'Cheydinhal - West Gate')
        game.click.assert_any_call(935, 94)

    @patch.object(campaign_map.time, 'sleep')
    @patch.object(campaign_map, 'screen')
    @patch.object(campaign_map, 'Text')
    def test_single_word_mode_recovers_a_blank_world_button(self, reader, screen, sleep):
        from PIL import Image
        button = Image.new('RGB', (75, 19))
        screen.return_value.crop.return_value = button
        reader.return_value.read.side_effect = ['', '', 'Warld |', 'Local', 'Kvatch']
        game = Mock()
        game.wait.return_value = {1: 'Kvatch'}
        campaign_map.travel(game, 'Kvatch')
        reader.return_value.read.assert_any_call(button, 8)
        game.click.assert_any_call(1212, 247)

    def test_clipped_district_names_still_identify_one_destination(self):
        places = {
            'Imperial City Elven Gardens District': 'Imperial Citu Elwen Gardens Distt',
            'Imperial City Talos Plaza District': 'Imperial Citu Talos Plaza District',
            'Imperial City, The Arcane University': 'Imperial Citu. The Arcane Univer:',
            'Imperial City Market District': 'Imperial Citu Market District',
            'Imperial City Palace': 'Imperial Citu Palace',
            'Imperial City Prison': 'Imperial Citu Prison',
            'Imperial Prison Sewer': 'Imperial Prison Sewer',
        }
        for target, row in places.items():
            with self.subTest(row=row):
                self.assertEqual([p for p in places if campaign_map.matches_place(p, row)], [target])
                self.assertFalse(campaign_map.matches_place(target, 'Imperial City'))

    def test_map_font_descenders_in_weynon_priory(self):
        for label in ("Weunon Priori", "Weunon Prioru"):
            self.assertTrue(campaign_map.matches_place("Weynon Priory", label))
        self.assertFalse(campaign_map.matches_place("Weynon Priory", "Weanon Priora"))

    def test_noisy_gate_labels_must_favor_the_requested_direction(self):
        east = 'Cheydinhal - East Gate'
        west = 'Cheydinhal - West Gate'
        for label in ('Cheydinhal - Gast Gate', east):
            self.assertTrue(campaign_map.matches_place(east, label))
            self.assertFalse(campaign_map.matches_place(west, label))
        self.assertFalse(campaign_map.matches_place(east, west))
        for target in (east, west):
            self.assertFalse(campaign_map.matches_place(target, 'Cheydinhal - st Gate'))
