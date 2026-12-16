"""Enforce the extracted game boundary while remaining subsystems migrate."""

from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
BASE = (ROOT / 'apps/openmw', ROOT / 'components')
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^">]+)', re.MULTILINE)


class GameBoundaryTest(unittest.TestCase):
    def test_world_keeps_game_operations_in_the_session(self):
        for source in ("worldimp.cpp", "worldimp.hpp", "esmstore.cpp", "esmstore.hpp"):
            path = BASE[0] / "mwworld" / source
            self.assertNotRegex(path.read_text(), r"(?i)oblivion|obscript::", str(path))

    def test_game_selection_stays_out_of_openmw(self):
        for path in BASE[0].rglob("*"):
            if path.suffix in {".cpp", ".hpp", ".inl", ".h"}:
                self.assertNotRegex(path.read_text(), r"GameProfile\s*::\s*Oblivion", str(path))

    def test_gui_uses_selected_rules(self):
        for source in (BASE[0] / "mwgui").glob("*.cpp"):
            self.assertNotRegex(source.read_text(), r"(?i)oblivion|obscript::", str(source))

    def test_base_does_not_include_game_or_composition_sources(self):
        violations = []
        for base in BASE:
            for path in base.rglob('*'):
                if path.suffix not in {'.cpp', '.hpp', '.h', '.inl', '.c'}:
                    continue
                for name in INCLUDE.findall(path.read_text(encoding='utf-8', errors='replace')):
                    parts = Path(name.replace('\\', '/')).parts
                    if 'games' in parts or 'combined' in parts:
                        violations.append(f'{path.relative_to(ROOT)} includes {name}')
        self.assertEqual(violations, [])

    def test_script_vm_and_concrete_host_stay_out_of_base(self):
        for base in BASE:
            for path in base.rglob('*'):
                if path.suffix not in {'.cpp', '.hpp', '.inl'}:
                    continue
                source = path.read_text(encoding='utf-8', errors='replace')
                self.assertNotRegex(source, r'ObScript::|OblivionScriptManager::|getOblivionScriptManager|OblivionAiService::|getOblivionAiService', str(path))

    def test_extracted_entry_points_do_not_select_oblivion(self):
        for name in ('mwmechanics/character.cpp', 'mwmechanics/character.hpp', 'mwmechanics/characterframe.hpp',
                     'mwmechanics/characterplayback.hpp', 'main.cpp', 'engine.cpp', 'engine.hpp', 'session.hpp', 'defaultsession.cpp',
                     'mwworld/contentsetup.hpp', 'mwdialogue/dialoguemanagerimp.cpp',
                     'mwdialogue/dialoguemanagerimp.hpp', 'mwbase/luamanager.hpp', 'mwlua/luarules.hpp',
                     'mwlua/luamanagerimp.cpp', 'mwlua/luamanagerimp.hpp',
                     'mwlua/stats.cpp', 'mwlua/types/actor.cpp', 'mwlua/types/player.cpp', 'mwlua/weatherbindings.cpp',
                     'mwworld/bindingrules.hpp', 'mwlua/userdataserializer.cpp', 'mwlua/userdataserializer.hpp',
                     'mwinput/actionmanager.cpp', 'mwinput/bindingsmanager.cpp', 'mwinput/inputrules.hpp',
                     'mwsound/regionsoundselector.cpp', 'mwsound/regionsoundselector.hpp',
                     'mwsound/constants.hpp', 'mwsound/soundmanagerimp.cpp', 'mwsound/soundmanagerimp.hpp',
                     'mwmechanics/actors.cpp', 'mwmechanics/actors.hpp', 'mwmechanics/actorqueries.hpp',
                     'mwmechanics/actorupdate.hpp', 'mwmechanics/actoravoidance.hpp',
                     'mwbase/world.hpp', 'mwworld/playeractions.hpp',
                     'mwworld/player.hpp', 'mwworld/player.cpp', 'mwbase/mechanicsmanager.hpp',
                     'mwmechanics/mechanicsmanagerimp.cpp', 'mwmechanics/mechanicsmanagerimp.hpp',
                     'mwgui/itemmodel.cpp', 'mwgui/worlditemmodel.cpp', 'mwgui/worlditemmodel.hpp',
                     'mwgui/dialogue.cpp', 'mwgui/dialogue.hpp', 'mwgui/dialoguerules.hpp',
                     'mwgui/container.cpp', 'mwgui/container.hpp', 'mwgui/pickpocketitemmodel.cpp', 'mwgui/pickpocketitemmodel.hpp',
                     'mwgui/charactercreation.cpp', 'mwgui/charactercreation.hpp',
                     'mwrender/characterpreview.cpp', 'mwrender/npcanimation.cpp', 'mwrender/npcanimation.hpp',
                     'mwrender/camera.cpp', 'mwrender/camera.hpp',
                     'mwworld/actionequip.cpp', 'mwworld/containerstore.cpp', 'mwworld/inventorystore.cpp',
                     'mwworld/inventoryrules.hpp', 'mwworld/projectilemanager.cpp', 'mwworld/projectilemanager.hpp', 'mwrender/util.cpp', 'mwrender/util.hpp',
                     'mwgui/class.cpp', 'mwgui/inventorywindow.cpp', 'mwgui/spellwindow.cpp',
                     'mwworld/actioneat.cpp', 'mwworld/actiontalk.cpp', 'mwgui/inventoryitemmodel.cpp', 'mwgui/tradewindow.cpp', 'mwgui/traderules.hpp',
                     'mwgui/formatting.cpp', 'mwworld/actionread.cpp',
                     'mwclass/repair.cpp', 'mwgui/merchantrepair.cpp', 'mwgui/repair.cpp', 'mwgui/trainingwindow.cpp',
                     'mwgui/statswindow.cpp', 'mwmechanics/repair.cpp', 'mwmechanics/servicerules.hpp',
                     'mwmechanics/alchemy.cpp', 'mwmechanics/brewingrules.hpp', 'mwgui/alchemywindow.cpp',
                     'mwgui/hud.cpp', 'mwgui/spellmodel.cpp', 'mwgui/spellicons.cpp', 'mwgui/presentationrules.hpp',
                     'mwworld/actionteleport.cpp', 'mwworld/travelrules.hpp', 'mwclass/itemrules.hpp', 'mwclass/book.cpp', 'mwclass/ingredient.cpp', 'mwclass/potion.cpp',
                     'mwclass/misc.cpp', 'mwclass/weapon.cpp', 'mwclass/actor.cpp', 'mwclass/npc.cpp', 'mwclass/actorrules.hpp',
                     'mwgui/waitdialog.cpp', 'mwgui/waitdialog.hpp', 'mwgui/restrules.hpp',
                     'mwgui/levelupdialog.cpp', 'mwgui/leveluprules.hpp',
                     'mwgui/statswatcher.cpp', 'mwgui/quickkeyresources.hpp', 'mwgui/quickkeysmenu.cpp', 'mwgui/itemwidget.cpp',
                     'mwbase/windowmanager.hpp', 'mwgui/windowmanagerimp.cpp', 'mwgui/windowmanagerimp.hpp',
                     'mwstate/statemanagerimp.cpp', 'mwstate/statemanagerimp.hpp'):
            with self.subTest(source=name):
                source = (BASE[0] / name).read_text(encoding='utf-8')
                self.assertNotRegex(source, r'(?i)oblivion|ESM4::|REC_T4ST|ObScript')

    def test_book_windows_keep_generic_record_reading(self):
        for name in ('bookwindow.cpp', 'scrollwindow.cpp'):
            source = (BASE[0] / 'mwgui' / name).read_text(encoding='utf-8')
            self.assertIn('ESM4::Book', source)
            self.assertNotRegex(source, r'(?i)oblivion|GameProfile|ObScript')

    def test_game_sources_stay_out_of_engine_targets(self):
        for folder in ("mwclass", "mwmechanics", "mwworld"):
            self.assertEqual(list((BASE[0] / folder).glob("oblivion*")), [])
        world = (BASE[0] / "mwworld/worldimp.cpp").read_text(encoding="utf-8")
        self.assertNotRegex(world, r"(?i)oblivion|ObScript")
        listing = (BASE[0] / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertNotRegex(listing, r"(?i)oblivion(combat|melee|interaction|actorstats|profileservices)")

    def test_default_class_registry_keeps_generic_record_handlers(self):
        for name in ("esm4base", "esm4npc", "light4"):
            for suffix in (".cpp", ".hpp"):
                path = BASE[0] / "mwclass" / (name + suffix)
                self.assertNotRegex(path.read_text(encoding="utf-8"), r"(?i)oblivion|GameProfile|ObScript")
        source = (BASE[0] / 'mwclass/classes.cpp').read_text(encoding='utf-8')
        for record in ('Activator', 'Book', 'Creature', 'Container', 'Door', 'Flora', 'Furniture', 'Weapon'):
            with self.subTest(record=record):
                self.assertIn(f'ESM4Named<ESM4::{record}>::registerSelf()', source)
        self.assertNotRegex(source, r'ESM4Takeable|ESM4Interactive|Oblivion')

    def test_engine_interfaces_do_not_expose_game_services(self):
        for path in (BASE[0] / 'mwbase').glob('*.hpp'):
            with self.subTest(source=path.name):
                self.assertNotRegex(path.read_text(encoding='utf-8'), r'(?i)oblivion|ESM4::|ObScript')

    def test_scene_uses_format_records_without_game_services(self):
        for name in ('scene.cpp', 'scene.hpp', 'scenerules.hpp'):
            with self.subTest(source=name):
                source = (BASE[0] / 'mwworld' / name).read_text(encoding='utf-8')
                self.assertNotRegex(source, r'(?i)oblivion|ObScript|PathgridService|mIsTES4|GameProfile::')

    def test_shared_world_lifecycle_uses_session_rules(self):
        source = (BASE[0] / 'mwworld/worldimp.cpp').read_text(encoding='utf-8')
        for method in ('loadData', 'fillGlobalVariables', 'startNewGame', 'clear',
                       'setGlobalInt', 'setGlobalFloat', 'activateDoor'):
            with self.subTest(method=method):
                start = source.index(f'void World::{method}(')
                end = source.index('\n    }', start)
                self.assertNotRegex(source[start:end], r'(?i)oblivion|ESM4::|REC_T4ST|ObScript')

    def test_base_targets_do_not_link_game_libraries(self):
        # Check declarations in the root too, where the executable is wired.
        link = re.compile(r'target_link_libraries\s*\(\s*(components|openmw-lib)\s+([^)]*)\)', re.I)
        files = [ROOT / 'CMakeLists.txt']
        for directory in ('apps', 'games', 'components'):
            files.extend((ROOT / directory).rglob('CMakeLists.txt'))
        checked = set()
        for path in files:
            for target, dependencies in link.findall(path.read_text(encoding='utf-8')):
                checked.add(target)
                self.assertNotRegex(dependencies, r'(?i)oblivion-|combined-session', str(path))
        self.assertEqual(checked, {'components', 'openmw-lib'})
