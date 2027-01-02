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

    def test_voiced_course_keeps_the_same_player_inputs_and_checks_music_speech_and_lips(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            args = SimpleNamespace(openmw=output / "openmw", resources=output / "resources", library_path=None,
                                   with_sound=True)
            voiced = json.loads(course.build_course(args, output).read_text())
        self.assertIn("--no-sound=1", self.course_data["command"])
        self.assertFalse(any("--no-sound" in arg for arg in voiced["command"]))
        self.assertEqual(voiced["environment"]["ALSOFT_DRIVERS"], "null")
        self.assertEqual(voiced["actions"], self.course_data["actions"])
        self.assertTrue(any("tes4title" in pattern for pattern in voiced["expected_log"]))
        self.assertIn("M10 voice playback:", voiced["expected_log"])
        self.assertIn("M11 lip companion:", voiced["expected_log"])
        self.assertIn("Failed to create audio decoder", voiced["forbidden_log"])

    def test_realign_after_fighting_by_the_logs(self):
        actions = [a for a in self.course_data["actions"] if "Escape segment 39:" in a.get("pattern", "")
                   and "Joined corridor waypoint 1 reached" in a["pattern"]]
        self.assertEqual(len(actions), 1)
        leg, = actions
        self.assertEqual(leg["type"], "repeat_until_log")
        self.assertEqual(leg["actions"][0]["type"], "mouse_move")
        self.assertEqual(leg["actions"][-3], {"type": "key_down", "value": "w"})
        self.assertEqual(leg["actions"][-2]["type"], "sleep")
        self.assertLess(leg["actions"][-2]["seconds"], .6)
        self.assertIn({"type": "key_up", "value": "w"}, leg["cleanup_actions"])

    def test_low_health_lesson_during_shaman_approach(self):
        for n in range(8, 12):
            leg, = [a for a in self.course_data["actions"] if "Escape segment 46:" in a.get("pattern", "")
                    and f"Joined corridor waypoint {n} reached" in a["pattern"]]
            self.assertEqual(leg["type"], "repeat_until_log")
            response = leg["actions"][0]
            self.assertEqual(response["type"], "branch_on_log")
            for case, key in (("continue", "Return"), ("heal", "c")):
                self.assertIn({"type": "key", "value": key}, response["cases"][case])
            self.assertIn({"type": "key_up", "value": "w"}, leg["cleanup_actions"])

    def test_new_game_uses_title_input_and_quits_normally(self):
        config = self.files["config/openmw.cfg"].splitlines()
        self.assertIn("new-game=0", config)
        self.assertIn("skip-menu=0", config)
        self.assertIn("difficulty = 0", self.files["config/settings.cfg"].splitlines())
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
        for saved in ("title", "new", "create", "character-name", "confirm-race", "tutorial", "birth", "warrior",
                      "outdoors", "outside-stats"):
            self.assertIn(saved + ".png", {a.get("name") for a in actions})
        for diagnostic in ("text overlap", "text overflow", "missing image"):
            self.assertIn("TES4 UI " + diagnostic, self.course_data["forbidden_log"])

    def test_gameplay_menu_leaves_difficulty_at_normal(self):
        actions = self.course_data["actions"]
        opened = next(i for i, action in enumerate(actions) if "menu=gameplaymenu" in action.get("pattern", ""))
        returned = next(i for i, action in enumerate(actions) if action.get("name") == "settings-restored.png")
        self.assertEqual(actions[opened + 2]["name"], "settings-normal.png")
        self.assertFalse(any(action.get("value") in ("Left", "Right") for action in actions[opened:returned]))
        self.assertTrue(any(re.search(pattern, "Changed setting: [Game] difficulty = -82")
                            for pattern in self.course_data["forbidden_log"]))

    def test_torch_greeting_closes_only_while_in_dialogue(self):
        actions = self.course_data["actions"]
        i = next(i for i, step in enumerate(actions) if step.get("name") == "baurus.png")
        branch = actions[i + 1]
        self.assertEqual(branch["type"], "branch_on_log")
        self.assertRegex("UI torch dialogue", branch["pattern"])
        self.assertRegex("UI torch play", branch["pattern"])
        self.assertEqual(branch["cases"]["dialogue"][0]["value"], "BackSpace")
        self.assertEqual([a["type"] for a in branch["cases"]["play"]], ["sleep"])
        self.assertIn("mode == menus.MODE.Dialogue then print('UI torch dialogue')", self.lua)
        self.assertIn("not mode and not core.isWorldPaused() then print('UI torch play')", self.lua)
        self.assertEqual(actions[i + 2]["pattern"], "UI torch play")
        self.assertTrue(actions[i + 2]["after_start"])
        self.assertEqual(actions[i + 4]["value"], "F5")

    def test_class_tutorial_is_acknowledged_before_selecting_warrior(self):
        actions = self.course_data["actions"]
        shots = {a.get("name"): i for i, a in enumerate(actions) if a["type"] == "screenshot"}
        approach = shots["baurus-approach.png"]
        self.assertIn("Joined final assassin defeated", actions[approach - 3]["pattern"])
        self.assertIn("02466e stage=86", actions[approach - 2]["pattern"])
        follow = actions[approach - 1]
        self.assertEqual(follow["type"], "repeat_until_log")
        cases = follow["actions"][0]["cases"]
        self.assertIn("Baurus activation aim", cases["turn"][0]["from_log"]["pattern"])
        self.assertEqual(cases["approach"][0]["value"], "w")
        self.assertEqual(cases["talk"][0]["value"], "space")
        self.assertEqual(actions[approach + 1]["pattern"], follow["pattern"])
        self.assertIn("032a17 info=content:oblivion.esm:01e8dd", follow["pattern"])
        prompt = shots["class-tutorial.png"]
        menu = shots["segment62-native-class-menu.png"]
        selected = shots["segment62-warrior-selected.png"]
        self.assertIn("01e723 stage=84", actions[prompt - 2]["pattern"])
        self.assertEqual([a["value"] for a in actions[prompt:menu] if a["type"] == "key"], ["Return"])
        self.assertEqual([a["value"] for a in actions[menu:selected] if a["type"] == "key"], ["End", "Up"])
        followup = actions[shots["segment62-after-class-choice.png"] + 1]
        self.assertEqual(followup["type"], "wait_log")
        self.assertIn("032a17 info=content:oblivion.esm:006924", followup["pattern"])

    def test_birthsign_and_class_choices_are_confirmed(self):
        actions = self.course_data["actions"]
        shots = {a.get("name"): i for i, a in enumerate(actions) if a["type"] == "screenshot"}
        for page, selection in (("birthsign", "warrior"), ("class", "segment62-warrior-selected")):
            start = shots[selection + ".png"]
            prompt = shots[f"confirm-{page}.png"]
            self.assertEqual([a["value"] for a in actions[start:prompt] if a["type"] == "key"], ["Return"])
            self.assertEqual([a["value"] for a in actions[prompt:prompt + 4] if a["type"] == "key"], ["Down", "Return"])

    def test_all_segments_and_alternate_patrol_are_checked(self):
        gates = [a.get("pattern", "") for a in self.course_data["actions"]]
        segments = [int(m[1]) for p in gates if (m := re.fullmatch(r"Escape outer segment (\d+) ready", p))]
        self.assertEqual(list(range(2, 68)), list(dict.fromkeys(segments)))
        self.assertTrue(any("patrol ahead" in p and "segment 24:" in p for p in gates))
        self.assertTrue(any("patrol both dead" in p and "segment 25:" in p for p in gates))
        east = [p for p in gates if "segment 25:" in p and "corridor waypoint" in p]
        self.assertEqual(len(east), 1)
        self.assertIn("waypoint 2 reached", east[0])
        self.assertIn("Joined northern patrol both dead", self.course_data["expected_log"])
        self.assertIn("ui.grate(step,frame,points[step])", self.lua)
        self.assertIn("local p=ui.upperTunnel(step,points[step])", self.lua)
        self.assertIn("print('Channel act '", self.lua)
        channel = next(a for a in walk(self.course_data["actions"]) if a.get("pattern", "").startswith("Channel act "))
        self.assertIn({"type": "key", "value": "e"}, channel["cases"]["jump"])
        for name in ("jump", "run"):
            move = channel["cases"][name]
            self.assertEqual(move[0], {"type": "keys_down", "values": ["Shift_L", "w"]})
            self.assertEqual(move[-2:], [{"type": "key_up", "value": key} for key in ("w", "Shift_L")])
        self.assertEqual(channel["cases"]["step"], [{"type": "key_hold", "value": "w", "seconds": .26}])
        self.assertIn("ui.recovery(43)", self.lua)
        self.assertIn("consumed at full health", self.lua)
        events = self.files["test-data/events.txt"].splitlines()
        self.assertTrue(events)
        for line in events:
            self.assertRegex(line, r"^at \d+ command \S+ (GetStage|GetDead)$")
        self.assertNotRegex(self.lua, r"self\.controls\.\w+\s*=[^=]|camera\.set\w+\(|:teleport\(")

    def test_shaman_encounter_handles_a_notice_after_the_last_healing_cast(self):
        actions = self.course_data["actions"]
        start = next(i for i, a in enumerate(actions) if a.get("pattern") == "Escape outer segment 47 ready")
        end = next(i for i, a in enumerate(actions) if a.get("pattern") == "Escape outer segment 48 ready")
        encounter = actions[start:end]
        first_save = next(i for i, a in enumerate(encounter) if a.get("value") == "F5")
        gates = [a for a in encounter if a["type"] == "repeat_until_log" and "Joined northern rat" in a["pattern"]]
        self.assertEqual(len(gates), 2)
        for prompt in [encounter[first_save - 1], *(gate["actions"][0] for gate in gates)]:
            self.assertRegex("UI response continue", prompt["pattern"])
            self.assertIn("Return", [a.get("value") for a in prompt["cases"]["continue"]])
            self.assertEqual([a["type"] for a in prompt["cases"]["fight"]], ["sleep"])

    def test_exterior_save_can_finish_before_f5_release_but_cannot_match_a_dungeon_save(self):
        actions = self.course_data["actions"]
        f5 = max(i for i, action in enumerate(actions) if action.get("value") == "F5")
        wait = actions[f5 + 1]
        self.assertEqual(wait["type"], "wait_log")
        self.assertTrue(wait["abort_on_failure"])
        self.assertFalse(wait.get("after_start", False))
        receipt = "'Quicksave' is saved in 3620ms\n"
        tutorial = "setstage quest=content:oblivion.esm:01e723 stage=100\n"
        self.assertNotRegex(receipt + tutorial, wait["pattern"])
        self.assertNotRegex(tutorial.replace("=100", "=90") + receipt, wait["pattern"])
        self.assertRegex(receipt + tutorial + "Writing saved game\n" + receipt, wait["pattern"])

    def test_last_bridge_waypoint_can_finish_during_camera_alignment(self):
        self.assertIn("print('Adaptive route complete')\n  print('UI bridge stop')", self.lua)
        loops = [a for a in self.course_data["actions"] if a["type"] == "repeat_until_log"
                 and "segment 65:" in a["pattern"] and "Adaptive" in a["pattern"]]
        self.assertEqual(len(loops), 2)
        self.assertIn("waypoint 11 reached", loops[0]["pattern"])
        self.assertIn("route complete", loops[1]["pattern"])
        for loop in loops:
            self.assertRegex("UI response continue", loop["actions"][0]["pattern"])
            branch = loop["actions"][-1]
            self.assertRegex("UI bridge stop", branch["pattern"])
            self.assertEqual(branch["cases"]["stop"], [{"type": "key_up", "value": "w"}])
            self.assertRegex("UI bridge strike", branch["pattern"])
            self.assertEqual(branch["cases"]["strike"][0], {"type": "mouse_down", "button": 1})
            self.assertIn({"type": "mouse_up", "button": 1}, loop["cleanup_actions"])

    def test_western_rat_rechecks_for_a_low_health_notice_after_the_bridge(self):
        loops = [a for a in self.course_data["actions"] if a["type"] == "repeat_until_log"
                 and "segment 65:" in a["pattern"] and "Joined western rat" in a["pattern"]]
        self.assertEqual(len(loops), 2)
        for loop in loops:
            response = loop["actions"][0]
            self.assertRegex("UI response continue", response["pattern"])
            self.assertIn("Return", [step.get("value") for step in response["cases"]["continue"]])

    def test_passage_stops_for_the_turn_and_takes_short_steps_at_the_corner(self):
        loop, = [a for a in self.course_data["actions"] if "segment 55:" in a.get("pattern", "")
                 and "Adaptive route complete" in a["pattern"]]
        steps = loop["actions"]
        self.assertNotIn("keys_down", {action["type"] for action in steps})
        branch = steps[-1]
        self.assertRegex("UI passage align", branch["pattern"])
        self.assertEqual(branch["cases"]["align"][0]["type"], "sleep")
        self.assertIn({"type": "key", "value": "e"}, branch["cases"]["jump"])
        self.assertIn({"type": "mouse_down", "button": 1}, branch["cases"]["strike"])
        self.assertLess(branch["cases"]["step"][0]["seconds"], branch["cases"]["walk"][0]["seconds"])
        self.assertIn("print('Adaptive route complete')\n  print('UI passage align')", self.lua)

    def test_bank_swings_only_when_an_enemy_is_in_range(self):
        branch, = [a for a in walk(self.course_data["actions"]) if a.get("pattern", "").startswith("UI bank ")]
        attack = [name for name, steps in branch["cases"].items() if any(a["type"] == "mouse_down" for a in steps)]
        self.assertEqual(attack, ["strike"])
        self.assertIn({"type": "key", "value": "e"}, branch["cases"]["jump"])
        self.assertIn("print('Adaptive route complete')\n  print('UI bank align')", self.lua)
        self.assertGreater(branch["cases"]["walk"][0]["seconds"], branch["cases"]["step"][0]["seconds"])

    def test_cavern_scroll_requires_a_clear_shot_before_opening_magic(self):
        steps = self.course_data["actions"]
        gate, = [i for i, step in enumerate(steps) if step.get("pattern") == "UI cavern shot clear"]
        self.assertTrue(steps[gate]["after_start"])
        self.assertTrue(steps[gate]["abort_on_failure"])
        self.assertEqual(steps[gate + 1]["value"], "F3")
        self.assertIn("aim(ui.cavernShot(rat))", self.lua)
        self.assertNotIn("c", [a.get("value") for a in walk(steps[gate]["actions"])])

    def test_cavern_patrol_dismisses_a_notice_interrupting_a_cast(self):
        decision, = [a for a in walk(self.course_data["actions"])
                     if "Patrol decision=" in a.get("pattern", "") and "continue" in a.get("cases", {})]
        self.assertRegex("Escape segment 41:\tWest course phase 2:\tPatrol decision=continue", decision["pattern"])
        self.assertIn({"type": "key", "value": "Return"}, decision["cases"]["continue"])
        self.assertEqual([a["value"] for a in decision["cases"]["heal"] if a["type"] == "key"], ["c"])
        self.assertTrue(all(a["type"] != "repeat_until_log" for a in decision["cases"]["heal"]))
        self.assertIn("if core.isWorldPaused() then choice='continue'\n elseif done", self.lua)

    def test_escort_consumes_one_fresh_recovery_before_returning_to_combat(self):
        recovery, = [a for a in self.course_data["actions"] if "Fresh escort health restored" in a.get("pattern", "")]
        self.assertEqual(recovery["type"], "repeat_until_log")
        self.assertTrue(recovery["after_start"])
        self.assertTrue(recovery["abort_on_failure"])
        self.assertTrue(any("M16 native cast release" in a.get("pattern", "") for a in recovery["actions"]))

    def test_stair_descent_corrects_for_sliding_before_looting_the_chest(self):
        approach, = [a for a in walk(self.course_data["actions"])
                     if a["type"] == "repeat_until_log" and "Substructure chest in range" in a["pattern"]]
        sample, aim, down, settle, up, step = approach["actions"]
        self.assertTrue(approach["after_start"] and sample["after_start"] and settle["after_start"])
        self.assertIn("chest route aim", aim["from_log"]["pattern"])
        self.assertIn("camera settled", settle["pattern"])
        self.assertEqual(down["value"], up["value"])
        self.assertEqual((step["type"], step["value"]), ("key_hold", "w"))
        self.assertLessEqual(step["seconds"], .5)

    def test_chest_can_close_both_ways_before_controller_take_all(self):
        actions = self.course_data["actions"]
        start = next(i for i, a in enumerate(actions) if a.get("name") == "segment09-joined-first-chest-focused.png")
        end = next(i for i, a in enumerate(actions) if "Substructure chest loot transferred" in a.get("pattern", ""))
        steps = actions[start:end]
        self.assertEqual([a["value"] for a in steps if a["type"] == "key"],
                         ["space", "a", "Tab", "space", "space", "space"])
        self.assertEqual([a["value"] for a in steps if a["type"] == "gamepad_button"], ["x"])
        states = [a for a in steps if a["type"] == "wait_log"]
        self.assertEqual([a["pattern"] for a in states], ["UI chest open", "UI chest open",
                         "UI chest closed", "UI chest open", "UI chest closed", "UI chest open"])
        self.assertTrue(all(a["after_start"] and a["abort_on_failure"] for a in states))

    def test_spell_tab_lesson_is_dismissed_before_equipping_the_chest_armor(self):
        actions = self.course_data["actions"]
        lesson = next(i for i, a in enumerate(actions) if a.get("name") == "s10-spell-tab-lesson.png")
        self.assertEqual(actions[lesson - 3]["value"], "F2")
        self.assertIn("01e723 stage=36", actions[lesson - 2]["pattern"])
        apparel = next(i for i, a in enumerate(actions) if a.get("name") == "s10-apparel.png")
        self.assertEqual([a["value"] for a in actions[lesson:apparel] if "value" in a],
                         ["Return", "dpad_right", "dpad_right"])
        self.assertEqual(actions[apparel + 1]["value"], "a")

    def test_late_bow_lesson_does_not_consume_the_gear_checkpoint(self):
        actions = self.course_data["actions"]
        potion = next(i for i, a in enumerate(actions) if "Joined potion healed" in a.get("pattern", ""))
        save = next(i for i, a in enumerate(actions) if i > potion and a.get("value") == "F5")
        check = actions[save - 1]
        self.assertIn("UI response", check["pattern"])
        self.assertIn({"type": "key", "value": "Return"}, check["cases"]["continue"])
        for state in ("fight", "heal"):
            self.assertEqual([a["type"] for a in check["cases"][state]], ["sleep"])

    def test_substructure_rat_is_reacquired_after_short_steps(self):
        loop, = [a for a in walk(self.course_data["actions"])
                 if a["type"] == "repeat_until_log" and "Substructure first rat dead" in a["pattern"]]
        response, align, approach = loop["actions"]
        self.assertIn("UI response", response["pattern"])
        self.assertIn("Substructure rat facing", align["pattern"])
        self.assertTrue(align["after_start"])
        self.assertIn("UI stair rat", approach["pattern"])
        self.assertIn("aim(ui.ratGoal(8,rat,distance))", self.lua)
        self.assertIn("distance<=130 and 'strike'", self.lua)
        cases = approach["cases"]
        self.assertEqual(cases["strike"][0]["type"], "mouse_down")
        for move in ("close", "advance"):
            step, = cases[move]
            self.assertEqual((step["type"], step["value"]), ("key_hold", "w"))
        self.assertLess(cases["close"][0]["seconds"], cases["advance"][0]["seconds"])

    def test_ledge_shot_keeps_the_kill_gate_and_restores_healing(self):
        loop, = [a for a in self.course_data["actions"] if a["type"] == "repeat_until_log"
                 and a["pattern"].startswith("Escape segment 17:") and "Joined northern rat dead" in a["pattern"]]
        cases = loop["actions"][-1]["cases"]
        self.assertEqual(cases["fight"][0]["type"], "mouse_down")
        self.assertEqual(cases["run"][0]["value"], "w")
        keys = [a["value"] for a in cases["flare"] if a["type"] == "key"]
        self.assertEqual(keys, ["F3", "Home", "Down", "Down", "Return", "Tab", "e", "c",
                                "F3", "Home", "Down", "Down", "Down", "Return", "Tab"])

    def test_cavern_pursuit_still_requires_the_kill_and_returns_before_saving(self):
        actions = self.course_data["actions"]
        self.assertIn("ui.cavernApproach(rat,distance)", self.lua)
        i, = [i for i, step in enumerate(actions) if "UI cavern regrouped" in step.get("pattern", "")]
        fight, regroup, save = actions[i-1:i+2]
        self.assertIn("segment 33:", fight["pattern"])
        self.assertIn("Joined northern rat dead", fight["pattern"])
        self.assertEqual(regroup["type"], "repeat_until_log")
        self.assertEqual(regroup["actions"][-1]["cases"]["run"][0]["value"], "w")
        self.assertEqual(save["value"], "F5")

    @unittest.skipUnless(shutil.which("luajit"), "LuaJIT not installed")
    def test_corridor_observer_reaches_the_final_input_gate_on_each_recorded_path(self):
        self.assertIn("rat=ui.rat(17,rat,0x38175)", self.lua)
        self.assertIn("rat=ui.rat(19,rat,0x159838)", self.lua)
        self.assertIn("ui.guardApproach(rat,distance)", self.lua)
        # Walk the installed read-only observer over its own waypoint lists
        # without a live player. An early stop leaves the host aligning forever.
        program = """
local player = {}
local vector = {}
vector.__index = vector
local function vec(x, y, z)
    return setmetatable({x=x, y=y, z=z}, vector)
end
function vector.__sub(a, b) return vec(a.x-b.x, a.y-b.y, a.z-b.z) end
function vector.__add(a, b) return vec(a.x+b.x, a.y+b.y, a.z+b.z) end
function vector:length() return math.sqrt(self.x^2 + self.y^2 + self.z^2) end
local util = {vector3=vec}
package.loaded['openmw.util'] = util
package.loaded['openmw.self'] = player
package.loaded['openmw.core'] = {getFormId=function(_, id) return id end}
local rat, interceptor, actors = nil, nil, {}
package.loaded['openmw.nearby'] = {getObjectByFormId=function(id)
    if actors[id] then return actors[id] end
    if id == 0x38172 then return interceptor end
    if id == 0x38173 or id == 0x38174 or id == 0x38818 then return rat end
end}
package.loaded['openmw.camera'] = {}
package.loaded['openmw.types'] = {Actor={isDead=function(actor) return actor.dead or false end}}
""" + self.lua.split("\nend)()\n", 1)[0] + "\nend)()\n"
        for segment in (13, 16, 18, 23, 24, 25, 26):
            before = self.lua.split(f"local observe=ui.corridor({segment},", 1)[0]
            points = before.rsplit("local points=", 1)[1].splitlines()[0]
            gate, = [entry["pattern"] for entry in self.course_data["actions"]
                     if entry["type"] == "repeat_until_log"
                     and entry["pattern"].startswith(f"Escape segment {segment}:")
                     and "corridor waypoint" in entry["pattern"]]
            if segment == 24:
                self.assertRegex("Escape segment 24: West course phase 1: Joined northern patrol intercepted", gate)
            last = int(re.search(r"waypoint (\d+) reached", gate)[1])
            program += f"\nlocal points = {points}\nlocal segment = {segment}\nlocal last = {last}\n" + """
assert(#points == last)
player.position = points[1]
local reached = {}
local action
local observe = ui.corridor(segment, points, function() return 0, 0 end, function(line)
    action = line
    local step = line:match('Joined corridor waypoint (%d+) reached')
    if step then table.insert(reached, tonumber(step)) end
end)
if segment == 25 then
    -- The second rat was already in the doorway at the quicksave.
    player.position = vec(-4524,1929,-443)
    actors[0x159832] = {position=vec(-4412,1929,-441), isValid=function() return true end}
    observe()
    assert(action == 'UI east hit' and #reached == 0)
    actors[0x159832].dead = true
end
for i, p in ipairs(points) do
    player.position = p
    if segment == 13 and i == 4 or segment == 18 and i == 1 or segment == 23 and i == 4 then
        rat = {position=p + vec(90, 0, 0), isValid=function() return true end}
        observe()
        local expected = ({[13]='UI pillar hit',[18]='UI west hit',[23]='UI descent hit'})[segment]
        assert(action == expected and #reached == i - 1)
        rat = nil
    end
    observe()
end
observe()
assert(#reached == last, 'incomplete corridor ' .. segment)
for i, n in ipairs(reached) do assert(i == n) end
if segment == 24 then
    local intercepted = false
    player.position = points[1]
    local early = ui.corridor(segment, points, function() return 0, 0 end, function(line)
        if line == 'Joined northern patrol intercepted' then intercepted = true end
        assert(not line:find('waypoint 3 reached'))
        action = line
    end)
    early()
    player.position = points[2]
    early()
    rat = {position=player.position + vec(75, 0, 0), isValid=function() return true end}
    early()
    assert(intercepted and action == 'UI patrol align')
    rat = nil
end
"""
        program += """
local landingRat = {position=vec(784,655,139)}
player.position = vec(742,402,128)
local landing = ui.ratGoal(8, landingRat, 257)
assert(landing.x > 850 and landing.y < 540)
assert(ui.ratGoal(8, {position=vec(655,405,125)}, 87).x == 655)
assert(ui.ratGoal(8, {position=vec(465,163,145)}, 366).x == 465)
player.position = vec(871,475,135)
assert(ui.ratGoal(8, landingRat, 200).x == 784)
local southRat = {position=vec(121,3633,-257)}
local northRat = {position=vec(-142,4367,-256)}
player.position = vec(-186,3795,-250)
interceptor = {position=vec(-105,3800,-258), isValid=function() return true end}
assert(ui.rat(14, northRat, 0x38173) == interceptor)
interceptor.dead = true
assert(ui.rat(14, northRat, 0x38173) == northRat)
interceptor = nil
player.position = vec(-2295,4187,-384)
local guard = {position=vec(-2182,4091,-383)}
local patrol = {position=vec(2273,2186,-287)}
player.position = vec(70,1775,-295)
assert(ui.cavernApproach(patrol, 2240).x == 760)
player.position = vec(710,1780,-254)
assert(ui.cavernApproach(patrol, 1615).y < 1600)
player.position = vec(1400,1540,-262)
assert(ui.cavernApproach(patrol, 1086).y < 1660)
player.position = vec(1910,1650,-288)
local through = ui.cavernApproach(patrol, 655)
assert(through.x < 2100 and through.y > 2000)
player.position = vec(2250,2100,-284)
assert(select(2, ui.cavernApproach(patrol, 89)) == 'fight')
patrol.dead = true
assert(ui.cavernApproach(patrol, 89).x < 2050)
player.position = vec(2049,1980,-287)
assert(ui.cavernApproach(patrol, 300).y < 1600)
player.position = vec(2250,1610,-283)
assert(ui.cavernApproach(patrol, 580).x < 1090)
player.position = vec(1050,1600,-230)
assert(select(2, ui.cavernApproach(patrol, 1350)) == 'regrouped')
player.position = vec(-2295,4187,-384)
rat = {position=vec(-2245,4140,-384), isValid=function() return true end}
assert(ui.rat(17, guard, 0x38175) == rat)
assert(select(2, ui.guardApproach(guard, 145)) == 'run')
assert(select(2, ui.guardApproach(guard, 110)) == 'fight')
rat.dead = true
assert(ui.rat(17, guard, 0x38175) == guard)
rat.dead, guard.dead = false, true
assert(ui.rat(17, guard, 0x38175) == guard)
player.position = vec(-4452,3862,-235)
local south = {position=vec(-4388,3512,-248)}
rat.position = vec(-4452,3775,-246)
assert(ui.rat(19, south, 0x159838) == rat)
rat.dead = true
assert(ui.rat(19, south, 0x159838) == south)
rat.dead, south.dead = false, true
assert(ui.rat(19, south, 0x159838) == south)
rat = nil
-- The rat usually seen later on the descent can pin the player
-- against the pillar while the intended target waits to the south.
player.position = vec(-2950,4143,-252)
local beyond = {position=vec(-2993,3922,-235)}
local attacker = {position=vec(-2980,4052,-249), isValid=function() return true end}
actors[0x159838] = attacker
assert(ui.rat(16, beyond, 0x38176) == attacker)
attacker.dead = true
assert(ui.rat(16, beyond, 0x38176) == beyond)
attacker.dead, beyond.dead = false, true
assert(ui.rat(16, beyond, 0x38176) == beyond)
actors[0x159838] = nil
-- If the last fight took place south of the pillar, backtrack to
-- the passage before turning toward the four original ramp points.
player.position = vec(-2945,4045,-246)
local ramp = vec(-2411,4671,-388)
local returnPoint
local backtrack = ui.corridor(18, {ramp}, function(p) returnPoint = p return 0, 0 end,
    function(line) assert(not line:find("waypoint")) end)
backtrack()
assert(returnPoint.x < -2945 and returnPoint.y > 4200)
player.position = vec(-2958,4210,-256)
backtrack()
assert(returnPoint.x < -2700 and returnPoint.y > 4450)
player.position = vec(-2695,4485,-260)
backtrack()
assert(returnPoint.x == ramp.x and returnPoint.y == ramp.y)
-- Keep a clear shot even when the guard moves away from the ledge.
player.position = vec(-1508,3992,-352)
for _, p in ipairs({vec(-1395,3992,-248), vec(-1372,3976,-230)}) do
    local goal, action = ui.guardApproach({position=p}, (p - player.position):length())
    assert(action == 'flare' and goal.z < p.z)
    assert(select(2, ui.guardApproach({position=p}, 290)) == 'run')
end
player.position = vec(-160,3382,-258)
assert(ui.ratGoal(14, northRat, 985).y > 3910)
local post = ui.ratGoal(14, southRat, 377)
assert(post.x < 0 and post.y > 3665 and post.y < 3910)
local waiting = {position=vec(107,3507,-251)}
for _, p in ipairs({vec(-81,3691,-260), vec(-42,3653,-261), vec(14,3710,-258)}) do
    player.position = p
    local crossing = ui.ratGoal(14, waiting, 218)
    assert(crossing.x > 70 and crossing.y > 3665)
end
player.position = vec(92,3714,-259)
assert(ui.ratGoal(14, waiting, 207).y == waiting.position.y)
player.position = vec(-118,3900,-258)
assert(ui.ratGoal(14, southRat, 358).y == southRat.position.y)
-- A stationary patrol can wait between the east wall and the column.
-- Cross south of the chest instead of trying to squeeze between them.
local eastRat = {position=vec(116,4056,-249)}
player.position = vec(-160,3278,-258)
local west = ui.ratGoal(14, eastRat, 826)
assert(west.x < -65 and west.y > 3665 and west.y < 3800)
for _, p in ipairs({vec(-152,3702,-258), vec(-50,3746,-258), vec(77,3782,-257)}) do
    player.position = p
    local cross = ui.ratGoal(14, eastRat, (p - eastRat.position):length())
    assert(cross.x > 100 and cross.y > 3665 and cross.y < 3830)
end
player.position = vec(134,3782,-259)
assert(ui.ratGoal(14, eastRat, 275).y == eastRat.position.y)
player.position = vec(121,3974,-250)
assert(ui.ratGoal(14, eastRat, 82).x == eastRat.position.x)
local start = vec(-300, 3430, -258)
player.position = vec(-42, 4207, -256)
local opening = ui.westApproach(1, start)
assert(opening.x < -160 and opening.y > 4200)
player.position = vec(-620, 4240, -257)
local landing = ui.westApproach(1, start)
assert(landing.x < -160 and landing.y < 4040)
player.position = vec(-299, 3951, -258)
local around = ui.westApproach(1, start)
assert(around.x > -160 and around.y == player.position.y)
assert(ui.westApproach(2, start).x == start.x)
-- A retreating rat can draw the player onto the raised southern lip.
local tunnel = vec(-3818,1923,-456)
for _,p in ipairs({vec(-4688,1778,-446), vec(-4401,1869,-412)}) do
    player.position = p
    local back = ui.eastApproach(1, tunnel)
    assert(back.x < -4490 and back.y >= 1910)
end
player.position = vec(-4520,1930,-447)
local onward = ui.eastApproach(1, tunnel)
assert(onward.x > -4320 and onward.y >= 1900 and onward.y <= 1940)
assert(ui.eastApproach(2, tunnel).x == tunnel.x)
local survivor = {position=vec(-4461,2260,-432)}
player.position = vec(-3721,1923,-451)
local west = ui.ratGoal(25, survivor, 814)
assert(west.x < -4400 and west.y < 1980)
local east = ui.ratGoal(25, {position=vec(-3232,976,-427)}, 1067)
assert(east.x > player.position.x and east.y > player.position.y)
player.position = vec(-4455,1931,-446)
assert(ui.ratGoal(25, survivor, 329).y == survivor.position.y)
player.position = vec(-4475,2210,-446)
local exit
local resume = ui.corridor(26, {vec(-3517,1999,-450)}, function(p) exit = p return 0, 0 end,
                           function() end)
resume()
assert(exit.x < -4400 and exit.y < 1980)
player.position = vec(-4500,1940,-446)
resume()
assert(exit.x > -4320 and exit.y < 1980)
player.position = vec(-60, 3885, -258)
local south = ui.westApproach(1, start)
assert(south.x > -160 and south.y < 3790)
player.position = vec(-161, 3652, -258)
assert(ui.westApproach(1, start).x == start.x)
player.position = vec(-573, 4244, -246)
local distant = {position=vec(-619, 4469, -245)}
rat = {position=vec(-644, 4207, -253), isValid=function() return true end}
local near, distance = ui.westThreat(distant, 230)
assert(near == rat and distance < 90)
assert(ui.ratGoal(15, near, distance).x == rat.position.x)
assert(ui.westThreat(distant, 62) == distant)
rat = nil
assert(ui.westThreat(nil, nil) == nil)
assert(ui.ratGoal(15, distant, 230).x < -650)
player.position = vec(-701, 4205, -252)
assert(ui.ratGoal(15, distant, 270).y > 4320)
local rootRat = {position=vec(-4716,3657,-247)}
for _, p in ipairs({vec(-3030,4470,-260), vec(-3360,4469,-260), vec(-3510,4240,-255)}) do
    player.position = p
    ui.ratGoal(19, rootRat, (rootRat.position - p):length())
end
player.position = vec(-3492,4070,-255)
assert(ui.ratGoal(19, rootRat, 1290).x > player.position.x)
for _, p in ipairs({vec(-3450,3930,-254), vec(-3670,3920,-254), vec(-3808,4033,-254)}) do
    player.position = p
    assert(ui.ratGoal(19, rootRat, (rootRat.position - p):length()).x < p.x)
end
player.position = vec(-4365,3978,-258)
local north = ui.ratGoal(19, rootRat, 476)
assert(north.x < -4540 and north.y > 3900)
player.position = vec(-4600,3984,-258)
local corner = ui.ratGoal(19, rootRat, 347)
assert(corner.x < -4690 and corner.y > 3800)
player.position = vec(-4716,3874,-258)
assert(ui.ratGoal(19, rootRat, 217).y == rootRat.position.y)
player.position = vec(-4425,3933,-258)
assert(ui.ratGoal(19, {position=vec(-4500,3500,-250)}, 440).y < 3570)
local eastRat = {position=vec(-2983,4147,-246)}
local waiting = {position=vec(-3039,3968,-236)}
player.position = vec(-2690,4522,-262)
local landing = ui.ratGoal(19, waiting, 655)
assert(landing.x > -3100 and landing.y > 4400)
player.position = vec(-2990,4476,-258)
local direct = ui.ratGoal(19, waiting, 510)
assert(direct.x == waiting.position.x and direct.y == waiting.position.y)
player.position = vec(-3382,3965,-237)
local around = ui.ratGoal(19, waiting, 343)
assert(around.x < -3380 and around.y > 4390)
player.position = vec(-3518,4196,-257)
local passage = ui.ratGoal(21, eastRat, 537)
assert(passage.x < -3380 and passage.y > 4390)
player.position = vec(-3460,4440,-257)
assert(ui.ratGoal(21, eastRat, 560).x > -3100)
assert(ui.ratGoal(21, {position=vec(-3360,4420,-257)}, 102).x == -3360)
player.position = vec(-3070,4460,-258)
assert(ui.ratGoal(21, eastRat, 325).y == eastRat.position.y)
local returnPoint = vec(-3450,4230,-254)
for _, start in ipairs({vec(-3633,3542,-248), vec(-3510,3935,-259)}) do
    player.position = start
    local points = ui.returnPath({})
    assert(#points == 5 and points[5].y > 4390)
    for i = 2, #points do
        assert((points[i] - points[i-1]):length() > 2*55+20)
    end
end
player.position = vec(-2335,4066,-380)
local ramp = ui.leavePillar(1, returnPoint)
assert(ramp.x > -2550 and ramp.y > 4550)
assert(ui.leavePillar(2, returnPoint).y == returnPoint.y)
player.position = vec(-2652,4439,-288)
assert(ui.leavePillar(1, returnPoint).y > 4500)
player.position = vec(-2510,4672,-382)
assert(ui.leavePillar(1, returnPoint).x < -2680)
player.position = vec(-2687,4530,-263)
assert(ui.leavePillar(1, returnPoint).x < -3350)
player.position = vec(-3021,4179,-250)
assert(ui.leavePillar(1, returnPoint).y > 4390)
player.position = vec(-3021,4430,-258)
assert(ui.leavePillar(1, returnPoint).x < -3350)
player.position = vec(-3390,4440,-257)
assert(ui.leavePillar(1, returnPoint).y == returnPoint.y)
local nearby = package.loaded['openmw.nearby']
local goblin = {position = vec(5769, 3770, -445)}
local result = {hit=true}
function nearby.castRay(from, to, options)
    assert(options.ignore == player and to.z > goblin.position.z)
    return result
end
local oldPrint, action = print
print = function(msg) action = msg end
player.position = vec(4322, 2986, -434)
assert(ui.cavernShot(goblin).z > goblin.position.z + 35 and action == 'UI cavern shot advance')
player.position = vec(4450, 3070, -434)
ui.cavernShot(goblin)
assert(action == 'UI cavern shot sidestep')
result.hitObject = goblin
ui.cavernShot(goblin)
assert(action == 'UI cavern shot clear')
result = {hit=false}
ui.cavernShot(goblin)
assert(action == 'UI cavern shot clear')
player.position = vec(-707,350,6614)
local function look(p) return p.x, p.z end
for _, id in ipairs({0x66a02, 0x66a03}) do
    actors[id] = {position=vec(-624,350,6614), isValid=function() return true end}
    for _, step in ipairs({11, 15}) do
        local x, y = ui.bridge(step, 0, 4, look)
        assert(x == -624 and y == 6672 and action == 'UI bridge strike')
    end
    actors[id].dead = true
end
local follower = {position=vec(-863,350,6614), isValid=function() return true end}
actors[0x666a7] = follower
assert(ui.bridge(15, 0, 4, look) == 0 and action == 'UI bridge step')
follower.position = vec(-787,350,6614)
local x, y = ui.bridge(15, 0, 4, look)
assert(x == -787 and y == 6639 and action == 'UI bridge strike')
actors = {}
print = oldPrint
local finish = vec(-455, 226, 6524)
player.position = vec(-525, 1695, 6543)
local east = ui.returnBank({finish})
assert(#east == 4 and east[2].x < -495 and east[4] == finish)
player.position = vec(-558,1335,6433)
assert(ui.bankAction(nil, east[1], 0, true) == 'jump')
assert(ui.bankAction(nil, east[1], 0) == 'step')
assert(ui.bankAction(true, east[1], 0, true) == 'strike')
player.position = vec(-910, 1012, 6543)
local west = ui.returnBank({finish})
assert(#west == 8 and west[1].x < -990 and west[8] == finish)
player.position = finish
assert(#ui.returnBank({finish}) == 1)
player.position = vec(-599, 1030, 6433)
local slope = vec(-611, 605, 6514)
local actorBounds = {}
package.loaded['openmw.types'].Actor.getPathfindingAgentBounds = function(actor)
    assert(actor == player)
    return actorBounds
end
nearby.NAVIGATOR_FLAGS = {Walk=1, Swim=2}
nearby.FIND_PATH_STATUS = {Success=0}
nearby.findPath = function(from, to, options)
    assert(from == player.position and to == finish)
    assert(options.agentBounds == actorBounds and options.includeFlags == 3)
    return 0, {from, slope, to}
end
local lower, prefix = ui.returnBank({finish})
assert(prefix == 2 and #lower == 3 and lower[1] == slope and lower[3] == finish)
nearby.findPath = function() return 1, {} end
assert(ui.returnBank({finish}) == nil)
player.position = finish
assert(ui.bankAction(nil, west[1], 0) == 'walk')
assert(ui.bankAction(nil, finish, 0) == 'step')
assert(ui.bankAction(true, finish, 0) == 'strike')
assert(ui.bankAction(true, finish, 850) == 'align')
local exitBend = vec(577,2030,6876)
player.position = vec(404,1982,6878)
local corner = ui.upperTunnel(4, exitBend)
assert(corner.x < 410 and corner.y > 2010)
assert(ui.upperTunnel(5, exitBend) == exitBend)
player.position = vec(397,2027,6878)
assert(ui.upperTunnel(4, exitBend) == exitBend)
print = function(msg) action = msg end
local function channel(step, x, z)
    player.position = vec(x,2046,z)
    ui.grate(step, 2)
    return action
end
assert(channel(5, 733, 6878) == 'Channel act jump')
assert(channel(6, 1640, 6878) == 'Channel act run')
assert(channel(6, 1647.94, 6878) == 'Channel act run')
assert(channel(6, 1647.94, 6878) == 'Channel act jump')
assert(channel(6, 1647.94, 6895) == 'Channel act run')
assert(channel(6, 1760, 6878) == 'Channel act run')
assert(channel(7, 1647.94, 6878) == 'Channel act run')
local goal = vec(1375.5,2046,6876)
player.position = vec(1445,2059,6878)
ui.grate(5, 2, goal)
assert(action == 'Channel act step')
player.position = vec(950,2046,6878)
ui.grate(5, 2, goal)
assert(action == 'Channel act run')
player.position = vec(733,2046,6878)
ui.grate(5, 2, goal)
assert(action == 'Channel act jump')
print = oldPrint
"""
        subprocess.run(["luajit", "-"], input=program, text=True, check=True)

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

    def test_exterior_map_requires_outlines_only_in_the_explored_area(self):
        from PIL import Image

        image = Image.new("RGB", (1280, 720), (226, 211, 177))
        ink = (142, 108, 74)
        image.paste(ink, (455, 361, 487, 389))
        with self.assertRaisesRegex(ValueError, "outlines near the exit"):
            course.inspect_exterior_map(image)
        image.paste(ink, (388, 322, 431, 429))
        self.assertEqual(course.inspect_exterior_map(image)["outside"], 0)
        image.paste(ink, (204, 322, 247, 429))
        with self.assertRaisesRegex(ValueError, "outlines near the exit"):
            course.inspect_exterior_map(image)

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

    def test_waypoint_follows_the_pointer_and_disappears_after_removal(self):
        from PIL import Image

        image = Image.new("RGB", (1280, 720), (226, 211, 177))
        # A blue caption or an icon left at the player cannot satisfy the check.
        image.paste((64, 67, 158), (461, 350, 483, 376))
        self.assertEqual(course.inspect_waypoint(image, False), 0)
        with self.assertRaisesRegex(ValueError, "waypoint coverage"):
            course.inspect_waypoint(image, True)
        image.paste((64, 67, 158), (523, 305, 535, 317))
        self.assertEqual(course.inspect_waypoint(image, True), 144)
        with self.assertRaisesRegex(ValueError, "waypoint coverage"):
            course.inspect_waypoint(image, False)

    def test_map_selection_requires_visible_icon_and_adjacent_caption(self):
        from PIL import Image

        for local, x, y, text in ((True, 471, 375, 398), (False, 413, 369, 430)):
            with self.subTest(local=local):
                image = Image.new("RGB", (1280, 720), (226, 211, 177))
                ink = (105, 31, 4)
                image.paste(ink, (x - 10, y - 10, x + 10, y + 10))
                with self.assertRaisesRegex(ValueError, "icon or label"):
                    course.inspect_map_selection(image, local=local)
                image.paste((249, 242, 231), (text, y - 10, text + 55, y + 10))
                image.paste(ink, (text, y - 3, text + 55, y + 3))
                self.assertEqual(course.inspect_map_selection(image, local=local)["ink"], 330)
                image.paste((249, 242, 231), (x - 4, y - 10, x + 10, y + 10))
                with self.assertRaisesRegex(ValueError, "icon or label"):
                    course.inspect_map_selection(image, local=local)

    def test_continue_waits_for_presented_pages_before_more_input(self):
        actions = course.build_continue("Bendu Olo")["actions"]
        captures = {a["name"]: (i, a) for i, a in enumerate(actions) if a["type"] == "screenshot"}
        for current, previous, following in (
                ("reloaded", "loading", "F1"), ("identity", "reloaded", "F4"),
                ("map", "identity", None), ("set-marker", "map", "Return"), ("marked", "set-marker", "x"),
                ("move-marker", "marked", "Down"), ("unmarked", "move-marker", "Page_Down"),
                ("door", "unmarked", "Right"), ("province", "door", "Page_Down"),
                ("destination", "province", None), ("travel", "destination", "Escape"),
                ("paused-travel", "travel", "Return"), ("resumed-travel", "paused-travel", "Down"),
                ("declined", "resumed-travel", "Return"), ("travel-key", "declined", "Down"),
                ("cancelled", "travel-key", "Tab"), ("world", "cancelled", "j"),
                ("journal", "world", "Tab"), ("closed", "journal", "F5")):
            i, shot = captures[current + ".png"]
            self.assertLess(captures[previous + ".png"][0], i)
            self.assertEqual(shot["wait_for_change"]["from"], previous + ".png")
            self.assertTrue(shot["abort_on_failure"])
            self.assertGreater(shot["wait_for_image_seconds"], 0)
            if following is None:
                x, y = (530, 327) if current == "map" else (414, 369)
                self.assertEqual(actions[i + 1], {"type": "mouse_move_absolute", "x": x, "y": y})
            else:
                self.assertEqual(actions[i + 1]["value"], following)
        for name in ("resumed-travel", "travel-key"):
            i, _ = captures[name + ".png"]
            self.assertEqual(actions[i + 3], course.key("Return"))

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
