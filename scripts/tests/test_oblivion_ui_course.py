from copy import deepcopy
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_ui_course as course
from oblivion_ui_observer import adapt_observer
from oblivion_ui_route import adapt_actions


def walk(actions):
    for action in actions:
        yield action
        for group in ("actions", "cleanup_actions"):
            yield from walk(action.get(group, []))
        for case in action.get("cases", {}).values():
            yield from walk(case)


class OblivionUiCourseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        output = Path(tmp.name)
        args = SimpleNamespace(openmw=output / "openmw", resources=output / "resources", library_path=None)
        cls.manifest = course.build_course(args, output)
        cls.course_data = json.loads(cls.manifest.read_text())
        cls.files = {f["path"]: f["content"] for f in cls.course_data["files"]}
        cls.lua = cls.files["test-data/scripts/tutorial_passage_observer.lua"].format()

    def test_new_game_uses_title_input_and_quits_normally(self):
        config = self.files["config/openmw.cfg"].splitlines()
        self.assertIn("new-game=0", config)
        self.assertIn("skip-menu=0", config)
        self.assertFalse(any(line.startswith("start=") for line in config))
        self.assertFalse(any("load-savegame" in arg for arg in self.course_data["command"]))
        self.assertFalse(self.course_data["terminate_after_actions"])
        self.assertEqual(self.course_data["virtual_gamepad"], "sdl")
        self.assertTrue(self.course_data["sdl_xvfb_input"])
        self.assertEqual(self.course_data["environment"]["OPENMW_OBLIVION_UI_AUDIT"], "1")
        actions = self.course_data["actions"]
        self.assertEqual(actions[-1]["value"], "Return")
        self.assertEqual(actions[-1]["type"], "key_down")
        self.assertNotIn("command", {a["type"] for a in walk(actions)})
        for saved in ("title", "new", "create", "tutorial", "birth", "warrior", "outdoors", "outside-stats"):
            self.assertIn(saved + ".png", {a.get("name") for a in actions})
        for diagnostic in ("text overlap", "text overflow", "missing image"):
            self.assertIn("TES4 UI " + diagnostic, self.course_data["forbidden_log"])

    def test_all_segments_and_alternate_patrol_are_checked(self):
        gates = [a.get("pattern", "") for a in self.course_data["actions"]]
        segments = [int(m[1]) for p in gates if (m := re.fullmatch(r"Escape outer segment (\d+) ready", p))]
        self.assertEqual(list(range(2, 68)), list(dict.fromkeys(segments)))
        self.assertTrue(any("patrol ahead" in p and "segment 24:" in p for p in gates))
        self.assertTrue(any("patrol both dead" in p and "segment 25:" in p for p in gates))
        self.assertIn("Joined northern patrol both dead", self.course_data["expected_log"])
        self.assertIn("ui.grate(step,frame)", self.lua)
        self.assertIn("ui.recovery(43)", self.lua)
        self.assertIn("consumed at full health", self.lua)
        events = self.files["test-data/events.txt"].splitlines()
        self.assertTrue(events)
        for line in events:
            self.assertRegex(line, r"^at \d+ command \S+ (GetStage|GetDead)$")
        self.assertNotRegex(self.lua, r"self\.controls\.\w+\s*=[^=]|camera\.set\w+\(|:teleport\(")

    def test_escort_consumes_one_fresh_recovery_before_returning_to_combat(self):
        recovery, = [a for a in self.course_data["actions"] if "Fresh escort health restored" in a.get("pattern", "")]
        self.assertEqual(recovery["type"], "repeat_until_log")
        self.assertTrue(recovery["after_start"])
        self.assertTrue(recovery["abort_on_failure"])
        self.assertTrue(any("M16 native cast release" in a.get("pattern", "") for a in recovery["actions"]))

    @unittest.skipUnless(shutil.which("luajit"), "LuaJIT not installed")
    def test_embedded_observer_compiles(self):
        source = self.manifest.parent / "ui-observer.lua"
        source.write_text(self.lua)
        subprocess.run(["luajit", "-b", str(source), str(source.with_suffix(".luac"))], check=True)

    def test_stale_recordings_are_rejected_before_launch(self):
        with self.assertRaisesRegex(ValueError, "recording changed"):
            adapt_actions(self.course_data["actions"])
        with self.assertRaisesRegex(ValueError, "67 scoped"):
            adapt_observer("local function segment1()\nend")

    def test_continue_loads_the_exact_character_and_resaves(self):
        run = course.build_continue("Bendu Olo")
        course.oblivion_compat.validate_scenario_manifest(run)
        self.assertIn("content=tutorial-passage-observer.omwscripts", run["files"][0]["content"])
        self.assertNotIn("--skip-menu=1", run["command"])
        self.assertFalse(any("load-savegame" in arg for arg in run["command"]))
        self.assertTrue(any(re.search(p, "Loading saved game 'Quicksave' for character 'Bendu Olo'")
                            for p in run["expected_log"]))
        self.assertIn("F5", [a.get("value") for a in run["actions"]])
        self.assertFalse(run.get("terminate_after_actions", False))

    def test_exit_requires_a_living_player_with_all_story_stages_and_saved_appearance(self):
        state = {
            "quests": [{"quest": q, "stage": stage} for q, stage in course.MILESTONES.items()],
            "player": {"name": "Bendu Olo", "race": "race", "class": "class", "birthsign": "sign",
                       "female": False, "character_generation_flags": 15, "cell": course.EXTERIOR,
                       "actor_values": {"health.current": 3}, "character_generation": {"tracking": False},
                       "appearance": {"shape": [1, 2]}},
        }
        original = course.exterior_identity(state)
        for field, value in (("cell", "prison"), ("appearance", {}), ("actor_values", {"health.current": 0}),
                             ("character_generation", {"tracking": True})):
            copy = deepcopy(state)
            copy["player"][field] = value
            with self.assertRaises(ValueError):
                course.exterior_identity(copy)
        state["player"]["appearance"]["shape"].append(3)
        self.assertNotEqual(original, course.exterior_identity(state))
        state["quests"].pop()
        with self.assertRaises(ValueError):
            course.exterior_identity(state)
