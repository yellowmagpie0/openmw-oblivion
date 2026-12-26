from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_ui_regression as ui


class OblivionUiReplayTest(unittest.TestCase):
    def test_each_run_requires_text_measurements_and_rejects_clipped_labels(self):
        for run, extra in ((ui.build_scenario("wide", False), "questaddedmenu"),
                           (ui.build_scenario("standard", True), "mainmenu"),
                           (ui.build_focus_scenario("scaled"), "magicpopupmenu")):
            self.assertEqual(run["environment"]["OPENMW_OBLIVION_UI_AUDIT"], "1")
            self.assertIn("TES4 UI text overflow", run["forbidden_log"])
            required = " ".join(run["expected_log"])
            for menu in ("statsmenu", "inventorymenu", "magicmenu", "mapmenu", extra):
                self.assertIn("TES4 UI text check: menu=" + menu + " labels=", required)

    def test_focused_close_visits_every_tab_and_exits_while_hovering(self):
        for profile in ui.PROFILES:
            run = ui.build_focus_scenario(profile)
            self.assertTrue(run["terminate_after_actions"])
            self.assertEqual(run["expected_exit"], 0)
            self.assertIn("Quitting peacefully", run["expected_log"])
            self.assertIn("--load-savegame={save}", run["command"])
            actions = run["actions"]
            captures = [a["name"] for a in actions if a["type"] == "screenshot"]
            self.assertEqual(captures[:-6], [
                f"{page}-{tab}.png" for page in ("stats", "inventory", "map", "magic")
                for tab in range(1, 6)])
            self.assertEqual(captures[-6:], [
                "all-spells.png", "last-spell.png", "previous-spell.png",
                "small-window.png", "restored-window.png", "hover-exit.png"])
            resizes = [a["command"] for a in actions if a["type"] == "command"]
            self.assertEqual([r[-5:-3] for r in resizes], [
                [str(run["width"] // scale), str(run["height"] // scale)] for scale in (2, 1)])
            self.assertEqual(actions[-3]["type"], "mouse_move_absolute")
            self.assertTrue(0 <= actions[-3]["x"] < run["width"])
            self.assertTrue(0 <= actions[-3]["y"] < run["height"])

    def test_launch_and_continue_use_real_title_actions_and_a_private_user_directory(self):
        for profile, (width, height, scale) in ui.PROFILES.items():
            for resume in (False, True):
                with self.subTest(profile=profile, resume=resume):
                    run = ui.build_scenario(profile, resume)
                    config, settings = (item["content"] for item in run["files"])
                    self.assertIn('user-data="{profile_dir}/user"', config)
                    self.assertIn("content=Oblivion.esm", config)
                    self.assertIn("skip-menu=0", config)
                    self.assertNotIn("start=", config)
                    self.assertNotIn("load-savegame", " ".join(run["command"]))
                    self.assertIn(f"scaling factor = {scale}", settings)
                    self.assertEqual((run["width"], run["height"]), (width, height))
                    for move in (a for a in run["actions"] if a["type"] == "mouse_move_absolute"):
                        self.assertTrue(0 <= move["x"] < width)
                        self.assertTrue(0 <= move["y"] < height)
                    screens = [a["name"] for a in run["actions"] if a["type"] == "screenshot"]
                    self.assertEqual(len(screens), len(set(screens)))
                    self.assertEqual(screens[1:3], ["title.png", "continue.png" if resume else "new.png"])
                    self.assertEqual("quest.png" in screens, not resume)
                    self.assertEqual("reload.png" in screens, resume)
                    self.assertEqual(screens[-7:], [f"{page}.png" for page in
                                     ("stats", "inventory", "magic", "map", "journal", "pause", "quit")])
                    self.assertIn("Quitting peacefully", run["expected_log"])

    def test_reject_incomplete_and_wrong_character_saves(self):
        player = {"cell": ui.PRISON, "name": ui.PLAYER, "female": True, "race": ui.KHAJIIT,
                  "appearance": {"hair": "selected"}}
        state = {"schema_version": 134, "player": player, "quests": [{"quest": ui.TUTORIAL, "stage": 10}]}
        with mock.patch.object(ui, "load_save", return_value=state), mock.patch.object(ui, "digest", return_value="a"):
            self.assertEqual(ui.check_save(Path())["tutorial_stage"], 10)
            for field, value in (("cell", ""), ("name", ""), ("race", ""), ("female", False), ("appearance", {})):
                with self.subTest(field=field), mock.patch.dict(player, {field: value}), self.assertRaises(ValueError):
                    ui.check_save(Path())
            for quests in ([], [{"quest": ui.TUTORIAL, "stage": 5}]):
                with mock.patch.dict(state, quests=quests), self.assertRaises(ValueError):
                    ui.check_save(Path())
