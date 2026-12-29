from pathlib import Path
import json
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_ui_regression as ui
from tes4_runtime_state import RuntimeStateError


class OblivionUiReplayTest(unittest.TestCase):
    def test_all_actions_includes_optional_courses_and_keeps_plugin_choice_separate(self):
        basic = ["--output", "ui-check", "--profile", "scaled"]
        flags = ["--save-actions", "--item-actions", "--magic-actions", "--service-actions", "--craft-actions",
                 "--progression-actions", "--exploration-actions", "--crime-actions", "--stealth-actions",
                 "--character-editor"]
        for content in ([], ["--dlc-list"]):
            _, defaults = ui.parse_options(basic + content)
            _, complete = ui.parse_options(basic + content + ["--all-actions"])
            _, explicit = ui.parse_options(basic + content + flags)
            self.assertEqual(complete.profile, ["scaled"])
            self.assertEqual(complete.dlc_list, bool(content))
            for flag in flags:
                name = flag[2:].replace("-", "_")
                self.assertFalse(getattr(defaults, name))
                self.assertTrue(getattr(complete, name))
                self.assertEqual(getattr(complete, name), getattr(explicit, name))

    def test_staff_warning_is_held_once_until_clear_then_recharged_before_quickload(self):
        for profile in ui.PROFILES:
            actions = ui.build_staff_scenario(profile)["actions"]
            downs = [i for i, a in enumerate(actions) if a["type"] == "mouse_down"]
            ups = [i for i, a in enumerate(actions) if a["type"] == "mouse_up"]
            self.assertEqual(len(downs), 9)
            self.assertEqual(len(ups), 9)
            self.assertTrue(all(start < end for start, end in zip(downs, ups)))
            frames = [a["name"] for a in actions[downs[7]:ups[7]] if a["type"] == "screenshot"]
            self.assertEqual(frames, ["dry.png", "holding.png"])
            recharge, = (i for i, a in enumerate(actions) if a.get("pattern") == ui.STAFF_RECHARGE)
            reload, = (i for i, a in enumerate(actions) if a.get("value") == "F9")
            self.assertLess(ups[7], recharge)
            self.assertLess(recharge, reload)
            self.assertLess(reload, downs[8])

    def test_staff_charge_needs_one_gem_and_one_successful_release_after_loading(self):
        staff = {"base": "content:oblivion.esm:01cecc", "charge": 209, "count": 1}
        items = [staff]
        state = {"player": {"inventory": items}}

        def shot(n):
            return f"M16 staff cast release: actor=dynamic:player:0001 applied=1 charge={n}\n"

        first = "".join(shot(n) for n in (437, 374, 311, 248, 185, 122, 59))
        log = first + ui.STAFF_RECHARGE + "\n" + shot(146)
        ui.check_staff_charge(state, log)
        for wrong in (first, log + shot(146), log.replace("charge=59", "charge=0"),
                      log.replace("player", "actor"), log.replace("soul=150", "soul=300")):
            with self.assertRaises(ValueError):
                ui.check_staff_charge(state, wrong)
        staff["charge"] = 59
        with self.assertRaises(ValueError):
            ui.check_staff_charge(state, log)
        staff["charge"] = 209
        items.append({"base": "content:oblivion.esm:0382d1", "count": 1})
        with self.assertRaises(ValueError):
            ui.check_staff_charge(state, log)

    def test_sneak_notice_follows_the_hit_once_for_each_weapon(self):
        for profile in ui.PROFILES:
            for weapon in ("fists", "dagger", "bow"):
                actions = ui.build_sneak_scenario(profile, weapon)["actions"]
                down, up = (i for i, a in enumerate(actions) if a["type"] in ("mouse_down", "mouse_up"))
                frames = {a["name"]: i for i, a in enumerate(actions) if a["type"] == "screenshot"}
                self.assertLess(frames["aim.png"], frames["ready.png"])
                self.assertLess(frames["ready.png"], down)
                self.assertLess(down, up)
                if weapon == "bow":
                    self.assertLess(down, frames["draw.png"])
                    self.assertLess(frames["draw.png"], up)
                    self.assertLess(frames["lesson.png"], frames["ready.png"])
                check = actions[up + 1]
                self.assertEqual(check["type"], "wait_log")
                self.assertIn("hudsubtitlemenu", check["pattern"])
                self.assertIn("023508", check["pattern"])
                self.assertLess(up + 1, frames["strike.png"])

    def test_sneak_notice_needs_outlined_letters_even_on_a_bright_wall(self):
        class Sample:
            width = height = 9

            def load(self):
                return pixels

        crop = mock.Mock(return_value=Sample())
        pixels = {(x, y): (254, 244, 183) for y in range(9) for x in range(9)}
        self.assertEqual(ui._hud_notice_ink(crop, "alert", 0, 12, outlined=True), 0)
        for y in range(9):
            pixels[3, y] = (13, 11, 9)
        self.assertEqual(ui._hud_notice_ink(crop, "alert", 0, 12, outlined=True), 0)
        for y in range(9):
            pixels[5, y] = (13, 11, 9)
        self.assertEqual(ui._hud_notice_ink(crop, "alert", 0, 12, outlined=True), 1 / 9)

    def test_sneak_contact_requires_matching_projectile_and_multiplier(self):
        pair = ("M15 Player arrow released: id=1 draw=1 bow=item damage=2.09 speed=1470\n"
                "M15 Player arrow impact: id=1 target=content:oblivion.esm:023508 damage=4.18\n")
        ui._check_sneak_contact("bow", pair)
        for log in (pair.replace("impact: id=1", "impact: id=2"), pair.replace("4.18", "2.09"),
                    pair.replace("023508", "023507"), pair * 2):
            with self.assertRaises(ValueError):
                ui._check_sneak_contact("bow", log)
        hit = "M15 melee hit committed: actor=dynamic:player:1 id=1 victim=content:oblivion.esm:023508 \n"
        ui._check_sneak_contact("dagger", hit)
        for log in (hit * 2, hit.replace("hit", "miss")):
            with self.assertRaises(ValueError):
                ui._check_sneak_contact("fists", log)

    def test_vampire_activates_the_sleeper_between_dreams_and_reload(self):
        for profile in ui.PROFILES:
            data = ui.build_vampire_scenario(profile)
            keys = [a["value"] for a in data["actions"] if a["type"] == "key"]
            self.assertEqual(keys.count("space"), 3)
            self.assertIn("Home Return space Return F5 F9", " ".join(keys))
            self.assertEqual(keys.count("Control_L"), 2)
            images = [a["name"] for a in data["actions"] if a["type"] == "screenshot"]
            self.assertEqual(images, [name + ".png" for name in (
                "infected", "dream", "awaken", "dreamtwo", "hunger", "sleeper", "alternate",
                "paused-alternate", "resumed-alternate", "pocket", "choice", "feeding", "fed", "done",
                "loaded", "condition")])

    def test_vampire_requires_one_feed_and_both_power_changes(self):
        base = "content:oblivion.esm:"
        values = {"pc_misc_stat.24": 1, "pc_misc_stat.26": 1}
        powers = {base + "03beda": True, base + "03bed9": False}
        state = {"player": {"actor_values": values}, "globals": {base + "024161": 1},
                 "player_spell_overrides": powers}
        ui.check_vampire_save(state)
        for table, field, wrong in ((powers, base + "03beda", False), (powers, base + "03bed9", True),
                                    (state["globals"], base + "024161", 2), (values, "pc_misc_stat.24", 2)):
            with mock.patch.dict(table, {field: wrong}), self.assertRaises(ValueError):
                ui.check_vampire_save(state)

    def test_pockets_preserve_the_weighted_item_and_transfer_only_one_apple(self):
        base = "content:oblivion.esm:"
        apple = {"base": base + "03365d", "count": 1}
        poison = {"base": base + "0918f0", "count": 1}
        player = {"inventory": [apple]}
        target = {"key": base + "023508", "inventory": [poison]}
        state = {"player": player, "references": [target]}
        ui.check_pockets_save(state)
        for owner, items in ((player, []), (player, [apple, poison]), (target, [apple]), (target, [poison, poison])):
            with mock.patch.dict(owner, {"inventory": items}), self.assertRaises(ValueError):
                ui.check_pockets_save(state)

    def test_pockets_reopens_the_same_inventory_after_reload(self):
        for profile in ui.PROFILES:
            actions = ui.build_pockets_scenario(profile)["actions"]
            keys = [a["value"] for a in actions if a["type"] == "key"]
            self.assertEqual([key for key in keys if key in ("space", "F5", "F9")], ["space", "F5", "F9", "space"])
            images = [a["name"] for a in actions if a["type"] == "screenshot"]
            self.assertEqual(images[-6:], ["weightless.png", "planted.png", "target.png", "loaded.png",
                                           "again.png", "restored.png"])

    def test_jail_lock_uses_all_three_click_cues_between_tutorial_and_reload(self):
        for profile in ui.PROFILES:
            run = ui.build_jail_lock_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            actions = run["actions"]
            keys = [a["value"] for a in actions if a["type"] == "key_down"]
            self.assertEqual(keys, ["Up", "Return"] * 3)
            cues = [a["pattern"] for a in actions if a.get("pattern", "").startswith("M5 lockpick:")]
            self.assertEqual(cues, [f"M5 lockpick: {verb} tumbler {i}" for i in (1, 2, 3) for verb in ("click", "set")])
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"][-6:],
                             ["ready.png", "pin1.png", "pin2.png", "unlocked.png", "record.png", "restored.png"])

    def test_fine_uses_the_last_response_with_and_without_enough_gold(self):
        for profile in ui.PROFILES:
            run = ui.build_fine_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            events = [a.get("value", a.get("name")) for a in run["actions"]
                      if a["type"] in ("key", "screenshot")]
            self.assertEqual(events[events.index("choices.png"):events.index("response.png")],
                             ["choices.png", "End", "pay.png", "Return"])
            self.assertEqual(events[events.index("resist.png") - 1:events.index("challenge.png")],
                             ["End", "resist.png", "Return"])
            self.assertLess(events.index("F5"), events.index("resist.png"))
            self.assertNotIn("F9", events)

    def test_resistance_requires_the_guard_who_demanded_payment_to_attack(self):
        log = ("Native dialogue options ready: topics=3 services=0\n"
               "ObScript: payfine amount=250\n"
               "Native dialogue menu: actor=second info=demand choices=2 goodbye=0\n"
               "Native dialogue options ready: topics=2 services=0\n")
        self.assertEqual(ui.check_arrest_responses(log + "ObScript: startcombat actor=second"),
                         {"options": [3, 2], "attacker": "second"})
        for extra in ("", "ObScript: startcombat actor=first", "ObScript: startcombat actor=second\nObScript: gotojail hours=48"):
            with self.assertRaises(ValueError):
                ui.check_arrest_responses(log + extra)

    def test_fine_keeps_lawful_property_and_clears_bounty_without_a_sentence(self):
        base = "content:oblivion.esm:"
        pick = dict(base=base + "00000a", count=5)
        gold = dict(base=base + "00000f", count=650)
        player = dict(cell=base + "000844", actor_values={"pc_misc_stat.4": 250}, inventory=[pick, gold])
        values = dict(actor="dynamic:player:0000000000000001", bounty=dict(normal=0))
        state = dict(player=player, native_actor_values=[values], native_crime=dict(jails=[]))
        ui.check_fine_save(state)
        for change in (dict(player=dict(player, inventory=[pick, dict(gold, count=400)])),
                       dict(player=dict(player, inventory=[gold])),
                       dict(native_actor_values=[dict(values, bounty=dict(normal=250))]),
                       dict(native_crime=dict(jails=[dict(transaction=1)]))):
            with self.assertRaises(ValueError):
                ui.check_fine_save({**state, **change})

    def test_arrest_waits_for_the_bounty_to_expire_before_choosing_jail(self):
        for profile in ui.PROFILES:
            run = ui.build_arrest_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            actions = run["actions"]
            frames = {a["name"]: a for a in actions if a["type"] == "screenshot"}
            # The last capture is a deadline. Waiting for disappearance
            # there would also accept the wrong ten-second timeout.
            self.assertNotIn("wait_for_change", frames["expired.png"])
            for name in ("choices.png", "reading.png", "expired.png"):
                delay = actions[actions.index(frames[name]) - 1]["seconds"]
                if name == "expired.png":
                    self.assertGreaterEqual(delay, 3)
                    self.assertLess(delay, 5)
                else:
                    self.assertLess(delay, 1)
            self.assertEqual(frames["paused-expired.png"]["wait_for_change"]["from"], "expired.png")
            events = [a.get("value", a.get("name")) for a in actions if a["type"] in ("key", "screenshot")]
            self.assertEqual(events[events.index("resumed-expired.png") + 1:],
                             ["Home", "Return", "reply.png", "learn.png", "Return", "confined.png", "F5", "jail.png"])

    def test_guard_admission_reads_the_orrery_letter_when_installed(self):
        for profile in ui.PROFILES:
            run = ui.build_arrest_scenario(profile, orrery=True)
            ui.oblivion_compat.validate_scenario_manifest(run)
            shots = [a for a in run["actions"] if a["type"] == "screenshot"]
            self.assertEqual([a["name"] for a in shots[-6:]],
                             ["learn.png", "letter.png", "confined.png", "orrery.png", "destination.png", "jail.png"])
            self.assertEqual(shots[-4]["wait_for_change"]["from"], "letter.png")

    def test_arrest_requires_jail_and_the_corresponding_property_transfer(self):
        base = "content:oblivion.esm:"
        pick = dict(base=base + "00000a", count=1)
        gold = dict(base=base + "00000f", count=900)
        player = dict(cell=base + "02898e", actor_values={"pc_misc_stat.4": 250}, inventory=[pick])
        arrest = dict(authority=base + "028c83", transaction=1, assessed_fine=250, confiscation_committed=True,
                      fine_committed=False, transition_committed=True)
        jail = dict(evidence=base + "02b7b2", transaction=1, remaining_hours=48, release_committed=False)
        chest = dict(key=jail["evidence"], inventory=[gold, dict(pick, count=4)])
        crime = dict(arrests=[arrest], jails=[jail])
        lesson = dict(quest=ui.TUTORIAL, completed_stages=[5, 10, 140], stage=140)
        state = dict(player=player, native_crime=crime, references=[chest], quests=[lesson])
        ui.check_arrest_save(state)
        letter = dict(base="content:dlcorrery.esp:11b9fd", count=1)
        quest = dict(quest="content:dlcorrery.esp:11b9fb", stage=10, completed_stages=[10])
        bandits = [dict(key="content:dlcorrery.esp:" + actor_id, cell=base + cell, position=spawn, enabled=True)
                   for actor_id, (cell, spawn) in ui.ORRERY_BANDITS.items()]
        expansion = dict(state, quests=[lesson, quest], references=[chest, *bandits],
                         player=dict(player, inventory=[pick, letter]))
        ui.check_arrest_save(expansion, orrery=True)
        for missing in ("quests", "player", "references"):
            with self.assertRaises(ValueError):
                ui.check_arrest_save({**expansion, missing: state[missing]}, orrery=True)
        for change in (dict(enabled=False), dict(cell=player["cell"]), dict(position=(0, 0, 0))):
            with self.assertRaises(ValueError):
                ui.check_arrest_save(dict(expansion, references=[chest, *bandits[1:], dict(bandits[0], **change)]),
                                     orrery=True)
        for change in (dict(quests=[dict(lesson, stage=10)]), dict(player=dict(player, inventory=[])),
                       dict(references=[dict(chest, inventory=[gold])]),
                       dict(native_crime=dict(crime, arrests=[dict(arrest, fine_committed=True)])),
                       dict(native_crime=dict(crime, jails=[dict(jail, transaction=2)]))):
            with self.assertRaises(ValueError):
                ui.check_arrest_save({**state, **change})

    def test_release_activates_the_bed_twice_and_recovers_the_inventory_after_quickload(self):
        for profile in ui.PROFILES:
            run = ui.build_release_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            events = [a.get("value", a.get("name")) for a in run["actions"]
                      if a["type"] in ("key", "screenshot")]
            self.assertEqual(events[events.index("cancel.png") - 2:events.index("losses.png")],
                             ["Down", "Return", "cancel.png", "space", "retry.png", "Return", "Home"])
            self.assertLess(events.index("belongings.png"), events.index("F5"))
            self.assertLess(events.index("F9"), events.index("restored.png"))
            expanded = ui.build_release_scenario(profile, orrery=True)
            ui.oblivion_compat.validate_scenario_manifest(expanded)
            steps = [a.get("value", a.get("name")) for a in expanded["actions"]
                     if a["type"] in ("key", "screenshot")]
            self.assertEqual(steps[-6:], ["restored.png", "Tab", "j", "orrery.png", "Return", "destination.png"])

    def test_release_checks_property_sentence_time_and_penalties(self):
        skills = ("armorer athletics blade block blunt handtohand heavyarmor alchemy alteration conjuration "
                  "destruction illusion mysticism restoration acrobatics lightarmor marksman mercantile "
                  "security sneak speechcraft").split()
        stats = {k + ".base": 25 for k in skills}
        stats.update({"pc_misc_stat.0": 2})
        pick = dict(base="pick", count=1)
        chest = dict(key="evidence", inventory=[dict(pick, count=4)])
        jail = dict(transaction=1, evidence=chest["key"], remaining_hours=48)
        day = dict(year=433, month=7, day=27, hour=12.125)
        player = dict(cell="content:oblivion.esm:000844", inventory=[pick], actor_values=stats)
        start = dict(clock=day, player=player, references=[chest], native_crime=dict(jails=[jail]))
        released = dict(jail, remaining_hours=0, property_committed=True, release_committed=True,
                        time_penalty_committed=True, skill_penalty_committed=True)
        freed = dict(player, inventory=[dict(pick, count=5)], actor_values={**stats, "blade.base": 23})
        end = dict(clock=dict(day, day=29), player=freed, references=[dict(chest, inventory=[])],
                   native_crime=dict(jails=[released]))
        log = "served sentence hours=48 penalties=1"
        self.assertEqual(ui.check_release_save(start, end, log)["losses"], {"blade": 2})
        for change in (dict(clock=day), dict(references=[chest]), dict(player=dict(freed, inventory=[pick])),
                       dict(player=dict(freed, actor_values=stats)),
                       dict(native_crime=dict(jails=[dict(released, skill_penalty_committed=False)]))):
            with self.assertRaises(ValueError):
                ui.check_release_save(start, {**end, **change}, log)
        with self.assertRaises(ValueError):
            ui.check_release_save(start, end, log + "\n" + log)

    def test_bow_poison_is_declined_then_applied_before_saving_hotkeys(self):
        for profile in ui.PROFILES:
            run = ui.build_hotkey_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            events = [a.get("value", a.get("name")) for a in run["actions"]
                      if a["type"] in ("key", "gamepad_button", "screenshot")]
            self.assertEqual(events[events.index("lesson.png"):events.index("blade.png")],
                             ["lesson.png", "Return", "F2", "Right", "Home", "Return", "Down", "bow.png",
                              "y", "wheel.png", "a", "bound.png", "b", "Down", "2", "Tab", "2"])
            self.assertEqual(events[events.index("resumed-question.png")+1:events.index("accept.png")],
                             ["Return", "cancel.png", "Home", "Return", "Up", "Return"])
            self.assertLess(events.index("twice.png"), events.index("F5"))
            self.assertLess(events.index("F9"), events.index("rewheel.png"))
            self.assertEqual(events[events.index("rewheel.png")+1:],
                             ["dpad_right", "choice.png", "dpad_right", "magicchoice.png", "b", "b",
                              "2", "blade2.png", "1", "bow2.png"])

    def test_hotkey_save_requires_one_coating_and_matching_equipment_and_spell_keys(self):
        def record(name, entries):
            body = b"".join(tag + struct.pack("<I", len(value)) + value for tag, value in entries)
            return name + struct.pack("<III", len(body), 0, 0) + body

        def keys(power=0x47adf, file=1):
            fields = []
            for kind, form in ((0, 0x25231), (0, 0x19171), (1, power)):
                fields.extend([(b"TYPE", struct.pack("<I", kind)), (b"ID__", struct.pack("<BII", 3, form, file))])
            return record(b"TES3", [(b"MAST", b"builtin.omwscripts\0"), (b"MAST", b"Oblivion.esm\0")]) + record(b"KEYS", fields)

        def item(form, slot, key, count=1, poison=None):
            return dict(base="content:oblivion.esm:" + form, equipped_slots=slot, hotkey=key,
                        count=count, weapon_poison=poison)

        inventory = [item("025231", 65536, 0, poison="content:oblivion.esm:08dc73"), item("019171", 0, 1),
                     item("017829", 131072, -1, 17), item("08dc73", 0, -1, 2)]
        state = {"player": {"inventory": inventory}}
        ui.check_hotkey_save(state, keys(), ui.COATING)
        for data, log in ((keys(3), ui.COATING), (keys(file=0), ui.COATING), (keys(), ui.COATING * 2), (keys(), "")):
            with self.assertRaises(ValueError):
                ui.check_hotkey_save(state, data, log)
        for bad in ({"weapon_poison": None}, {"hotkey": 2}, {"equipped_slots": 0}, {"count": 2}):
            items = [{**inventory[0], **bad}, *inventory[1:]]
            with self.assertRaises(ValueError):
                ui.check_hotkey_save({"player": {"inventory": items}}, keys(), ui.COATING)

    def test_harvest_opens_the_offer_before_journal_navigation_and_reload(self):
        for profile, (width, height, _) in ui.PROFILES.items():
            actions = ui.build_harvest_scenario(profile)["actions"]
            events = [a.get("value", a.get("name")) for a in actions
                      if a["type"] in ("key", "type", "screenshot")]
            self.assertEqual(events[events.index("plant.png") + 1:events.index("picked.png")], ["space"])
            self.assertEqual(events[events.index("resumed-picked.png") + 1:events.index("back.png")],
                             ["Down", "Return", "gathered.png", "j", "note.png", "Right", "Home",
                              "current.png", "Return", "active.png", "BackSpace"])
            self.assertEqual(events[-4:], ["F5", "F9", "j", "restored.png"])
            self.assertEqual(actions[-1]["wait_for_match"]["from"], "note.png")
            for a in actions:
                if "wait_for_change" in a:
                    left, top, right, bottom = a["wait_for_change"]["box"]
                    self.assertTrue(0 <= left < right <= width and 0 <= top < bottom <= height)

    def test_harvest_requires_a_new_dated_active_quest_plant_stat_and_ingredient(self):
        base = "content:oblivion.esm:"
        plant = {"key": base + "06f1b8", "enabled": False, "deleted": False, "custom_state": {"harvested": True}}
        player = {"inventory": [{"base": base + "04e940", "count": 1}], "actor_values": {"pc_misc_stat.27": 1}}
        key = base + "04e936"
        quest = {"quest": key, "stage": 10, "completed_stages": [10]}
        state = {"references": [plant], "player": player, "quests": [quest]}
        dates = {(key, 10, 0): (27, 7, 433)}
        ui.check_harvest_save(state, (key, dates))
        for bad in ({"references": [dict(plant, enabled=True)]}, {"references": [dict(plant, custom_state={})]},
                    {"player": dict(player, actor_values={})}, {"player": dict(player, inventory=[])},
                    {"quests": [dict(quest, stage=20)]}):
            with self.assertRaises(ValueError):
                ui.check_harvest_save({**state, **bad}, (key, dates))
        for journal in (("", dates), (key, {}), (key, {(key, 10, 0): (28, 7, 433)})):
            with self.assertRaises(ValueError):
                ui.check_harvest_save(state, journal)

    def test_workshop_uses_both_selectors_and_reopens_the_finished_equipment(self):
        for profile in ui.PROFILES:
            actions = ui.build_workshop_scenario(profile)["actions"]
            events = [a.get("value", a.get("name")) for a in actions
                      if a["type"] in ("key", "type", "screenshot")]
            self.assertLess(events.index("second.png"), events.index("recipe.png"))
            self.assertEqual(events[:events.index("spent.png")].count("c"), 3)
            self.assertLess(events.index("spent.png"), events.index("showenchantment"))
            self.assertLess(events.index("gem.png"), events.index("settings.png"))
            self.assertLess(events.index("created.png"), events.index("F5"))
            self.assertEqual(events[events.index("created.png") + 1:events.index("weapons.png")],
                             ["F2", "Left", "Left", "Home"])
            self.assertEqual(events[events.index("F9") + 1:events.index("loaded.png")], ["F2", "Right", "Home"])
            self.assertEqual(events[-1], "brews.png")

    def test_workshop_requires_three_potions_a_charged_weapon_and_material_debits(self):
        def generated(index):
            return b"\x04" + index.to_bytes(8, "little")

        potions = [{b"NAME": generated(0), b"FNAM": b"Restore Fatigue\0", b"ENID": b"REFA"}]
        records = {
            b"ENCH": {b"NAME": generated(1), b"ENID": b"FIDG", b"ENDT": struct.pack("<4I", 1, 3, 150, 0)},
            b"WEAP": {b"NAME": generated(2), b"FNAM": b"Fire Damage\0", b"ENAM": generated(1)}}
        log = "Oblivion item enchanted: id=Generated:0x2 charge=150 cost=3 gold=30 effects=1 sigil=0\n"
        gold = {"base": "content:oblivion.esm:00000f", "count": 4970}
        mortar = {"base": "content:oblivion.esm:0105e3", "count": 1}
        pots = {"base": "dynamic:shared-item:0000000000000001", "count": 3}
        dagger = {"base": "dynamic:shared-item:0000000000000003", "charge": 150, "count": 1}
        player = {"inventory": [gold, mortar, pots, dagger], "actor_values": {"pc_misc_stat.12": 3}}
        self.assertEqual(ui.check_workshop_save(log, {"player": player}, records, potions)["price"], 30)
        finer = {**potions[0], b"NAME": generated(3)}
        extra = {"base": "dynamic:shared-item:0000000000000004", "count": 1}
        split = dict(player, inventory=[gold, mortar, dict(pots, count=2), extra, dagger])
        self.assertEqual(ui.check_workshop_save(log, {"player": split}, records, [*potions, finer])["doses"], 3)
        with self.assertRaises(ValueError):
            ui.check_workshop_save(log, {"player": split}, records, [*potions, {**finer, b"ENID": b"REHE"}])
        for receipt in (log * 2, log.replace("gold=30", "gold=100"), log.replace("cost=3", "cost=4")):
            with self.assertRaises(ValueError):
                ui.check_workshop_save(receipt, {"player": player}, records, potions)
        for changes in ({"actor_values": {}}, {"inventory": [gold, mortar, dict(pots, count=2), dagger]},
                        {"inventory": [gold, mortar, pots, dict(dagger, charge=0)]},
                        {"inventory": [gold, mortar, pots, dagger, {"base": "content:oblivion.esm:0382d1", "count": 1}]}):
            with self.assertRaises(ValueError):
                ui.check_workshop_save(log, {"player": {**player, **changes}}, records, potions)

    def test_pause_waits_for_presented_frames_above_and_below_the_overlay(self):
        for profile, (width, height, _) in ui.PROFILES.items():
            run, _, capture, pause = ui._inventory_session(profile, "pause")
            capture("menu")
            pause("menu")
            base, paused, resumed = [a for a in run["actions"] if a["type"] == "screenshot"]
            for old, new in ((base, paused), (paused, resumed)):
                self.assertTrue(new["abort_on_failure"])
                self.assertGreater(new["wait_for_image_seconds"], 0)
                self.assertEqual(new["wait_for_change"]["from"], old["name"])
                left, top, right, bottom = new["wait_for_change"]["box"]
                self.assertEqual(left + right, width)
                self.assertTrue(0 <= left < right <= width and 0 <= top < bottom <= height)

    def test_riding_uses_the_horse_and_keeps_the_map_until_pause_is_dismissed(self):
        for profile in ui.PROFILES:
            actions = ui.build_riding_scenario(profile)["actions"]
            keys = [a["value"] for a in actions if a["type"] == "key"]
            self.assertEqual(keys[keys.index("space"):],
                             ["space", "r", "F2", "Tab", "F4", "Right", "Home", "Escape", "Escape",
                              "Tab", "F5", "F9", "space"])

    def test_riding_requires_an_owned_horse_and_matching_saddle_and_heading(self):
        horse = {"key": "content:oblivion.esm:03f6fd", "owner": "content:oblivion.esm:000007",
                 "position": [5, 3, 10, 0, 0, .78], "cell": "exterior"}
        player = {"position": [5, 3, 58, 0, 0, .78], "cell": "exterior", "actor_values": {}}
        link = {"rider": "dynamic:player:0000000000000001", "horse": horse["key"], "mounted": True,
                "last_ridden": horse["key"]}
        state = {"references": [horse], "player": player, "mounts": [dict(link, rider="npc"), link]}
        ui.check_riding_save(state)
        marker = {"key": "content:oblivion.esm:09de88", "position": [5, 3, 4]}
        trip = dict(state, references=[horse, marker])
        ui.check_stables_save(trip)
        marker["position"] = [10, 3, 4]
        with self.assertRaises(ValueError):
            ui.check_stables_save(trip)
        with self.assertRaises(ValueError):
            ui.check_riding_save(dict(state, mounts=[dict(link, mounted=False)]))
        with self.assertRaises(ValueError):
            ui.check_riding_save(dict(state, references=[dict(horse, owner="null")]))
        for axis in (0, 2, 3, 5):
            position = player["position"].copy()
            position[axis] -= 80
            with self.assertRaises(ValueError):
                ui.check_riding_save(dict(state, player=dict(player, position=position)))

    def test_castle_travel_distinguishes_the_horse_marker_from_the_castle(self):
        base = "content:oblivion.esm:"
        player = {"position": [20, 9, 10], "cell": "castle", "actor_values": {}}
        horse = {"key": base + "03f6fd", "owner": base + "000007", "position": [11, 12, 8], "cell": "road"}
        link = {"rider": "dynamic:player:0000000000000001", "horse": horse["key"], "mounted": False,
                "last_ridden": horse["key"]}
        state = {"references": [horse, {"key": base + "098352", "position": [20, 9, 9]},
                                {"key": base + "0545d4", "position": [11, 12, 8]}],
                 "mounts": [link], "player": player}
        ui.check_castle_save(state)
        with self.assertRaises(ValueError):
            ui.check_castle_save(dict(state, mounts=[dict(link, mounted=True)]))
        with self.assertRaises(ValueError):
            ui.check_castle_save(dict(state, player=dict(player, cell="road")))
        horse["position"] = [20, 9, 10]
        with self.assertRaises(ValueError):
            ui.check_castle_save(state)

    def test_horse_notice_distinguishes_city_and_rural_destinations(self):
        for city in (True, False):
            with mock.patch.object(ui, "_hud_notice_ink", side_effect=[.12, .10 if city else .01]):
                ui._check_trip_notice(None, city)
            for head, tail in ((0, .10), (.12, .01 if city else .10)):
                with mock.patch.object(ui, "_hud_notice_ink", side_effect=[head, tail]), self.assertRaises(ValueError):
                    ui._check_trip_notice(None, city)

    def test_castle_click_follows_the_left_hand_map_and_preserves_the_travel_prompt(self):
        for profile, (w, h, _) in ui.PROFILES.items():
            actions = ui.build_castle_scenario(profile)["actions"]
            click, = (a for a in actions if a["type"] == "mouse_move_absolute")
            self.assertLess(click["x"], w)
            self.assertLess(click["y"], h)
            keys = [a["value"] for a in actions if a["type"] == "key"]
            self.assertEqual(keys, ["F4", "Right", "Home", "Escape", "Escape", "Return", "F5", "F9"])
            self.assertEqual(actions[-1]["wait_for_match"]["from"], "street.png")
            trip = ui.build_stables_scenario(profile)
            self.assertIn("autosave = false", next(f["content"] for f in trip["files"]
                                                    if f["path"] == "config/settings.cfg"))
            stable = trip["actions"]
            self.assertEqual([a["name"] for a in stable if a["type"] == "screenshot"][:3],
                             ["mounted.png", "disabled.png", "enabled.png"])
            outdoor, = (a for a in stable if a["type"] == "mouse_move_absolute" and a["x"] > 8)
            self.assertLess(outdoor["x"], click["x"])
            self.assertLess(outdoor["y"], click["y"])
            self.assertTrue(any("Grateful" in a.get("pattern", "") for a in stable))

    def test_lock_requires_the_keeper_in_front_and_both_picks_in_the_slot(self):
        bolt, keeper = 125, 85

        def crop(name, region, centered):
            self.assertTrue(centered)
            if region[0] < 0:
                return name
            gray = bolt if region[0] == 240 else keeper
            area = mock.Mock(width=10, height=2)
            area.getcolors.return_value = [(20, gray)]
            return mock.Mock(convert=mock.Mock(return_value=area))

        with mock.patch.object(ui, "_difference", side_effect=[6, 8]):
            self.assertEqual(ui._check_lock_mechanism(crop), {"keeper": 40, "moved": 6, "skeleton": 8})
        for changes in ([0], [6, 0]):
            with mock.patch.object(ui, "_difference", side_effect=changes), self.assertRaisesRegex(ValueError, "pick"):
                ui._check_lock_mechanism(crop)
        keeper = 168
        with self.assertRaisesRegex(ValueError, "keeper"):
            ui._check_lock_mechanism(crop)

    def test_exploration_checks_real_lock_attempts_and_waits_for_breath(self):
        for profile in ui.PROFILES:
            actions = ui.build_exploration_scenario(profile)["actions"]
            auto, = [a for a in actions if a["type"] == "repeat_until_log"]
            self.assertTrue(auto["after_start"])
            self.assertIn("result=lockpick_auto_opened", auto["pattern"])
            self.assertEqual(auto["actions"][0], {"type": "gamepad_button", "value": "x"})
            dive = next(i for i, a in enumerate(actions) if "menu=breathmenu " in a.get("pattern", ""))
            frames = [a["name"] for a in actions[dive:] if a["type"] == "screenshot"]
            self.assertEqual(frames, ["swim.png", "dive.png", "air.png"])

    def test_breath_meter_ignores_sky_and_counts_fill_under_the_rim(self):
        sky, rim, fill = (137, 183, 232), (233, 233, 147), (0, 182, 198)
        frame = mock.Mock(width=4, height=2)
        frame.load.return_value = {(x, y): sky for x in range(4) for y in range(2)}
        self.assertEqual(ui._breath_fill(frame), 0)
        frame.load.return_value.update({(1, 0): rim, (1, 1): fill, (2, 0): rim, (2, 1): (32, 46, 53)})
        self.assertEqual(ui._breath_fill(frame), 1)

    def test_skeleton_key_must_unlock_the_chest_without_consuming_a_pick(self):
        lock = {"key": "content:oblivion.esm:094023", "lock_level": 0,
                "custom_state": {"unlocked_with_lockpick": True}}
        picks = {"base": "content:oblivion.esm:00000a", "count": 50}
        key = {"base": "content:oblivion.esm:00000b", "count": 1}
        player = {"actor_values": {"pc_misc_stat.8": 1}, "inventory": [key, picks]}
        state = {"player": player, "references": [lock]}
        ui.check_exploration_save(state)
        with self.assertRaises(ValueError):
            ui.check_exploration_save(dict(state, references=[dict(lock, lock_level=20)]))
        for change in ({"actor_values": {}}, {"inventory": [picks]}, {"inventory": [key, dict(picks, count=49)]}):
            with self.assertRaises(ValueError):
                ui.check_exploration_save(dict(state, player={**player, **change}))

    def test_altar_opens_both_editors_and_reloads_the_created_spell(self):
        for profile in ui.PROFILES:
            run = ui.build_altar_scenario(profile)
            events = [a.get("value", a.get("name")) for a in run["actions"]
                      if a["type"] in ("type", "screenshot")]
            self.assertLess(events.index("selected.png"), events.index("Fire Shield"))
            self.assertLess(events.index("created.png"), events.index("showspellmaking"))
            self.assertLess(events.index("added.png"), events.index("edit.png"))
            self.assertLess(events.index("review.png"), events.index("Restore Health"))
            self.assertEqual(events[-3:], ["made.png", "spellbook.png", "loaded.png"])

    def test_altar_requires_saved_effects_equipped_pants_and_one_payment(self):
        def generated(index):
            return b"\x04" + index.to_bytes(8, "little")

        spell = {b"NAME": generated(2), b"FNAM": b"Restore Health\0", b"ENID": b"REHE",
                 b"ENAM": struct.pack("<5I", 1, 1, 1, 4, 4)}
        pants = {b"NAME": generated(1), b"FNAM": b"Fire Shield\0", b"ENAM": generated(0)}
        enchantment = {b"NAME": generated(0), b"ENID": b"FISH"}
        records = {b"SPEL": spell, b"CLOT": pants, b"ENCH": enchantment}
        gold = {"base": "content:oblivion.esm:00000f", "count": 4979}
        worn = {"base": "dynamic:shared-item:0000000000000002", "count": 1, "equipped_slots": 8}
        state = {"player": {"inventory": [gold, worn]},
                 "player_spell_overrides": {"dynamic:shared-item:0000000000000003": True}}
        ui.check_altar_save(state, records)
        for change in ({b"CLOT": {**pants, b"ENAM": generated(3)}}, {b"SPEL": {**spell, b"ENAM": b""}},
                       {b"ENCH": {**enchantment, b"ENID": b"FIDG"}}):
            with self.assertRaises(ValueError):
                ui.check_altar_save(state, {**records, **change})
        for inventory in ([gold, dict(worn, equipped_slots=0)], [worn, dict(gold, count=5000)],
                          [gold, worn, {"base": "content:oblivion.esm:042057", "count": 1}]):
            with self.assertRaises(ValueError):
                ui.check_altar_save(dict(state, player={"inventory": inventory}), records)

    def test_orrery_offer_follows_persuasion_and_alchemy_before_saving_or_enchanting(self):
        for profile in ui.PROFILES:
            for build, after, next_input in ((ui.build_workshop_scenario, "back.png", "showenchantment"),
                                             (ui.build_spell_shop_scenario, "world.png", "F5")):
                run = build(profile, orrery=True)
                ui.oblivion_compat.validate_scenario_manifest(run)
                events = [a.get("value", a.get("name")) for a in run["actions"]
                          if a["type"] in ("key", "screenshot", "type")]
                offer = events.index("letter.png")
                self.assertEqual(events[offer - 1:offer + 3], ["Home", "letter.png", "Return", after])
                self.assertLess(offer, events.index(next_input))
                frame, = (a for a in run["actions"] if a.get("name") == after)
                self.assertEqual(frame["wait_for_change"]["from"], "letter.png")
                self.assertFalse(any(a.get("name") == "letter.png" for a in build(profile)["actions"]))

    def test_spell_shop_plays_a_round_declines_buys_and_reopens(self):
        for profile in ui.PROFILES:
            run = ui.build_spell_shop_scenario(profile)
            observer, = [f["content"].format() for f in run["files"] if f["path"].endswith("observe_service.lua")]
            self.assertIn("ui.approachMerchant(0x1fbac)", observer)
            actions = run["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["set GameHour to 12", "player.additem f 5000", "player.moveto 1fbac 0 -96 0"])
            frames = [a["name"] for a in actions if a["type"] == "screenshot"]
            start = frames.index("resumed-round.png") + 1
            self.assertEqual(frames[start:start+4], [f"wedge-{n}.png" for n in range(1, 5)])
            self.assertEqual(frames[-4:], ["declined.png", "bought.png", "world.png", "reloaded.png"])
            self.assertEqual(sum(a["type"] == "repeat_until_log" for a in actions), 2)

    def test_spell_shop_uses_the_quoted_price_and_checks_the_joke(self):
        spell = "content:oblivion.esm:0a9789"
        gold = {"base": "content:oblivion.esm:00000f", "count": 4689}
        player = {"inventory": [gold], "actor_values": {"pc_misc_stat.25": 1}}
        state = {"player": player, "player_spell_overrides": {spell: True}}
        log = f"TES4 spell purchase: spell={spell} price=311\n"
        self.assertEqual(ui.check_spell_purchase(log, state), 311)
        for wrong in ("", log * 2, log.replace("311", "300")):
            with self.assertRaises(ValueError):
                ui.check_spell_purchase(wrong, state)
        for change in ({"player_spell_overrides": {}}, {"player": dict(player, actor_values={})}):
            with self.assertRaises(ValueError):
                ui.check_spell_purchase(log, {**state, **change})

    def test_custom_class_and_advancement_survive_two_separate_reloads(self):
        for profile in ui.PROFILES:
            run = ui.build_progression_scenario(profile)
            self.assertEqual(run["environment"]["OPENMW_OBLIVION_UI_SAFE_ZONE"], "1")
            self.assertTrue(run["sdl_xvfb_input"])
            actions = run["actions"]
            events = [a.get("value", a.get("name")) for a in actions
                      if a["type"] in ("screenshot", "gamepad_button", "key")]
            self.assertEqual(events.count("F5"), 2)
            self.assertEqual(events.count("F9"), 2)
            self.assertLess(events.index("eighth.png"), events.index("F5"))
            self.assertLess(events.index("F9"), events.index("book.png"))
            self.assertEqual(events[events.index("book.png"):events.index("back.png") + 1],
                             ["book.png", "a", "read.png", "b", "perk.png", "start", "paused-perk.png",
                              "start", "resumed-perk.png", "a", "back.png"])
            self.assertEqual(events[-10:], ["6", "increases.png", "Return", "F1", "stats.png", "Tab",
                                            "F5", "F9", "F1", "loaded.png"])
            waits = [actions[i + 1]["pattern"] for i, a in enumerate(actions) if a.get("value") == "F9"]
            self.assertEqual([pattern.count("'Quicksave' is saved") for pattern in waits], [1, 2])
            self.assertTrue(all(pattern.endswith(ui.HUD) for pattern in waits))

    def test_advancement_requires_the_selected_class_attributes_major_skills_and_book(self):
        values = {skill + ".base": 30 for skill in
                  ("alteration", "conjuration", "destruction", "illusion", "mysticism", "restoration")}
        values.update({"level": 2, "agility.base": 50, "intelligence.base": 50, "willpower.base": 31,
                       "endurance.base": 41, "speechcraft.base": 25, "alchemy.base": 40})
        player = {"class": "dynamic:player-class:1", "actor_values": values,
                  "awarded_skill_books": ["content:oblivion.esm:02454b"]}
        ui.check_progression_save({"player": player})
        for key in values:
            with self.subTest(key=key), self.assertRaises(ValueError):
                ui.check_progression_save({"player": dict(player, actor_values={**values, key: values[key] - 1})})
        for change in ({"class": "null"}, {"awarded_skill_books": []}):
            with self.assertRaises(ValueError):
                ui.check_progression_save({"player": {**player, **change}})

    def test_merchant_visit_repeats_the_offer_and_reopens_the_shop_after_loading(self):
        for profile in ui.PROFILES:
            run = ui.build_service_scenario(profile)
            self.assertTrue(run["sdl_xvfb_input"])
            actions = run["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["set GameHour to 12", "player.additem f 5000", "coc ChorrolFireAndSteel"])
            self.assertNotIn("command", [a["type"] for a in actions])
            observer, = [f["content"].format() for f in run["files"] if f["path"].endswith("observe_service.lua")]
            self.assertIn("ui.approachMerchant(0x234fc)", observer)
            self.assertIn("function ui.approachMerchant(id)", observer)
            self.assertEqual(sum("training purchased" in a.get("pattern", "") for a in actions), 5)
            shots = [a["name"] for a in actions if a["type"] == "screenshot"]
            for name in ("haggle", "quantity", "decline", "repair", "lesson", "limit"):
                i = shots.index(name + ".png")
                self.assertEqual(shots[i+1:i+3], [f"paused-{name}.png", f"resumed-{name}.png"])
            self.assertLess(shots.index("declined.png"), shots.index("again.png"))
            self.assertEqual(shots[-1], "reloaded.png")
            save, load = [i for i, a in enumerate(actions) if a.get("value") in ("F5", "F9")]
            self.assertLess(save, load)
            self.assertTrue(actions[load + 1]["after_start"])

    def test_merchant_check_rejects_duplicate_payment_restocking_and_missed_lessons(self):
        purchase = ("TES4 merchant trade committed: merchant=content:oblivion.esm:0234fc "
                    "chest=content:oblivion.esm:024c4b item=content:oblivion.esm:017829 count=270 gold=540 buying=true\n")
        log = purchase + "".join(f"TES4 training purchased: skill=12 base={n+5} lessons={n} cost={40+10*n}\n"
                                 for n in range(1, 6))
        arrows = {"base": "content:oblivion.esm:017829", "count": 270}
        gold = {"base": "content:oblivion.esm:00000f", "count": 4110}
        stock = {"key": "content:oblivion.esm:024c4b", "inventory": []}
        state = {"references": [stock], "player": {"inventory": [arrows, gold],
                 "actor_values": {"pc_training_count": 5, "skill_advances.12": 5}}}
        self.assertEqual(ui.check_merchant_save(log, state)["gold"], 4110)
        for changed in (purchase + log, log.replace("lessons=4", "lessons=3"), log.replace("gold=540", "gold=530")):
            with self.assertRaises(ValueError):
                ui.check_merchant_save(changed, state)
        stock["inventory"].append(arrows)
        with self.assertRaises(ValueError):
            ui.check_merchant_save(log, state)

    def test_consumption_replay_uses_equipment_both_doses_food_and_one_cast(self):
        for profile in ui.PROFILES:
            run = ui.build_consumption_scenario(profile)
            actions = run["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"], [
                "player.additem 80578 1", "player.additem 92ef 2", "player.additem 33686 3", "player.additem 888dc 1"])
            self.assertEqual([a["value"] for a in actions if a["type"] == "key"
                              and a["value"] in {"c", "F5", "F9"}], ["c", "F5", "F9"])
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"], [
                name + ".png" for name in ("ring", "worn", "bottles", "doses", "food", "eaten", "scroll",
                                           "cast", "combined", "restored", "sources")])
            receipts = [a["pattern"] for a in actions if a["type"] == "wait_log"]
            self.assertTrue(any(r.count("0092ef") == 2 for r in receipts))
            self.assertTrue(any("033686 magnitude=5 duration=1" in r for r in receipts))

    def test_consumption_save_requires_stacks_equipment_and_separate_applications(self):
        base = "content:oblivion.esm:"
        ring = {"base": base + "080578", "count": 1, "equipped_slots": 64}
        meat = {"base": base + "033686", "count": 2}
        bottle = {"source": base + "0092ef", "origin": 0, "application": 1, "duration": 60, "elapsed": 5,
                  "magnitude": 50, "code": int.from_bytes(b"FOHE", "little"), "actor_value": 8}
        scroll = dict(bottle, source=base + "0888dc", origin=3, application=3, elapsed=2, magnitude=60)
        live = [bottle, dict(bottle, application=2), scroll]

        def check(items, effects):
            ui.check_consumption_save({"player": {"inventory": items}, "native_actor_values": [
                {"actor": "dynamic:player:0000000000000001", "timed_magic": effects}]})

        check([ring, meat], live)
        for invalid in ([dict(ring, equipped_slots=0), meat], [ring, dict(meat, count=3)],
                        [ring, meat, {"base": base + "0888dc", "count": 1}]):
            with self.assertRaises(ValueError):
                check(invalid, live)
        for invalid in (live[1:], [bottle, bottle, scroll], [*live[:2], dict(scroll, elapsed=60)],
                        [*live[:2], dict(scroll, actor_value=9)], [*live[:2], dict(scroll, magnitude=59)]):
            with self.assertRaises(ValueError):
                check([ring, meat], invalid)

    def test_potion_limit_compares_doses_across_an_inventory_visit(self):
        for profile in ui.PROFILES:
            actions = ui.build_potion_limit_scenario(profile)["actions"]
            waits = [a["pattern"] for a in actions if a["type"] == "wait_log" and "messagemenu" in a["pattern"]]
            self.assertEqual([w.count("messagemenu") for w in waits], [1, 2])
            steps = [a.get("value", a.get("name")) for a in actions if a["type"] in ("key", "screenshot")]
            self.assertEqual(steps[steps.index("bottle.png") + 1:steps.index("limit.png")],
                             4 * ["Return"] + ["four.png", "Return"])
            self.assertEqual(steps[steps.index("limit.png") + 1:steps.index("health.png")],
                             ["Return", "dismissed.png", "Tab", "timers.png", "F2", "End"])
            self.assertEqual(steps[steps.index("health.png") + 1:steps.index("again.png")],
                             (["Return", "allowed.png"] if profile != "standard" else []) + ["Return"])

    def test_potion_limit_checks_distinct_sources_and_rejected_drinks(self):
        mead = "content:oblivion.esm:07fc0f"
        health = "content:oblivion.esm:0092ef"
        for mixed in (False, True):
            live = []
            stock = []
            for source, doses, values in ((mead, 4 if mixed else 0, [(1, 1), (2, 1)]),
                                           (health, 1 if mixed else 4, [(8, 50)])):
                stock.append({"base": source, "count": 8 - doses})
                for _ in range(doses):
                    application = len(live) + 1
                    for av, amount in values:
                        live.append({"source": source, "application": application, "actor_value": av,
                                     "magnitude": amount, "origin": 0, "elapsed": 3, "duration": 60})
            state = {"native_actor_values": [{"actor": "dynamic:player:1", "timed_magic": live}],
                     "player": {"inventory": stock}}
            ui.check_potion_limit_save(state, mixed)
            stock[-1]["count"] -= 1
            with self.assertRaisesRegex(ValueError, "bottle count"):
                ui.check_potion_limit_save(state, mixed)
            stock[-1]["count"] += 1
            live[-1]["application"] = live[0]["application"]
            with self.assertRaisesRegex(ValueError, "applications"):
                ui.check_potion_limit_save(state, mixed)

    def test_quest_drinks_acknowledge_or_select_the_new_quest_before_using_items(self):
        for profile in ui.PROFILES:
            run = ui.build_quest_drink_scenario(profile)
            inputs = [a.get("value", a.get("name")) for a in run["actions"] if a["type"] in ("key", "screenshot")]
            start = inputs.index("vintage.png")
            self.assertEqual(inputs[start + 1:inputs.index("world.png")],
                             (["Down"] if profile != "standard" else []) + ["Return"])
            for name in ("cure", "mead", "wine"):
                index = inputs.index(name + ".png")
                self.assertEqual(inputs[index + 1:index + 3], ["Return", name + "-used.png"])
            saved = inputs.index("F5")
            self.assertEqual(inputs[saved - 1:saved + 3], ["Tab", "F5", "F9", "reloaded.png"])
            ready, = (a["pattern"] for a in run["actions"] if "images=22 " in a.get("pattern", ""))
            load = "Loading saved game 'Quicksave'\n"
            four = "TES4 UI text check: menu=hudmainmenu labels=1 images=22 canvas=960x720\n"
            initial = load + "'Quicksave' is saved\n" + four
            self.assertNotRegex(initial + load, ready)
            self.assertRegex(initial + load + four, ready)

    def test_quest_drinks_require_selection_doses_and_separate_saved_sources(self):
        base = "content:oblivion.esm:"
        quest, wine, mead = (base + form for form in ("185fed", "185dcd", "07fc0f"))
        dates = {(quest, 10, 0): (27, 7, 433)}
        inventory = [{"base": base + form, "count": count} for form, count in
                     (("0977e4", 2), ("185dcd", 2), ("07fc0f", 2), ("0092ef", 3), ("03356a", 2))]
        effects = [{"source": source, "application": 1 if source == mead else 2,
                    "actor_value": av, "magnitude": value, "duration": seconds}
                   for source, av, value, seconds in ((mead, 1, 1, 60), (mead, 2, 1, 60), (wine, 1, 10, 120),
                                                       (wine, 3, 10, 120), (wine, 41, 1, 240))]
        actor = {"actor": "dynamic:player:1", "timed_magic": effects,
                 "values": [[0, v] for v in (0, -11, -1, -10)]}
        state = {"player": {"inventory": inventory}, "native_actor_values": [actor],
                 "quests": [{"quest": quest, "stage": 10, "completed_stages": [10]}],
                 "script_instances": [{"timed_effect": {"source": base + "0977e4", "remaining_seconds": .7}}]}
        ui.check_quest_drink_save(state, (quest, dates), True)
        ui.check_quest_drink_save(state, (ui.TUTORIAL, dates), False)
        for wrong in ((quest, {}), (ui.TUTORIAL, dates)):
            with self.assertRaises(ValueError):
                ui.check_quest_drink_save(state, wrong, True)
        for item, field, wrong in ((inventory[0], "count", 3), (effects[1], "application", 2),
                                   (effects[-1], "duration", 120), (actor, "timed_magic", effects[:-1])):
            with mock.patch.dict(item, {field: wrong}), self.assertRaises(ValueError):
                ui.check_quest_drink_save(state, (quest, dates), True)

    def test_scripted_ability_replay_waits_for_expiry_and_pauses_over_death(self):
        for profile in ui.PROFILES:
            actions = ui.build_ability_food_scenario(profile)["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["player.additem 4a863 3", "player.additem 5589a 4"])
            self.assertTrue(any("04b085@" in a.get("pattern", "") for a in actions))
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"],
                             [x + ".png" for x in ("heart", "strength", "expired", "control", "rapture",
                                                   "second", "overdose", "paused-overdose", "blocked",
                                                   "load-list", "confirm-load", "revived", "alive-pause", "alive")])
            self.assertEqual([a["value"] for a in actions if a["type"] == "key"][-9:],
                             ["Return", "Return", "Escape", "Escape", "Return", "Return", "Return",
                              "Escape", "Return"])
            self.assertTrue(any("native death callback:" in a.get("pattern", "")
                                and "Loading saved game 'Quicksave'" in a["pattern"] for a in actions))

    def test_scripted_ability_save_rejects_leaked_bonuses_lost_clocks_and_early_death(self):
        base, player = "content:oblivion.esm:", "dynamic:player:0000000000000001"
        food = "ingredient consumed: ingredient=" + base + "05589a\n"
        add = "ObScript: addspell actor=" + player + " spell=" + base
        before = "".join(add + key + "\n" for key in ("04b083", "04b084", "06a7ec", "055fea"))
        saved = before + food + "'Quicksave' is saved\n"
        death = "ObScript: messagebox text=\n" + food + "native death callback: id=1 actor=" + player + "\n"
        log = saved + food + death
        values = [[0, m] for m in (-10, -10, 0, -10, 10, 10, 10, 0, 0)]
        effects = [{"source": base + "055fea", "duration": 60, "elapsed": .3} for _ in range(7)]
        controllers = [{"unit": base + "055feb@oblivion.esm/effect/unit=0", "context": player}]
        state = {"native_actor_values": [{"actor": player, "timed_magic": effects, "values": values}],
                 "player": {"inventory": [{"base": base + "04a863", "count": 2}, {"base": base + "05589a", "count": 3}]},
                 "player_scripted_abilities": [base + "06a7ec"], "script_instances": controllers}
        ui.check_ability_food_save(log, state)
        for wrong in (before + log, saved + death + food, saved + food + death.replace(player, "npc")):
            with self.assertRaises(ValueError):
                ui.check_ability_food_save(wrong, state)
        controllers.append({"unit": base + "04b085@oblivion.esm/effect/unit=0", "context": player})
        with self.assertRaises(ValueError):
            ui.check_ability_food_save(log, state)
        controllers.pop()
        values[8][1] = 50
        with self.assertRaises(ValueError):
            ui.check_ability_food_save(log, state)
        values[8][1] = 0
        effects.pop()
        with self.assertRaises(ValueError):
            ui.check_ability_food_save(log, state)

    def test_scripted_food_replay_loads_a_pending_finish_event(self):
        for profile in ui.PROFILES:
            actions = ui.build_scripted_food_scenario(profile)["actions"]
            self.assertEqual([a["value"] for a in actions if a.get("value") in ("F5", "F9")], ["F5", "F9"])
            self.assertEqual(sum("ingredient consumed" in a.get("pattern", "") for a in actions), 3)
            self.assertTrue(any("009617" in a.get("pattern", "") for a in actions))
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"],
                             [name + ".png" for name in ("rat-before", "rat", "felldew-before", "felldew",
                                                          "apple-before", "apple", "first", "last", "damage")])

    def test_scripted_food_save_requires_two_timers_and_one_delayed_grant(self):
        base = "content:oblivion.esm:"
        player = "dynamic:player:0000000000000001"
        counts = {"013186": 2, "0918f0": 3, "026b08": 3}
        items = [{"base": base + form, "count": n} for form, n in counts.items()]
        effects = [{"timed_effect": {"source": base + form, "caster": player, "remaining_seconds": .75}}
                   for form in ("013186", "0918f0")]
        state = {"native_actor_values": [{"actor": player}], "player": {"inventory": items},
                 "script_instances": effects}
        loaded = "Loading saved game 'Quicksave'\n"
        finish = f"event=scripteffectfinish unit={base}0c4319\n"
        grant = f"ObScript: addspell actor={player} spell={base}009617\n"
        before = loaded + "'Quicksave' is saved\n" + finish + grant
        log = before + loaded + finish + grant
        ui.check_scripted_food_save(log, state)
        for wrong in (log + grant, log + finish, before + loaded + grant + finish, before + loaded,
                      loaded + finish + grant):
            with self.assertRaises(ValueError):
                ui.check_scripted_food_save(wrong, state)
        for field, value in (("remaining_seconds", 15), ("caster", ""), ("source", base + "026b08")):
            dose = effects[1]["timed_effect"]
            old, dose[field] = dose[field], value
            with self.assertRaises(ValueError):
                ui.check_scripted_food_save(log, state)
            dose[field] = old
        items[2]["count"] += 1
        with self.assertRaises(ValueError):
            ui.check_scripted_food_save(log, state)

    def test_wortcraft_replay_checks_each_dose_and_restores_the_sources(self):
        for profile in ui.PROFILES:
            run = ui.build_wortcraft_scenario(profile)
            actions = run["actions"]
            commands = [a["value"] for a in actions if a["type"] == "type"]
            self.assertEqual(commands[0], "player.setav alchemy 100")
            self.assertEqual(commands[-1], "player.setav alchemy 25")
            receipts = [a["pattern"] for a in actions
                        if a["type"] == "wait_log" and "ingredient consumed" in a["pattern"]]
            self.assertEqual(len(receipts), 6)
            self.assertEqual(receipts[1].count("0a7933"), 2)
            self.assertEqual([a["value"] for a in actions if a.get("value") in ("F5", "F9")], ["F5", "F9"])
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"],
                             [name + ".png" for name in ("ingredients", "used", "effects", "seeds",
                                                          "lowered", "restored")])

    def test_wortcraft_save_checks_resolved_targets_and_independent_doses(self):
        base = "content:oblivion.esm:"
        entries = [("0a7933", b"RSDI", 63, 30, 8)] * 2 + [
            ("033664", b"CHML", 46, 27, 7), ("033672", b"NEYE", 41, 9, 1),
            ("02ee72", b"FOAT", 6, 28, 7), ("0a792c", b"LGHT", 0, 82, 21)]
        doses = [{"source": base + form, "application": i, "origin": 6, "code": int.from_bytes(code, "little"),
                  "actor_value": av, "duration": duration, "elapsed": .1, "magnitude": amount}
                 for i, (form, code, av, duration, amount) in enumerate(entries, 1)]
        stacks = [{"base": base + form, "count": 1} for form, *_ in entries[1:]]
        state = {"player": {"inventory": stacks},
                 "native_actor_values": [{"actor": "dynamic:player:1", "timed_magic": doses}]}
        ui.check_wortcraft_save(state)
        for index, field, value in ((1, "application", 1), (0, "origin", 0), (1, "duration", 1), (1, "magnitude", 4),
                                    (3, "magnitude", 0), (5, "actor_value", 8), (5, "elapsed", 82)):
            with self.subTest(field=field, index=index):
                previous = doses[index][field]
                doses[index][field] = value
                with self.assertRaises(ValueError):
                    ui.check_wortcraft_save(state)
                doses[index][field] = previous
        stacks[0]["count"] = 2
        with self.assertRaisesRegex(ValueError, "stack"):
            ui.check_wortcraft_save(state)

    def test_power_replay_uses_two_casts_and_waits_for_their_separate_expiries(self):
        for profile in ui.PROFILES:
            actions = ui.build_magic_scenario(profile)["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["player.addspell 3beda", "player.addspell 47ae7", "player.addspell 22a6e"])
            self.assertEqual([a.get("value") for a in actions if a.get("value") in ("c", "F5", "F9")],
                             ["c", "c", "F5", "F9"])
            after = actions[next(i for i, a in enumerate(actions) if a.get("value") == "F9") + 1:]
            self.assertEqual([a["name"] for a in after if a["type"] == "screenshot"],
                             [s + ".png" for s in ("restored", "stacked", "strength", "detect", "five",
                                                   "remaining", "expired", "birthsign")])
            for count in (24, 14):
                wait, = (a for a in after if f"images={count} " in a.get("pattern", ""))
                self.assertTrue(wait["after_start"])

    def test_night_eye_requires_tinted_scenery_and_recovery_without_tinting_the_icons(self):
        region = mock.Mock(width=20, height=5)
        crop = mock.Mock(return_value=region)
        # Stock Night-Eye tint at unit intensity and at a clipped highlight.
        region.getcolors.return_value = [(90, (42, 100, 156)), (10, (107, 255, 255))]
        result = ui._check_night_eye(crop, [("sight", True)])
        self.assertAlmostEqual(result["sight-brightness"], 115.5)
        ui._check_effect_icons(crop, "wide", [("sight", 0)])
        with self.assertRaisesRegex(ValueError, "Night-Eye"):
            ui._check_night_eye(crop, [("expired", False)])
        for color in [(12, 28, 44), (69, 164, 255)]:
            region.getcolors.return_value = [(100, color)]
            with self.assertRaisesRegex(ValueError, "brightness"):
                ui._check_night_eye(crop, [("sight", True)])
        region.getcolors.return_value = [(100, (44, 44, 41))]
        ui._check_night_eye(crop, [("expired", False)])
        with self.assertRaisesRegex(ValueError, "Night-Eye"):
            ui._check_night_eye(crop, [("restored", True)])

    def test_power_save_requires_the_actual_applications_and_their_owners(self):
        base = "content:oblivion.esm:"
        sight, power = base + "03beda", base + "047ae7"

        def effect(spell, code, value, duration, magnitude):
            return {"source": spell, "code": int.from_bytes(code, "little"), "actor_value": value,
                    "elapsed": 5, "duration": duration, "magnitude": magnitude}

        effects = [effect(sight, b"NEYE", 41, 30, 1), effect(sight, b"DTCT", 58, 30, 100)]
        effects += [effect(power, b"FOAT", av, 60, 50) for av in (3, 0, 4, 5)] + [effect(power, b"FOHE", 8, 60, 25)]
        ability = {"spell": base + "022a6e", "effects": [[0, 0, 0, 10], [1, 0, 5, 10]]}
        player = {"actor": "dynamic:player:0000000000000001", "timed_magic": effects,
                  "passive_abilities": [ability], "used_powers": [{"spell": power}]}
        ui.check_magic_save({"native_actor_values": [player]})
        for change in ({"actor": "other"}, {"passive_abilities": []}, {"used_powers": []},
                       {"timed_magic": effects[:-1]}, {"timed_magic": [*effects, effects[-1]]},
                       {"timed_magic": [dict(effects[0], elapsed=30), *effects[1:]]},
                       {"timed_magic": [*effects[:-1], dict(effects[-1], magnitude=60)]},
                       {"timed_magic": [dict(effects[0], source=power), *effects[1:]]}):
            with self.assertRaises(ValueError):
                ui.check_magic_save({"native_actor_values": [{**player, **change}]})

    def test_tomes_use_the_active_slot_and_the_normal_learning_prompt(self):
        self.assertIsNone(ui.tome_index([]))
        self.assertIsNone(ui.tome_index(["Knights.esp"]))
        self.assertEqual(ui.tome_index(["DLCSpellTomes.esp"]), 1)
        index = ui.tome_index(["Knights.esp", "dlcspelltomes.ESP"])
        self.assertEqual(index, 2)
        for profile in ui.PROFILES:
            run = ui.build_tome_scenario(profile, index)
            actions = run["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["player.additem 020012ae 1", "player.additem 0200127c 1"])
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"],
                             [name + ".png" for name in ("tomes", "offer", "declined", "again", "added", "learned",
                                                        "effects-question", "effects", "magic", "restored", "reread")])
            keys = [a["value"] for a in actions if a["type"] == "key"]
            self.assertEqual(keys[keys.index("F5"):], ["F5", "F9", "F2", "Left", "Home", "Return"])
            waits = [a["pattern"] for a in actions if a["type"] == "wait_log"]
            self.assertTrue(any(p.count("0012ae") == 2 for p in waits))
            self.assertTrue(any("addspell" in p and "00120b" in p for p in waits))
            self.assertTrue(any("Quicksave" in p and "0012ae" in p for p in waits))
            self.assertTrue(any(a["type"] == "wait_log" and a["pattern"] == ui.HUD and a["after_start"]
                                for a in actions))

    def test_tome_must_own_the_saved_answer_and_grant_one_spell(self):
        spell = "content:dlcspelltomes.esp:00120b"
        book = {"base": "content:dlcspelltomes.esp:0012ae", "count": 1, "script_owner": "item"}
        script = {"unit": "content:dlcspelltomes.esp:00124f@unit", "context": "item", "locals": [{}, {"value": 1}]}
        state = {"player_spell_overrides": {spell: True}, "player": {"inventory": [book]}, "script_instances": [script]}
        grant = f"M7 ObScript: addspell actor=dynamic:player:01 spell={spell}\n"
        log = (grant + "M13 native book page: base=FormId:0x300127c first=1 pages=2\n"
               "'Quicksave' is saved\nLoading saved game 'Quicksave'\n"
               "M13 native book page: base=FormId:0x30012ae first=1 pages=1")
        ui.check_tome_save(log, state)
        for bad in (log.replace("pages=2", "pages=3"), log + "\n" + grant, log.replace(grant, ""),
                    log.replace("Loading saved game", ""), log.replace("0012ae", "00127c")):
            with self.assertRaises(ValueError):
                ui.check_tome_save(bad, state)
        for change in ({"player_spell_overrides": {spell: False}}, {"player": {"inventory": []}},
                       {"script_instances": [{**script, "context": "other"}]},
                       {"script_instances": [{**script, "locals": [{}, {"value": 0}]}]}):
            with self.assertRaises(ValueError):
                ui.check_tome_save(log, {**state, **change})

    def test_quest_items_acknowledge_the_script_and_reload_the_changed_flag(self):
        for profile in ui.PROFILES:
            actions = ui.build_quest_item_scenario(profile)["actions"]
            self.assertEqual([a["value"] for a in actions if a["type"] == "type"],
                             ["player.additem 250a0 1", "player.additem 22db5 1", "setquestobject 22db5 0"])
            steps = [a.get("value", a.get("name")) for a in actions if a["type"] in ("key", "screenshot")]
            self.assertEqual(steps[steps.index("amulet.png"):steps.index("back.png") + 1],
                             ["amulet.png", "Delete", "protected.png", "Return", "slipped.png", "Tab",
                              "still-open.png", "Return", "back.png"])
            self.assertEqual(steps[steps.index("arrow.png"):steps.index("blocked.png") + 1],
                             ["arrow.png", "Delete", "denied.png", "Return", "blocked.png"])
            self.assertTrue(any("unequipitem owner=" in a.get("pattern", "") for a in actions))
            self.assertEqual(steps[steps.index("F5"):],
                             ["F5", "F9", "loaded.png", "F2", "Right", "Home", "unprotected.png",
                              "Delete", "dropped.png", "Tab", "F5"])

    def test_quest_item_save_rejects_lost_flag_equipped_amulet_or_missing_arrow(self):
        amulet, arrow = ("content:oblivion.esm:" + suffix for suffix in ("0250a0", "022db5"))
        kept = {"base": amulet, "count": 1, "script_owner": "dynamic:inventory-script:1", "equipped_slots": 0}
        key = "dynamic:native-reference:2"
        dropped = {"key": key, "enabled": True, "deleted": False, "custom_state": {"count": 1},
                   "dropper": "dynamic:player:1"}
        state = {"player": {"inventory": [kept]}, "quest_book_flags": {arrow: False},
                 "native_loose_weapons": [{"base": arrow, "reference": key}], "references": [dropped]}
        ui.check_quest_item_save(state)
        for change in [{"quest_book_flags": {}}, {"quest_book_flags": {arrow: True}},
                       {"player": {"inventory": [dict(kept, equipped_slots=1)]}},
                       {"player": {"inventory": [kept, {"base": arrow}]}},
                       {"native_loose_weapons": []}, {"references": [dict(dropped, deleted=True)]}]:
            with self.assertRaises(ValueError):
                ui.check_quest_item_save({**state, **change})

    def test_inventory_actions_use_only_console_setup_and_normal_keys(self):
        for profile in ui.PROFILES:
            run = ui.build_item_scenario(profile)
            self.assertIn("--load-savegame={save}", run["command"])
            actions = run["actions"]
            self.assertFalse({"command", "gamepad_button"} & {action["type"] for action in actions})
            commands = [a["value"] for a in actions if a["type"] == "type"]
            self.assertEqual(commands, ["player.additem 2458e 1", "player.additem 382d1 1", "player.additem c 2",
                                        "player.additem 45df7 1", "player.additem 4898b 1"])
            self.assertIn("TES4 UI text overflow", run["forbidden_log"])
            self.assertNotIn("F5", [a["value"] for a in actions if a["type"] == "key"])
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"], [name + ".png" for name in (
                "inventory", "apparel", "misc", "book", "last", "paused-last", "resumed-last", "still-reading", "returned",
                "hammer", "repair", "paused-repair", "resumed-repair", "gem", "recharge", "paused-recharge",
                "resumed-recharge", "world")])
            for menu in ("inventory", "book", "pause", "repair", "recharge"):
                self.assertIn(f"TES4 UI text check: menu={menu}menu labels=[1-9]", run["expected_log"])

    def test_item_checks_reject_missing_pages_dialogs_and_inventory_restoration(self):
        values = {"apparel": 12, "misc": 0, "book": 1, "last": 30, "resumed-last": 30, "still-reading": 30, "returned": 0,
                  "hammer": 0, "gem": 10, "repair": 10, "resumed-repair": 10, "recharge": 25,
                  "resumed-recharge": 25, "paused-last": 70, "paused-repair": 70, "paused-recharge": 70}

        def crop(name, *_):
            return values[name]

        with mock.patch.object(ui, "_screen_crop", return_value=crop), \
                mock.patch.object(ui, "_difference", side_effect=lambda a, b: abs(a - b)), \
                mock.patch.object(ui, "_parchment_fraction", return_value=.8), \
                mock.patch.object(ui, "_check_prison_hud", return_value={}):
            self.assertEqual(ui.inspect_items(Path(), "wide")["page"], 29)
            for name, wrong in (("apparel", 0), ("last", 1), ("returned", 10), ("still-reading", 0), ("book", 12),
                                ("gem", 0), ("recharge", 10), ("paused-repair", 10), ("resumed-recharge", 14)):
                with self.subTest(name=name), mock.patch.dict(values, {name: wrong}):
                    with self.assertRaises(ValueError):
                        ui.inspect_items(Path(), "wide")

    def test_page_safe_zone_moves_the_blade_focus_frame_before_scaling(self):
        self.assertEqual(ui._page_region((100, 430, 660, 446)), (108, 414, 668, 430))

    def test_wait_requires_a_live_cancel_and_a_new_hud_after_quickload(self):
        for profile in ui.PROFILES:
            run = ui.build_wait_scenario(profile)
            actions = run["actions"]
            takeoff = next(i for i, a in enumerate(actions) if a.get("pattern") == ui.JUMP)
            self.assertEqual(actions[takeoff - 1].get("value"), "e")
            self.assertEqual(actions[takeoff + 1].get("value"), "t")
            self.assertEqual(actions[takeoff + 2].get("pattern"), ui.AIR_WAIT)
            self.assertEqual([a["name"] for a in actions if a["type"] == "screenshot"][:4],
                             ["grounded.png", "in-air.png", "landed.png", "before.png"])
            cancel = next(i for i, action in enumerate(actions) if action["type"] == "mouse_click")
            self.assertTrue(any(a.get("pattern") == ui.REST_HOUR + "3 total=24" for a in actions[:cancel]))
            self.assertEqual([a["value"] for a in actions[cancel:] if a["type"] == "key"], ["F5", "F9", "t"])
            self.assertTrue(any(a.get("pattern") == ui.HUD and a["after_start"] for a in actions[cancel:]))
            self.assertIn("TES4 UI text overlap", run["forbidden_log"])

    def test_airborne_wait_requires_the_jump_dialog_and_landing_in_order(self):
        sequence = [ui.JUMP, "M16 native wait eligibility: flags=10 solid_ground=0", ui.AIR_WAIT,
                    "M16 native wait eligibility: flags=8 solid_ground=1", "TES4 UI text check: menu=sleepwaitmenu labels=7"]
        with mock.patch.object(ui, "_check_prison_hud") as check:
            ui.verify_airborne_wait("\n".join(sequence), "crop")
            check.assert_called_once_with("crop", "in-air", ("grounded", "landed"))
            for i in range(len(sequence)):
                with self.subTest(i=i), self.assertRaises(ValueError):
                    ui.verify_airborne_wait("\n".join(sequence[:i] + sequence[i + 1:]), "crop")
            with self.assertRaises(ValueError):
                ui.verify_airborne_wait("\n".join(reversed(sequence)), "crop")

    def test_wait_persists_exactly_the_completed_hours(self):
        clock = {"year": 433, "month": 7, "day": 27, "hour": 22}
        later = dict(clock, day=28, hour=2.1)
        window = "TES4 UI text check: menu=sleepwaitmenu labels=7"
        ticks = [f"M13 native rest hour: sleeping=false completed={i} total=24" for i in range(1, 25)]

        def log(events):
            return "\n".join([window, *events, "'Quicksave' is saved", window])

        valid = log(ticks[:4])
        self.assertEqual(ui.verify_wait(valid, clock, later), {"completed_hours": 4, "elapsed_hours": 4.1})
        for text in (log(ticks), log(ticks[:2]), log(ticks[1:5]), log([*ticks[:3], ticks[2]]),
                     valid.removesuffix(window), valid + "\n" + ticks[4]):
            with self.assertRaises(ValueError):
                ui.verify_wait(text, clock, later)
        for after in (clock, dict(later, hour=3), dict(later, hour=1), dict(later, month=8)):
            with self.assertRaises(ValueError):
                ui.verify_wait(valid, clock, after)

    def test_statistics_includes_the_last_vampire_counter_and_trailing_space(self):
        class Label:
            width = height = 1

            def load(self):
                return {(0, 0): (245, 212, 183) if self.empty else (117, 59, 33)}

        def sample(name, box):
            row = (box[1] - 241) // 32
            label = Label()
            label.empty = row in {"stats-5": (3, 11), "statistics-step": (2, 10),
                                  "statistics-middle": (0, 9, 12, 14),
                                  "statistics-last": last}[name]
            return label

        last = (3, 6, 9, 12, 14)
        self.assertEqual(len(ui._check_statistics(sample)), 4)
        for last in ((3, 6, 8, 9, 12, 14), (3, 6, 9, 12)):
            with self.assertRaisesRegex(ValueError, "statistics-last"):
                ui._check_statistics(sample)

    def test_skill_list_needs_seven_full_icons(self):
        class Icon:
            width = 4
            height = 1

            def load(self):
                return {(x, 0): (128, 125 if x < self.ink else 220, 88) for x in range(self.width)}

        def sample(name, box):
            self.assertEqual(name, "stats-3")
            icon = Icon()
            icon.ink = last if box[1] == 655 else 2
            return icon

        last = 3
        self.assertEqual(ui._check_skill_icons(sample), [.5] * 6 + [.75])
        for last in (0, 1, 4):
            with self.assertRaisesRegex(ValueError, "row 7"):
                ui._check_skill_icons(sample)

    def test_interior_atlas_starts_with_three_district_markers_in_view(self):
        class Icon:
            width = 2
            height = 1

            def __init__(self, tones):
                self.tones = tones

            def load(self):
                return {(i, 0): rgb for i, rgb in enumerate(self.tones)}

        light, dark = (239, 212, 166), (85, 41, 20)

        def sample(name, box):
            self.assertEqual(name, "map-2")
            return Icon(missing if box[0] == 490 else [light, dark])

        missing = [light, dark]
        self.assertEqual(set(ui._check_prison_atlas(sample)), {"gardens", "market", "prison"})
        for missing in ([light, light], [dark, dark]):
            with self.assertRaisesRegex(ValueError, "market"):
                ui._check_prison_atlas(sample)

    def test_prison_map_requires_both_visible_ink_and_unexplored_paper(self):
        class Sample:
            height = 1

            def __init__(self, *colors):
                self.width = len(colors)
                self.colors = colors

            def load(self):
                return {(x, 0): rgb for x, rgb in enumerate(self.colors)}

        def crop(name, box):
            if box == (523, 421, 697, 580):
                return Sample(paper, arrow, paper, paper)
            return Sample(ink if name == "local-near" else paper)

        paper, ink, arrow = (225, 196, 155), (162, 108, 90), (213, 167, 47)
        self.assertEqual(ui._check_local_map(crop), [1, 1, 1, .25])
        ink = paper
        with self.assertRaisesRegex(ValueError, "outline"):
            ui._check_local_map(crop)
        arrow = paper
        with self.assertRaisesRegex(ValueError, "arrow width"):
            ui._check_local_map(crop)
        paper = (247, 238, 220)
        with self.assertRaisesRegex(ValueError, "map paper"):
            ui._check_local_map(crop)
        paper = (0, 0, 0)
        with self.assertRaisesRegex(ValueError, "parchment"):
            ui._check_local_map(crop)

    def test_empty_load_requires_one_status_line_before_and_after_trying_to_delete(self):
        class Line:
            width, height = 32, 5

            def __init__(self, text):
                self.text = text

            def load(self):
                return self

            def __getitem__(self, point):
                return (112, 59, 30) if self.text and point[1] == 2 else (242, 220, 179)

        def sample(name, box, centered):
            self.assertTrue(centered)
            return Line((box[1] == 244) != ((name, box[1]) == fault))

        fault = None
        self.assertEqual(ui._check_empty_load(sample), [.2, .2])
        for name in ("empty-load", "empty-load-again"):
            for top in (244, 280):
                fault = name, top
                with self.subTest(fault=fault), self.assertRaisesRegex(ValueError, "empty load row"):
                    ui._check_empty_load(sample)

    def test_title_starts_clear_then_highlights_only_the_navigated_action(self):
        class Strip:
            width = 10
            height = 2

            def __init__(self, focused):
                self.focused = focused

            def load(self):
                return {(x, y): (64, 44, 28) if y and (x < 2 or self.focused) else (228, 198, 155)
                        for x in range(self.width) for y in range(self.height)}

        def sample(name, box, centered):
            self.assertTrue(centered)
            action = "new" if box[0] > -300 else "continue"
            return Strip((name == "title-" + action) != ((name, action) == fault))

        fault = None
        self.assertEqual(ui._check_title_focus(sample)["title"], [])
        for fault in (("title", "continue"), ("title-new", "new"), ("title-continue", "new")):
            with self.subTest(fault=fault), self.assertRaisesRegex(ValueError, "title focus"):
                ui._check_title_focus(sample)

        def fresh(name, box, centered):
            self.assertTrue(centered)
            return Strip(name == "empty-load-focus" and box[0] > -290)

        self.assertEqual(ui._check_title_focus(fresh, False), {"title": [], "empty-load-focus": ["load"]})
        with self.assertRaisesRegex(ValueError, "title focus"):
            ui._check_title_focus(lambda *args, **kwargs: Strip(False), False)

    def test_starting_clothes_do_not_have_stolen_hands(self):
        class Icons:
            width = 1
            height = 100

            def load(self):
                return {(0, y): ((208, 0, 0) if y < marked else (117, 59, 33)) for y in range(100)}

        marked = 0
        self.assertEqual(ui._check_prison_apparel(lambda name, box: Icons()), 0)
        marked = 1
        with self.assertRaisesRegex(ValueError, "apparel marked stolen"):
            ui._check_prison_apparel(lambda name, box: Icons())

    def test_title_options_keep_both_edges_of_the_logo_and_the_button_row(self):
        class Strip:
            width, height = 10, 1

            def load(self):
                return {(x, 0): self.color if x < 3 else (236, 207, 154) for x in range(self.width)}

        missing = None

        def crop(name, box, centered):
            self.assertTrue(centered)
            image = Strip()
            section = "button" if box[1] > 700 else "left" if box[0] < 0 else "right"
            image.color = (125, 46, 14) if section == "button" else (20, 19, 19)
            if missing == (name, section):
                image.color = (236, 207, 154)
            return image

        self.assertEqual(ui._check_title_options(crop)["title-back"], [.3] * 3)
        for missing in (("title-options", "left"), ("title-outside", "button"), ("title-back", "right")):
            with self.assertRaises(ValueError):
                ui._check_title_options(crop)

    def test_save_notice_is_visible_while_the_quest_is_open(self):
        class Notice:
            width = 10
            height = 1

            def load(self):
                return {(x, 0): self.ink if x == 1 else (23, 29, 36) for x in range(10)}

        notice = Notice()
        crop = mock.Mock(return_value=notice)
        notice.ink = (254, 244, 183)
        self.assertEqual(ui._check_save_notice(crop), .1)
        self.assertEqual(crop.call_args.args, ("quest", (167, 40, 265, 76)))
        with mock.patch.object(ui, "_difference", return_value=.5):
            self.assertEqual(ui._check_save_notice(crop, "quick"), .1)
        self.assertEqual(crop.call_args.args, ("quick", (-97, 765, 97, 802), True))
        with mock.patch.object(ui, "_difference", return_value=74):
            with self.assertRaisesRegex(ValueError, "transition bar"):
                ui._check_save_notice(crop, "quick")
        for notice.ink in ((33, 42, 56), (244, 244, 244)):
            with self.assertRaisesRegex(ValueError, "save notice"):
                ui._check_save_notice(crop)

    def test_initial_autosave_writes_once_and_does_not_repeat_an_expired_notice(self):
        log = "'Autosave' is saved\n"
        ink = {"quest": .1, "resumed-quest": 0, "hud": 0}
        with mock.patch.object(ui, "_save_notice_ink", side_effect=lambda _, name: ink[name]):
            self.assertEqual(ui._check_initial_autosave(None, log), .1)
            for wrong in ("", log * 2):
                with self.assertRaisesRegex(ValueError, "single autosave"):
                    ui._check_initial_autosave(None, wrong)
            ink["hud"] = .1
            with self.assertRaisesRegex(ValueError, "reappeared"):
                ui._check_initial_autosave(None, log)

    def test_prison_requires_a_ready_healing_icon_before_and_after_continue(self):
        class Icon:
            width = 10
            height = 1

            def load(self):
                return {(x, 0): self.color if x < 2 else (20, 28, 35) for x in range(10)}

        icon = Icon()
        for resume in (False, True):
            crop = mock.Mock(return_value=icon)
            icon.color = (230, 95, 78)
            self.assertEqual(ui._check_starting_spell(crop, resume), .2)
            self.assertEqual(crop.call_args.args[0], "reload" if resume else "hud")
            for icon.color in ((113, 45, 34), (205, 173, 141)):
                with self.assertRaisesRegex(ValueError, "starting spell"):
                    ui._check_starting_spell(crop, resume)

    def test_stealth_eye_toggles_around_a_persistent_crosshair(self):
        visible = {"sneaking": {-28, 18, -5}, "standing": {-5}}

        def sample(name, box, centered):
            self.assertTrue(centered)
            tile = mock.Mock(width=1, height=1)
            tile.getpixel.return_value = (75, 60, 20) if box[0] in visible[name] else (20, 20, 20)
            return tile

        self.assertEqual(ui._check_prison_reticle(sample), {"sneaking": (1, 1, 1), "standing": (0, 0, 1)})
        for name in visible:
            for x in (-28, 18, -5):
                with self.subTest(frame=name, edge=x):
                    visible[name] ^= {x}
                    with self.assertRaisesRegex(ValueError, "prison reticle"):
                        ui._check_prison_reticle(sample)
                    visible[name] ^= {x}

    def test_prison_compass_requires_east_and_southeast_in_order(self):
        class Strip:
            width = 10
            height = 1

            def load(self):
                return {(x, 0): (34, 31, 17) if x < self.ink else (165, 142, 106) for x in range(10)}

        def sample(name, box):
            self.assertEqual(name, "hud")
            strip = Strip()
            strip.ink = next(letters)
            return strip

        letters = iter([1, 2])
        self.assertEqual(ui._check_prison_compass(sample), [.1, .2])
        for letters in (iter([2, 1]), iter([0, 0]), iter([1, 1])):
            with self.assertRaisesRegex(ValueError, "compass heading"):
                ui._check_prison_compass(sample)

    def test_quest_must_hide_and_restore_player_bars(self):
        class Sample:
            width = height = 1

            def __init__(self, visible):
                self.color = (20, 101, 138) if visible else (31, 30, 39)

            def load(self):
                return {(0, 0): self.color}

        self.assertEqual(ui._check_prison_hud(lambda name, box: Sample(name == "hud")),
                         {"quest": 0.0, "hud": 1.0})
        for stuck in (True, False):
            with self.subTest(visible=stuck), self.assertRaisesRegex(ValueError, "HUD visibility"):
                ui._check_prison_hud(lambda name, box: Sample(stuck))

    def test_brackets_must_follow_every_player_page(self):
        def sample(name, box):
            return name, box

        def difference(left, right):
            self.assertEqual(left[1], right[1])
            self.assertNotEqual(left[0], right[0])
            return 0 if left[0] == missing else 28

        with mock.patch.object(ui, "_difference", side_effect=difference):
            missing = None
            self.assertEqual(set(ui._check_page_brackets(sample)), {"stats", "inventory", "magic", "map"})
            for missing in ("stats", "inventory", "magic", "map"):
                with self.subTest(page=missing), self.assertRaisesRegex(ValueError, "change on " + missing):
                    ui._check_page_brackets(sample)

    def test_video_checks_reject_wrong_legend_repeated_values_and_failed_wrap(self):
        def sample(name, box, centered):
            self.assertTrue(centered)
            if name == "brightness" and not show_legend:
                name = "resolution-focused"
            return fault.get(name, restored.get(name, name))

        restored = {"blood-restored": "blood-high", "water-restored": "water-normal",
                    "shadow-restored": "shadow-high"}
        with mock.patch.object(ui, "_difference", side_effect=lambda a, b: 0 if a == b else 40):
            for profile in ui.PROFILES:
                show_legend = profile != "standard"
                fault = {}
                self.assertEqual(set(ui._check_video_rows(sample, profile, False)), {"legend"})
                self.assertEqual(set(ui._check_video_rows(sample, profile, True)),
                                 {"legend", "blood", "water", "shadow"})
                show_legend = not show_legend
                with self.assertRaisesRegex(ValueError, "widescreen legend"):
                    ui._check_video_rows(sample, profile, False)
                show_legend = profile != "standard"
                for option in ("blood", "water", "shadow"):
                    with self.subTest(profile=profile, option=option):
                        fault = {option + "-high": option + ("-normal" if option == "water" else "-low")}
                        with self.assertRaisesRegex(ValueError, f"Indistinguishable {option}"):
                            ui._check_video_rows(sample, profile, True)
                        fault = {option + "-restored": "wrong"}
                        with self.assertRaisesRegex(ValueError, f"restore {option}"):
                            ui._check_video_rows(sample, profile, True)

    def test_page_checks_reject_lost_background_filter_and_tinted_avatar(self):
        # Keep the pixel checks independent of the optional image library.
        class Patch:
            width = height = 1

            def __init__(self, name, color):
                self.name = name
                self.color = color

            def load(self):
                return {(0, 0): self.color}

            def resize(self, _):
                return self

        def sample(name, box, centered=False):
            tinted = ((name in ("wait", "stats", "inventory", "magic", "pause") and box[1] == 24)
                      or (name in ("wait", "pause", "options") and box[1] == 843))
            if (name, box[1]) == fault:
                tinted = not tinted
            return Patch(name, (142, 121, 82) if tinted else (100, 100, 109))

        def coverage(region):
            return 0.0 if region.name in ("reload", "wait-cancel") else 0.9

        def delta(left, right):
            if right.name == "resumed-wait":
                return 30 if fault[0] == right.name else 0
            if right.name in ("blood-restored", "water-restored", "shadow-restored"):
                return 0
            if (left.name, right.name) == ("texture-large", "texture-restored"):
                return 30 if fault[0] == "texture" else 0
            if right.name in ("keys-preserved", "mouse-preserved", "keys-restored", "mouse-restored"):
                return 30 if right.name == fault[0] else 0
            if (left.name, right.name) == ("keys-swapped", "keys-cancel"):
                return 30 if fault[0] == "keys-cancel" else 0
            return 30

        for fault, failure in ((("stats", 24), "stats background tint"),
                               (("resumed-wait", 388), "Pause did not preserve the wait duration"),
                               (("texture", 354), "Texture size did not wrap"),
                               (("keys-preserved", 276), "Binding did not match keys-swapped"),
                               (("keys-cancel", 276), "Cancelling the reset changed"),
                               (("mouse-restored", 537), "Binding did not match attack"),
                               (("wait-cancel", 24), "wait-cancel background tint"),
                               (("pause", 843), "HUD still visible under pause"),
                               (("inventory", 288), "character preview on inventory")):
            with self.subTest(fault=fault), mock.patch.object(ui, "_screen_crop", return_value=sample), \
                    mock.patch.object(ui, "_check_title_focus", return_value={}), \
                    mock.patch.object(ui, "_check_title_options", return_value={}), \
                    mock.patch.object(ui, "_check_starting_spell", return_value=.2), \
                    mock.patch.object(ui, "_difference", side_effect=delta), \
                    mock.patch.object(ui, "_parchment_fraction", side_effect=coverage), \
                    self.assertRaisesRegex(ValueError, failure):
                ui.inspect_pages(Path(), "wide", True)

    def test_each_run_requires_measurements_and_rejects_clipped_labels_and_missing_images(self):
        for run, extra in ((ui.build_scenario("wide", False), "questaddedmenu"),
                           (ui.build_scenario("standard", True), "mainmenu"),
                           (ui.build_controller_scenario("wide"), "xcontrolsmenu"),
                           (ui.build_focus_scenario("scaled"), "magicpopupmenu")):
            self.assertEqual(run["environment"]["OPENMW_OBLIVION_UI_AUDIT"], "1")
            self.assertIn("TES4 UI text overflow", run["forbidden_log"])
            self.assertIn("TES4 UI text overlap", run["forbidden_log"])
            self.assertIn("TES4 UI missing image", run["forbidden_log"])
            required = " ".join(run["expected_log"])
            for menu in ("statsmenu", "inventorymenu", "magicmenu", "mapmenu", extra):
                self.assertIn("TES4 UI text check: menu=" + menu + " labels=", required)

    def test_page_captures_follow_the_first_visible_layout_of_each_player_page(self):
        for resume in (False, True):
            actions = ui.build_scenario("scaled", resume)["actions"]
            for page in ("stats", "inventory", "magic", "map"):
                index = next(i for i, action in enumerate(actions) if action.get("name") == page + ".png")
                self.assertEqual(actions[index - 2]["type"], "wait_log")
                self.assertIn("menu=" + page + "menu labels=[1-9]", actions[index - 2]["pattern"])
                self.assertEqual(actions[index - 1]["type"], "sleep")

    def test_editor_captures_the_entire_race_cycle_without_a_starting_save(self):
        for profile in ui.PROFILES:
            run = ui.build_editor_scenario(profile)
            ui.oblivion_compat.validate_scenario_manifest(run)
            self.assertTrue(run["sdl_xvfb_input"])
            self.assertNotIn("--load-savegame={save}", run["command"])
            self.assertIn('user-data="{output}/userdata"', run["files"][0]["content"])
            shots = [a["name"] for a in run["actions"] if a["type"] == "screenshot" and a["capture"] == "xvfb"]
            for group in ("male", "female", "bonuses"):
                self.assertEqual([s for s in shots if s.startswith(group + "-") and "wrap" not in s],
                                 [f"{group}-{i}.png" for i in range(10)])
            self.assertEqual([s for s in shots if s.startswith("colour-")], [f"colour-{i}.png" for i in range(16)])
            self.assertIn("TES4 UI text overlap", run["forbidden_log"])
            self.assertIn("TES4 UI text check: menu=messagemenu labels=[1-9]", run["expected_log"])

    def test_editor_rejects_stale_previews_missing_bonus_panels_and_failed_undo(self):
        values = {f"{g}-{i}": (offset + 5 * i)
                  for g, offset in (("male", 0), ("female", 50), ("bonuses", 100)) for i in range(10)}
        values.update({"face": 0, "hair": 0, "male-wrap": 0, "female-wrap": 50, "restored-hair": 0,
                       "restored-age": 0, "restored-face": 0, "front": 0, "aged": 4, "style": 8, "rotated": 12,
                       "random": 6, "features": 0, "feature": 1, "complexion": 0, "tone": 2,
                       "skin": 0, "flushed": 4, "custom-colour": 2, "restored-colour": 0,
                       "random-declined": 0, "reset-declined": 6})
        values.update({f"colour-{i}": (i + 1) * 3 for i in range(15)})
        values["colour-15"] = 0

        def region(name, box, centered=False):
            v = values[name]
            return v if centered else v % 50

        with mock.patch.object(ui, "_screen_crop", return_value=region), \
                mock.patch.object(ui, "_difference", side_effect=lambda a, b: abs(a - b)), \
                mock.patch.object(ui, "_parchment_fraction", side_effect=lambda value: float(value >= 100)):
            ui.inspect_editor(Path(), "wide")
            for name, value in (("female-4", 65), ("male-wrap", 40), ("female-2", 10),
                                ("bonuses-2", 20), ("bonuses-1", 100), ("feature", 0), ("restored-age", 4),
                                ("colour-0", 6), ("flushed", 0), ("custom-colour", 0), ("restored-colour", 4),
                                ("random-declined", 3), ("reset-declined", 0)):
                with self.subTest(name=name), mock.patch.dict(values, {name: value}), self.assertRaises(ValueError):
                    ui.inspect_editor(Path(), "wide")

    def test_controller_name_is_edited_cancelled_and_saved_without_typing(self):
        for profile in ui.PROFILES:
            run = ui.build_naming_scenario(profile)
            self.assertTrue(run["sdl_xvfb_input"])
            self.assertEqual(run["virtual_gamepad"], "sdl")
            self.assertIn('user-data="{output}/userdata"', run["files"][0]["content"])
            start = next(i for i, a in enumerate(run["actions"]) if a.get("name") == "race.png")
            actions = run["actions"][start:]
            self.assertFalse({"type", "key", "command", "mouse_click"} & {a["type"] for a in actions})
            screenshots = [a for a in actions if a["type"] == "screenshot"]
            self.assertTrue(all(a["capture"] == "xvfb" for a in screenshots))
            self.assertEqual([a["name"] for a in screenshots], [s + ".png" for s in (
                "race", "empty-name", "initial", "draft", "cancelled", "restored", "edited", "capital", "accepted",
                "race-question", "paused-race-question", "resumed-race-question", "race-declined", "notice",
                "paused-notice", "resumed-notice", "hud")])
            self.assertIn("TES4 UI text check: menu=pausemenu labels=[1-9]", run["expected_log"])
            self.assertIn("'Autosave' is saved", run["expected_log"])

    def test_quest_pause_preserves_the_tutorial_and_requires_a_visible_overlay(self):
        with mock.patch.object(ui, "_difference", side_effect=lambda a, b: abs(a - b)):
            for deltas in ((0, 38, 0), (20, 38, 0), (0, 0, 0), (0, 38, 22)):
                with self.subTest(deltas=deltas):
                    regions = {("paused-quest", -399): deltas[0], ("paused-quest", -94): deltas[1],
                               ("resumed-quest", -402): deltas[2]}

                    def crop(name, box, centered):
                        self.assertTrue(centered)
                        return regions.get((name, box[0]), 0)

                    if deltas == (0, 38, 0):
                        self.assertEqual(ui._check_paused_notice(crop, "quest"), list(deltas))
                    else:
                        with self.assertRaisesRegex(ValueError, "tutorial across Pause"):
                            ui._check_paused_notice(crop, "quest")

    def test_controller_name_checks_require_changes_and_cancel_restoration(self):
        states = {"initial": 0, "draft": 20, "restored": 0, "edited": 30, "capital": 50}
        with mock.patch.object(ui, "_screen_crop", return_value=lambda name, box, centered: states[name]), \
                mock.patch.object(ui, "_check_paused_notice"), mock.patch.object(ui, "_check_prison_hud"), \
                mock.patch.object(ui, "_difference", side_effect=lambda a, b: abs(a - b)):
            self.assertEqual(ui.inspect_naming(Path(), "wide")["restored"], 0)
            for key, value in (("draft", 0), ("restored", 20), ("edited", 0), ("capital", 30)):
                with self.subTest(key=key), mock.patch.dict(states, {key: value}), self.assertRaises(ValueError):
                    ui.inspect_naming(Path(), "wide")

    def test_controller_route_uses_isolated_sdl_input_and_exercises_remap_and_restore(self):
        for profile in ui.PROFILES:
            run = ui.build_controller_scenario(profile)
            self.assertTrue(run["sdl_xvfb_input"])
            self.assertEqual(run["virtual_gamepad"], "sdl")
            self.assertIn('user-data="{output}/userdata"', run["files"][0]["content"])
            self.assertIn("--load-savegame={save}", run["command"])
            self.assertIn("TES4 UI text check: menu=quickkeysmenu labels=[1-9]", run["expected_log"])
            self.assertIn("TES4 UI text check: menu=controlsmenu labels=[1-9]", run["expected_log"])
            events = [a for a in run["actions"] if a["type"] in ("key", "gamepad_button", "gamepad_axis", "screenshot")]
            self.assertEqual([(a["axis"], a["value"]) for a in events if a["type"] == "gamepad_axis"],
                             [("left_x", -0.7), ("left_y", 0.7), ("left_x", 0), ("left_y", 0),
                              ("left_x", 0.85), ("left_x", 0)])
            self.assertTrue(all(a["capture"] == "xvfb" for a in events if a["type"] == "screenshot"))
            screens = [a["name"] for a in events if a["type"] == "screenshot"]
            self.assertEqual(screens, [name + ".png" for name in (
                "sneaking", "standing", "inventory", "wheel", "slot", "diagonal", "stick-tab",
                "magic", "map", "atlas", "place", "province",
                "set-marker", "paused-set-marker", "resumed-set-marker", "landmark",
                "change-marker", "paused-change-marker", "resumed-change-marker",
                "kept-marker", "cancelled-marker", "removed-marker",
                "stats", "attribute", "athletics", "blade", "paused-blade", "resumed-blade",
                "pause", "options", "controller",
                "changed", "buttons", "detect", "remapped", "confirm", "defaults", "scroll", "keyboard")])
            previous = {a["name"]: events[i - 1]["value"] for i, a in enumerate(events) if a["type"] == "screenshot"}
            self.assertEqual([previous["sneaking.png"], previous["standing.png"]], ["leftstick", "leftstick"])
            self.assertEqual([previous["paused-blade.png"], previous["resumed-blade.png"]], ["start", "start"])
            start = next(i for i, e in enumerate(events) if e.get("name") == "province.png")
            end = next(i for i, e in enumerate(events) if e.get("name") == "removed-marker.png")
            self.assertEqual([e.get("value", e.get("name")) for e in events[start + 1:end]],
                             ["x", "set-marker.png", "start", "paused-set-marker.png", "start", "resumed-set-marker.png",
                              "a", "landmark.png", "x", "change-marker.png",
                              "start", "paused-change-marker.png", "start", "resumed-change-marker.png",
                              "dpad_down", "a", "kept-marker.png", "x", "b", "cancelled-marker.png",
                              "x", "dpad_down", "dpad_down", "a"])
            self.assertEqual([previous[x + ".png"] for x in ("detect", "remapped", "confirm", "defaults", "keyboard")],
                             ["a", "y", "y", "a", "Return"])

    def test_waypoint_must_survive_leaving_and_cancelling_then_disappear(self):
        pins = {"province": 0, "landmark": 131, "kept-marker": 131, "cancelled-marker": 131, "removed-marker": 0}

        def crop(screen, box):
            area = mock.Mock(width=80, height=70)
            area.getcolors.return_value = [(pins[screen], (20, 30, 200)), (410, (200, 150, 90))]
            return area

        self.assertEqual(ui._check_controller_waypoint(crop), pins)
        for screen, count in pins.items():
            with self.subTest(screen=screen), mock.patch.dict(pins, {screen: 0 if count else 131}):
                with self.assertRaises(ValueError):
                    ui._check_controller_waypoint(crop)

    def test_focused_close_visits_every_tab_and_exits_while_hovering(self):
        for profile in ui.PROFILES:
            run = ui.build_focus_scenario(profile)
            self.assertTrue(run["terminate_after_actions"])
            self.assertEqual(run["expected_exit"], 0)
            self.assertIn("Quitting peacefully", run["expected_log"])
            self.assertIn("--load-savegame={save}", run["command"])
            actions = run["actions"]
            captures = [a["name"] for a in actions if a["type"] == "screenshot"]
            self.assertEqual(captures[3:5], ["hand-damage.png", "skill-info.png"])
            del captures[3:5]
            self.assertEqual(captures[5:9], ["statistics-step.png", "statistics-middle.png",
                                            "statistics-last.png", "statistics-first.png"])
            self.assertEqual(captures[14:18], ["zoom-out.png", "rotate.png", "preview-stats.png", "reset.png"])
            self.assertEqual(captures[19:22], ["local-near.png", "local-far.png", "local-again.png"])
            self.assertEqual(captures[23:25], ["atlas-near.png", "atlas-far.png"])
            self.assertEqual(captures[27:29], ["quest-selected.png", "quest-list.png"])
            self.assertEqual([actions[i - 2]["value"] for i, a in enumerate(actions)
                              if a.get("name") in captures[27:29]], ["Return", "BackSpace"])
            del captures[27:29]
            self.assertEqual(captures[:5] + captures[9:14] + captures[18:19] + captures[22:23] + captures[25:-6], [
                f"{page}-{tab}.png" for page in ("stats", "inventory", "map", "magic")
                for tab in range(1, 6)])
            self.assertEqual(captures[-6:], [
                "all-spells.png", "last-spell.png", "previous-spell.png",
                "small-window.png", "restored-window.png", "hover-exit.png"])
            popups = [a for a in actions if a.get("name") in ("last-spell.png", "previous-spell.png")]
            for shot in popups:
                self.assertTrue(shot["abort_on_failure"])
                self.assertGreater(shot["wait_for_image_seconds"], 0)
                self.assertEqual(shot["wait_for_change"]["from"], "all-spells.png")
            self.assertGreater(popups[0]["wait_for_change"]["box"][1], popups[1]["wait_for_change"]["box"][1])
            resizes = [a["command"] for a in actions if "windowsize" in a.get("command", [])]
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
                    journal = next(a for a in run["actions"] if a.get("name") == "journal.png")
                    self.assertEqual(journal["wait_for_change"]["from"], "map.png")
                    self.assertGreater(journal["minimum_mean"], .2)
                    self.assertTrue(journal["abort_on_failure"])
                    for name, previous in (("keys-reset", "keys-preserved"), ("keys-cancel", "keys-reset"),
                                           ("keys-restored", "keys-reset")):
                        shot = next(a for a in run["actions"] if a.get("name") == name + ".png")
                        self.assertEqual(shot["wait_for_change"]["from"], previous + ".png")
                        left, top, right, bottom = shot["wait_for_change"]["box"]
                        self.assertEqual(left + right, width)
                        self.assertTrue(0 < top < bottom < height)
                    self.assertEqual(screens[1:18] if resume else screens[1:6],
                                     ["title.png", "title-new.png", "title-continue.png", "title-load.png",
                                      "title-load-confirm.png", "title-load-cancel.png", "delete-confirm.png",
                                      "title-options.png", "title-outside.png", "title-gameplay.png", "title-back.png",
                                      "credits.png", "credits-page.png", "return-title.png", "title-exit.png",
                                      "title-stay.png", "continue.png"]
                                     if resume else ["title.png", "empty-load-focus.png", "empty-load.png",
                                                     "empty-load-again.png", "new.png"])
                    self.assertEqual("quest.png" in screens, not resume)
                    if not resume:
                        start = screens.index("quest.png")
                        self.assertEqual(screens[start:start+4],
                                         ["quest.png", "paused-quest.png", "resumed-quest.png", "hud.png"])
                    if not resume:
                        start = screens.index("race.png")
                        self.assertEqual(screens[start:start + 8], [
                            "race.png", "name.png", "inline-name.png", "inline-typed.png",
                            "name-accepted.png", "name-erased.png", "name-restored.png", "race-options.png"])
                    self.assertEqual("reload.png" in screens, resume)
                    start = screens.index("wait.png")
                    self.assertIn("TES4 UI text check: menu=sleepwaitmenu labels=[1-9]", run["expected_log"])
                    self.assertIn("TES4 UI text check: menu=videodisplaymenu labels=[1-9]", run["expected_log"])
                    self.assertEqual(screens[start:], [f"{page}.png" for page in (
                        "wait", "wait-max", "paused-wait", "resumed-wait", "wait-cancel",
                        "stats", "inventory", "paused-inventory",
                        "resumed-inventory", "magic", "map", "journal",
                        *(("pause", "save", "save-confirm", "load", "load-confirm") if resume
                          else ("blocked-load", "quick", "pause", "blocked-save")),
                        "options", "gameplay", "video", "resolutions", "resolutions-back",
                        "resolution-focused", "brightness", "texture-large", "texture-medium", "texture-small",
                        "texture-restored",
                        *(("blood-high", "blood-off", "blood-low", "blood-restored", "water-normal", "water-high",
                           "water-restored", "shadow-high", "shadow-off", "shadow-low", "shadow-restored")
                          if resume else ()),
                        "audio",
                        "controls", "swapped", "bindings", "binding-change", "keys-swapped", "mouse", "attack",
                        "mouse-swapped", "keys-preserved", "keys-reset", "keys-cancel", "keys-restored",
                        "mouse-preserved", "mouse-restored", "gamepad", "quit")])
                    self.assertIn("Quitting peacefully", run["expected_log"])

    def test_downloads_only_for_installed_plugins_and_checked_on_return(self):
        with tempfile.TemporaryDirectory() as folder:
            data = Path(folder)
            (data / "Oblivion.esm").touch()
            (data / "nested.esp").mkdir()
            (data / "nested.esp/test.esp").touch()
            self.assertFalse(ui.has_addons(data))
            (data / "add-on.ESP").touch()
            self.assertTrue(ui.has_addons(data))
        for resume in (True, False):
            for addons in (True, False):
                scenario = ui.build_scenario("wide", resume, addons=addons)
                names = {action.get("name") for action in scenario["actions"]}
                self.assertEqual("downloads.png" in names, resume and addons)
                self.assertEqual("last-download.png" in names, resume and addons)
                self.assertEqual("download-details.png" in names, resume and addons)
                for menu in ("save", "load", "credits", "downloads"):
                    expected = menu == "load" or (resume and (menu != "downloads" or addons))
                    self.assertEqual(any(f"menu={menu}menu " in text for text in scenario["expected_log"]), expected)

    def test_dlc_order_is_shared_by_new_game_and_all_loads(self):
        with tempfile.TemporaryDirectory() as folder:
            data = Path(folder)
            index = data / "DLCList.txt"
            for name in ("B.esp", "A.ESP", "other.esp"):
                (data / name).touch()
            index.write_bytes(b"# Installed\r\n\r\nB.esp\r\nA.ESP\r\n")
            plugins = ui.installed_dlc(data)
            self.assertEqual(plugins, ["B.esp", "A.ESP"])
            for scenario in (ui.build_scenario("wide", False), ui.build_scenario("wide", True),
                             ui.build_focus_scenario("wide"), ui.build_controller_scenario("wide"),
                             ui.build_wait_scenario("wide"), ui.build_naming_scenario("wide")):
                manifest = data / "scenario.json"
                ui.write_scenario(manifest, scenario, plugins)
                cfg, = [f["content"] for f in json.loads(manifest.read_text())["files"]
                        if f["path"] == "config/openmw.cfg"]
                self.assertEqual([s for s in cfg.splitlines() if s.startswith("content=")],
                                 ["content=Oblivion.esm", "content=B.esp", "content=A.ESP"])
            for bad in ("", "../B.esp", "missing.esp", "B.esp\nB.esp", "B.esp\nuser-data=outside"):
                index.write_text(bad)
                with self.subTest(bad=bad), self.assertRaises(ValueError):
                    ui.installed_dlc(data)

    def test_missing_dlc_check_rejects_an_incomplete_or_reordered_copy_and_changes_to_the_save(self):
        plugins = ["B.esp", "A.ESP"]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            save = root / "Quicksave.omwsave"
            save.write_bytes(b"input")
            action = {"type": "command", "output": "B.esp\nA.ESP\n"}
            success = {"passed": True, "actions": [action]}
            with mock.patch.object(ui.oblivion_compat, "run_scenario", return_value=success) as launch, \
                    mock.patch.object(ui, "_screen_crop"), mock.patch.object(ui, "_difference", return_value=20):
                def check():
                    return ui.check_missing(root, "standard", plugins, save, {})

                self.assertEqual(check()["copy"], plugins)
                scenario = json.loads((root / "missing.json").read_text())
                config, = [f["content"] for f in scenario["files"] if f["path"] == "config/openmw.cfg"]
                self.assertEqual([s for s in config.splitlines() if s.startswith("content=")], ["content=Oblivion.esm"])
                self.assertIn("Writing saved game", scenario["forbidden_log"])
                for bad in ("B.esp\n", "A.ESP\nB.esp\n", "b.esp\na.esp\n"):
                    action["output"] = bad
                    with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "clipboard"):
                        check()
                def mutate_save(*args):
                    save.write_bytes(b"changed")
                    return success

                launch.side_effect = mutate_save
                with self.assertRaisesRegex(ValueError, "changed its input"):
                    check()

    def test_save_receipts_include_overwrites_and_previews_use_scene_lighting(self):
        with mock.patch.object(ui, "_screen_crop"), mock.patch.object(ui, "_difference") as delta, \
                mock.patch.object(ui, "_tint_fraction") as tint:
            for missed in range(4):
                delta.side_effect = [0 if i == missed else 22 for i in range(4)]
                with self.subTest(missed=missed), self.assertRaisesRegex(ValueError, "receipt"):
                    ui.inspect_slots(Path(), "wide")
            delta.side_effect = None
            delta.return_value = 22
            tint.return_value = .68
            with self.assertRaisesRegex(ValueError, "preview"):
                ui.inspect_slots(Path(), "wide")
            tint.return_value = .01
            self.assertEqual(ui.inspect_slots(Path(), "wide"), {"notice_change": 22, "preview_tint": .01})

    def test_manual_slots_load_by_title_and_never_reuse_the_original_profile(self):
        for profile in ui.PROFILES:
            run = ui.build_slot_scenario(profile)
            self.assertFalse(any("--load-savegame" in a for a in run["command"]))
            actions = run["actions"]
            saves = [a for a in actions if "is saved in" in a.get("pattern", "")]
            self.assertEqual([a["pattern"] for a in saves], [
                "'Save 1' is saved in", "'Save 2' is saved in", "'Save 1' is saved in"])
            self.assertTrue(saves[-1]["after_start"])
            receipts = [a for a in actions if a.get("wait_for_change", {}).get("from") == "pause.png"]
            self.assertEqual([a["name"] for a in receipts],
                             ["saved-1.png", "saved-2.png", "overwritten.png", "deleted.png"])
            width, height, _ = ui.PROFILES[profile]
            scale = min(width / 1280, height / 960)
            for receipt in receipts:
                self.assertEqual(receipt["wait_for_change"]["box"],
                                 [round(v * scale) for v in (16, 23, 348, 73)])
                self.assertEqual(receipt["wait_for_change"]["minimum"], 8)
                self.assertTrue(receipt["abort_on_failure"])
                self.assertGreater(receipt["wait_for_image_seconds"], 0)
            self.assertEqual(sum(a.get("value") == "Delete" for a in actions), 1)
            self.assertIn("Loading saved game 'Save 1' for character 'Miriel'",
                          [a.get("pattern") for a in actions])

        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            quick = root / "Quicksave.omwsave"
            quick.write_bytes(b"original")

            def changed_copy(manifest, output, variables):
                copy = Path(variables["profile_dir"]) / "user/saves" / ui.PLAYER / quick.name
                self.assertNotEqual(quick, copy)
                self.assertEqual(copy.read_bytes(), quick.read_bytes())
                copy.write_bytes(b"changed")
                return {"passed": True}

            with mock.patch.object(ui.oblivion_compat, "run_scenario", side_effect=changed_copy), \
                    self.assertRaisesRegex(ValueError, "changed the quicksave"):
                ui.check_slots(root, "wide", [], quick, {}, {})
            self.assertEqual(quick.read_bytes(), b"original")
            with self.assertRaises(FileExistsError):
                ui.check_slots(root, "wide", [], quick, {}, {})

    def test_journal_history_is_optional_and_indexed_by_authored_branch(self):
        def sub(key, data):
            return key + struct.pack("<I", len(data)) + data

        def record(data):
            return b"TQST" + struct.pack("<III", len(data), 0, 0) + data

        def note(ordinal, day):
            return (sub(b"QID_", ui.TUTORIAL.encode()) + sub(b"STGE", struct.pack("<i", 10))
                    + sub(b"NOTE", struct.pack("<I", ordinal)) + sub(b"DATE", struct.pack("<iii", day, 7, 433)))

        header = sub(b"ID__", ui.TUTORIAL.encode())
        self.assertEqual(ui.read_journal(b""), (None, {}))
        self.assertEqual(ui.read_journal(record(header)), (ui.TUTORIAL, {}))
        self.assertEqual(ui.read_journal(record(sub(b"ID__", b"null") + note(0, 25) + note(2, 27))),
                         (None, {(ui.TUTORIAL, 10, 0): (25, 7, 433), (ui.TUTORIAL, 10, 2): (27, 7, 433)}))
        for bad in (record(header) * 2, record(header + note(1, 0)), record(header + note(1, 2) * 2),
                    record(header + sub(b"QID_", ui.TUTORIAL.encode()))):
            with self.assertRaises(RuntimeStateError):
                ui.read_journal(bad)

    def test_reject_incomplete_and_wrong_character_saves(self):
        player = {"cell": ui.PRISON, "name": ui.PLAYER, "female": True, "race": ui.KHAJIIT,
                  "appearance": {"hair": "selected"}}
        state = {"schema_version": 134, "player": player, "quests": [{"quest": ui.TUTORIAL, "stage": 10}]}
        dates = {(ui.TUTORIAL, 10, 2): (27, 7, 433)}
        with mock.patch.object(ui, "load_save", return_value=state), mock.patch.object(ui, "digest", return_value="a"), \
                mock.patch.object(Path, "read_bytes", return_value=b""), \
                mock.patch.object(ui, "read_journal", return_value=(None, dates)):
            self.assertEqual(ui.check_save(Path())["tutorial_stage"], 10)
            with self.assertRaises(ValueError):
                ui.check_save(Path(), controller_name=True)
            with mock.patch.dict(player, name="Aya", female=False, race="content:oblivion.esm:000907"):
                self.assertEqual(ui.check_save(Path(), controller_name=True)["name"], "Aya")
            state["content"] = [{"plugin": "oblivion.esm", "fingerprint": "sha256:a"}]
            content = {"oblivion.esm": "sha256:a"}
            self.assertEqual(ui.check_save(Path(), content)["tutorial_stage"], 10)
            for expected in ({"oblivion.esm": "sha256:b"}, {**content, "extra.esp": "sha256:c"}):
                with self.assertRaisesRegex(ValueError, "saved content"):
                    ui.check_save(Path(), expected)
            with mock.patch.dict(dates, {}, clear=True), self.assertRaisesRegex(ValueError, "journal dates"):
                ui.check_save(Path())
            for field, value in (("cell", ""), ("name", ""), ("race", ""), ("female", False), ("appearance", {})):
                with self.subTest(field=field), mock.patch.dict(player, {field: value}), self.assertRaises(ValueError):
                    ui.check_save(Path())
            for quests in ([], [{"quest": ui.TUTORIAL, "stage": 5}]):
                with mock.patch.dict(state, quests=quests), self.assertRaises(ValueError):
                    ui.check_save(Path())
