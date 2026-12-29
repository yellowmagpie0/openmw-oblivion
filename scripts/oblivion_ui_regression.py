#!/usr/bin/env python3
"""Exercise the title, character creation, journal and save UI with normal input.

Requires the user's game data, a built engine, Xvfb, xdotool, ImageMagick and
Pillow. The optional DLC run uses Tk to read the isolated Xvfb clipboard.
Captures and saves stay under a fresh output directory. No account,
desktop session, game installation, or existing user profile is changed.
"""

from __future__ import annotations

import argparse
from functools import lru_cache
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import sys

import oblivion_compat
from tes4_runtime_state import _save_records, load_save, read_journal


SOURCE = Path(__file__).resolve().parents[1]
DEFAULT_DATA = Path.home() / ".local/share/Steam/steamapps/common/Oblivion/Data"
PLAYER = "Miriel"
TUTORIAL = "content:oblivion.esm:01e723"
KHAJIIT = "content:oblivion.esm:0223c7"
PRISON = "content:oblivion.esm:01fbb9"
PROFILES = {
    "wide": (1280, 720, 1.0),
    "standard": (960, 720, 1.0),
    "scaled": (1280, 800, 1.25),
}


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def text_checks(*menus):
    """Fail closed if a run did not exercise the rendered-label checks."""
    return [f"TES4 UI text check: menu={menu} labels=[1-9]"
            for menu in ("statsmenu", "inventorymenu", "magicmenu", "mapmenu", *menus)]


def has_addons(data: Path) -> bool:
    return any(p.is_file() and p.suffix.lower() in (".esp", ".esm") and p.name.lower() != "oblivion.esm"
               for p in data.iterdir())


def installed_dlc(data: Path) -> list[str]:
    """Read the installation's DLC list without enabling unlisted plugins."""
    entries = (data / "DLCList.txt").read_text(encoding="utf-8-sig").splitlines()
    plugins = []
    seen = set()
    for entry in entries:
        name = entry.strip()
        if not name or name.startswith("#"):
            continue
        if not re.fullmatch(r'[^/\\:"{}#\x00-\x1f]+\.esp', name, re.IGNORECASE) or not (data / name).is_file():
            raise ValueError(f"Invalid or missing installed DLC file {name!r}")
        if name.casefold() in seen:
            raise ValueError(f"Duplicate DLC file {name!r}")
        plugins.append(name)
        seen.add(name.casefold())
    if not plugins:
        raise ValueError("No plugins in DLCList.txt")
    return plugins


def write_scenario(path: Path, scenario: dict, plugins: list[str]) -> None:
    config, = [f for f in scenario["files"] if f["path"] == "config/openmw.cfg"]
    master = "content=Oblivion.esm\n"
    if config["content"].count(master) != 1:
        raise ValueError("Unexpected base master configuration")
    config["content"] = config["content"].replace(master, master + "".join(f"content={p}\n" for p in plugins))
    path.write_text(json.dumps(scenario, indent=2) + "\n")


def build_scenario(profile: str, resume: bool, *, addons: bool = False) -> dict:
    width, height, scaling = PROFILES[profile]
    actions = []
    expected = ["Selected game profile: oblivion", "Quitting peacefully"]
    creation = () if resume else ("racesexmenu", "texteditmenu", "questaddedmenu", "hudsubtitlemenu")
    expected.extend(text_checks("mainmenu", "loadingmenu", "messagemenu", "pausemenu", "sleepwaitmenu",
                                "optionsmenu", "gameplaymenu", "videomenu", "videodisplaymenu",
                                "audiomenu", "controlsmenu", *creation))
    zoom = min(width / 1280, height / 960)

    def wait(pattern):
        actions.append({"type": "wait_log", "pattern": pattern, "timeout_seconds": 150, "abort_on_failure": True})
        if pattern not in expected:
            expected.append(pattern)

    def delay(seconds):
        actions.append({"type": "sleep", "seconds": seconds})

    def key(value):
        actions.append({"type": "key", "value": value})
        delay(0.45)

    def snap(name, settle=0.45):
        delay(settle)
        actions.append({"type": "screenshot", "name": name + ".png", "minimum_entropy": 0.02})

    def reset_frame(name, previous):
        # Moving focus from No to Yes changes the border within the prompt.
        # Wait for the full dialog to appear or disappear before inspecting
        # the keys beneath it.
        snap(name)
        box = [round(value * zoom) + (width // 2 if i % 2 == 0 else 0)
               for i, value in enumerate((-150, 384, 150, 580))]
        actions[-1].update(wait_for_image_seconds=10, abort_on_failure=True, wait_for_change={
            "from": previous + ".png", "box": box, "minimum": 20})

    def click(x, y):
        # Position within the left-anchored 1280 x 960 XML coordinate system.
        actions.append({"type": "mouse_move_absolute", "x": round(x * zoom), "y": round(y * zoom)})
        delay(0.20)
        actions.append({"type": "mouse_click"})
        delay(0.65)

    for i, clip in enumerate(("bethesda softworks hd720p", "2k games", "game studios", "oblivion legal")):
        wait(r"(?i)M10 video playback: video[\\/]" + re.escape(clip) + r"\.bik")
        if not i:
            actions.append({"type": "focus_window", "name": "OpenMW"})
        delay(0.25)
        key("Escape")
    wait(r"(?i)M10 video playback: video[\\/]Oblivion iv logo\.bik")
    snap("logo", 1.2)
    key("Escape")
    # The map opens underneath the logo and can keep playing across a skip.
    expected.append(r"(?i)M10 video playback: video[\\/]map loop\.bik")
    snap("title", 3.8)
    if resume:
        key("Right")
        snap("title-new")
        key("Left")
        snap("title-continue")
        key("Right")
        key("Right")
        key("Return")
        wait("TES4 UI text check: menu=loadmenu labels=[1-9]")
        snap("title-load")
        key("Return")
        snap("title-load-confirm")
        key("Down")
        key("Return")
        snap("title-load-cancel")
        key("Delete")
        snap("delete-confirm")
        key("Return")
        key("Escape")
        # Options keeps the title visible. Click Credits behind the
        # modal and confirm that Gameplay can still be opened from it.
        for _ in range(3):
            key("Right")
        key("Return")
        wait("TES4 UI text check: menu=optionsmenu labels=[1-9]")
        snap("title-options")
        click(width / zoom / 2 + 262, 760)
        snap("title-outside")
        key("Return")
        wait("TES4 UI text check: menu=gameplaymenu labels=[1-9]")
        snap("title-gameplay")
        key("Escape")
        snap("title-back")
        actions.append({"type": "mouse_move_absolute", "x": 8, "y": 8})
        key("Escape")
        # The title map keeps playing under the scrolling logo and names.
        click(width / zoom / 2 + 262, 760)
        wait("TES4 UI text check: menu=creditsmenu labels=0 images=[1-9]")
        snap("credits", 1.2)
        key("space")
        key("Page_Down")
        snap("credits-page")
        actions.append({"type": "mouse_move_absolute", "x": 8, "y": 8})
        key("Escape")
        snap("return-title", 1.5)
        click(width / zoom / 2 + 420, 760)
        snap("title-exit")
        key("Down")
        key("Return")
        snap("title-stay")
        click(width / zoom / 2 - 407, 760)
    else:
        # With no saves the stock PC title begins on New, then Load.
        # The empty row must survive both activation and deletion.
        wait(r"TES4 UI text check: menu=mainmenu labels=5\b")
        key("Right")
        snap("empty-load-focus")
        key("Return")
        wait(r"TES4 UI text check: menu=loadmenu labels=3\b")
        snap("empty-load")
        key("Return")
        key("Delete")
        snap("empty-load-again")
        key("Escape")
        delay(.45)
        key("Return")
    snap("continue" if resume else "new")
    key("Return")
    if resume:
        wait("Loading saved game 'Quicksave' for character '" + PLAYER + "'")
        wait("M10 native music state music/dungeon")
        wait("TES4 UI text check: menu=hudmainmenu labels=[1-9]")
        snap("reload", 4)
    else:
        wait(r"(?i)M10 video playback: video[\\/]OblivionIntro\.bik")
        expected.append("M10 native new-game start: ImperialDungeon01")
        snap("intro", 4)
        key("Escape")
        wait("M10 native music state music/dungeon")
        wait("TES4 UI text check: menu=racesexmenu labels=[1-9]")
        snap("race", 3)
        # The race layout may already be in the log while the loading
        # screen is still frontmost, especially during a cold shader build.
        actions[-1].update(minimum_mean=.24, wait_for_image_seconds=45, abort_on_failure=True)
        key("n")
        snap("name")
        key("Escape")
        click(350, 153)
        snap("inline-name")
        actions.append({"type": "type", "value": PLAYER, "delay_ms": 80})
        snap("inline-typed")
        # Input can queue while the face preview is still rendering. Wait
        # for the edit itself without retyping or accepting the name.
        actions[-1].update(wait_for_image_seconds=10, abort_on_failure=True, wait_for_change={
            "from": "inline-name.png", "box": [round(x * zoom) for x in (262, 128, 438, 180)], "minimum": 8})
        key("Return")
        snap("name-accepted")
        click(350, 153)
        key("BackSpace")
        snap("name-erased")
        key("Escape")
        snap("name-restored")
        click(350, 248)
        snap("race-options")
        click(558, 248)
        click(558, 339)
        wait("M11 player assembled: sex=female view=portrait")
        snap("khajiit")
        click(506, 805)
        snap("appearance")
        click(506, 805)
        snap("race-confirm")
        key("Escape")
        snap("paused-race-confirm", 1.25)
        key("Escape")
        snap("resumed-race-confirm", 1.25)
        key("Down")
        key("Return")
        wait("M7 ObScript: setstage quest=" + re.escape(TUTORIAL) + " stage=10")
        snap("quest", 1.2)
        key("Escape")
        snap("paused-quest", 1.25)
        key("Escape")
        snap("resumed-quest", 1.25)
        key("Return")
        # The pending autosave must stay deferred through Pause until
        # the player acknowledges the tutorial.
        wait("'Autosave' is saved")
        snap("hud")
    key("t")
    snap("wait")
    key("End")
    snap("wait-max")
    key("Escape")
    snap("paused-wait")
    key("Escape")
    snap("resumed-wait")
    key("t")
    snap("wait-cancel")
    for shortcut, screen in (("F1", "stats"), ("F2", "inventory"), ("F3", "magic"), ("F4", "map")):
        key(shortcut)
        # Cold preview creation may still be assembling the paper doll
        # when the shortcut returns. Wait for the actual page layout and
        # let its first frame reach the private X server before capture.
        wait(f"TES4 UI text check: menu={screen}menu labels=[1-9]")
        # Let both sides of the HUD selector settle after the page changes.
        snap(screen, 1.25)
        if screen == "inventory":
            key("Escape")
            snap("paused-inventory", 1.25)
            key("Escape")
            snap("resumed-inventory", 1.25)
    key("Tab")
    key("j")
    snap("journal")
    # The journal shares MapMenu with the preceding local map. Wait for
    # its text to replace the map and reject the dark prison frame that
    # can still be visible while the book is opening.
    actions[-1].update(minimum_mean=.35, wait_for_image_seconds=10, abort_on_failure=True, wait_for_change={
        "from": "map.png", "box": [round(v * zoom) for v in (79, 170, 516, 342)], "minimum": 10})
    if not resume:
        key("F9")
        snap("blocked-load")
    key("Tab")
    if not resume:
        delay(3)
        key("F5")
        wait("'Quicksave' is saved")
        snap("quick", .3)
        delay(3)
    key("Escape")
    snap("pause")
    if not resume:
        key("F5")
        snap("blocked-save")
    # Keep the pointer off the index. Otherwise the option directly
    # underneath the pause button can take focus as the panel opens.
    actions.append({"type": "mouse_move_absolute", "x": 8, "y": 8})
    delay(0.3)
    if resume:
        for index, page in enumerate(("save", "load"), 1):
            for _ in range(index):
                key("Down")
            key("Return")
            wait(f"TES4 UI text check: menu={page}menu labels=[1-9]")
            snap(page)
            if page == "save":
                key("Down")
            key("Return")
            snap(page + "-confirm")
            key("Return")
            key("Escape")
    for _ in range(3):
        key("Down")
    key("Return")
    snap("options")
    pages = ["gameplay", "video", "audio", "controls"]
    if resume and addons:
        pages.append("downloads")
    for page in pages:
        if page != "gameplay":
            key("Down")
        key("Return")
        if page == "downloads":
            wait("TES4 UI text check: menu=downloadsmenu labels=[1-9]")
        snap(page)
        if page == "downloads":
            key("End")
            snap("last-download")
            key("Return")
            snap("download-details")
            key("Return")
        if page == "video":
            key("Return")
            snap("resolutions")
            key("Up")
            snap("resolutions-back")
            key("Escape")
            key("Home")
            snap("resolution-focused", 1.2)
            key("Down")
            snap("brightness", 1.2)
            key("Down")
            for size in ("large", "medium", "small"):
                snap("texture-" + size)
                key("Right")
            snap("texture-restored")
            if resume:
                key("End")
                for option, steps, levels in (("blood", 1, ("high", "off", "low")),
                                               ("water", 4, ("normal", "high")),
                                               ("shadow", 4, ("high", "off", "low"))):
                    for _ in range(steps):
                        key("Up")
                    for level in levels:
                        snap(option + "-" + level, 1.4)
                        key("Return")
                    snap(option + "-restored", 1.4)
        if page == "controls":
            key("Down")
            key("Down")
            key("Return")
            snap("swapped")
            key("Return")
            key("Down")
            key("Return")
            snap("bindings")
            key("Return")
            snap("binding-change")
            key("s")
            snap("keys-swapped")
            key("Right")
            snap("mouse")
            for _ in range(4):
                key("Down")
            snap("attack")
            key("Return")
            actions.append({"type": "mouse_click", "button": 3})
            snap("mouse-swapped", .85)
            key("Left")
            key("Home")
            snap("keys-preserved")
            click(width / zoom / 2 - 195, 721)
            reset_frame("keys-reset", "keys-preserved")
            key("Return")
            reset_frame("keys-cancel", "keys-reset")
            click(width / zoom / 2 - 195, 721)
            key("Down")
            key("Return")
            reset_frame("keys-restored", "keys-reset")
            key("Right")
            for _ in range(4):
                key("Down")
            snap("mouse-preserved")
            key("Return")
            actions.append({"type": "mouse_click", "button": 1})
            snap("mouse-restored", .85)
            key("Right")
            snap("gamepad")
            key("Escape")
        key("Escape")
    key("Escape")
    click(width / zoom / 2, 636)
    snap("quit")
    key("End")
    actions.append({"type": "key", "value": "Return"})
    return {
        "schema_version": 1,
        "name": f"oblivion-ui-{profile}-{'continue' if resume else 'new'}",
        "cwd": "{source}",
        "environment": {
            "OPENMW_OBLIVION_UI_AUDIT": "1",
            "ALSOFT_DRIVERS": "null", "LIBGL_ALWAYS_SOFTWARE": "1",
            "SDL_VIDEODRIVER": "x11", "SDL_VIDEO_DRIVER": "x11",
            "__GLX_VENDOR_LIBRARY_NAME": "mesa", "LP_NUM_THREADS": "4",
        },
        "files": [
            {
                "path": "config/openmw.cfg",
                "content": 'replace=config\nreplace=data\nresources="{resources}"\ndata="{data}"\n'
                           'content=Oblivion.esm\nskip-menu=0\nnew-game=0\n'
                           'no-grab=1\nuser-data="{profile_dir}/user"\n',
            },
            {
                "path": "config/settings.cfg",
                "content": f"[Video]\nresolution x = {width}\nresolution y = {height}\n"
                           "fullscreen = false\nframerate limit = 45\nantialiasing = 0\n"
                           "[Models]\nload unsupported nif files = true\n"
                           f"[GUI]\nscaling factor = {scaling}\n",
            },
        ],
        "command": ["{openmw}", "--replace=config", "--config", "{output}/config", "--no-grab"],
        "xvfb": True, "width": width, "height": height,
        "actions": actions, "timeout_seconds": 480, "expected_exit": 0, "expected_log": expected,
        "forbidden_log": ["TES4 UI text overflow", "TES4 UI text overlap", "TES4 UI missing image",
                          "Selected game profile: morrowind", "Error in frame", "onFrame failed",
                          "Failed to load saved game", "Failed to save game", "RigGeometry did not find bone",
                          "Warning: detected OpenGL error", "doesn.t match OpenMW binary",
                          "Segmentation fault", "Assertion.*failed", "Aborted"],
    }


TAB_PAGES = (("F1", "stats"), ("F2", "inventory"), ("F4", "map"), ("F3", "magic"))


DUNGEON = "M10 native music state music/dungeon"
HUD = "TES4 UI text check: menu=hudmainmenu labels=[1-9]"
WAIT_MENU = "TES4 UI text check: menu=sleepwaitmenu labels=[1-9]"
AIR_WAIT = "TES4 UI text check: menu=messagemenu labels=2 "
JUMP = "M12 player movement: mode=jump"
REST_HOUR = "M13 native rest hour: sleeping=false completed="


def _require_log(pattern, *, fresh=False):
    return {"type": "wait_log", "pattern": pattern, "timeout_seconds": 180,
            "abort_on_failure": True, "after_start": fresh}


def _resume_actions(location=DUNGEON):
    return [
        _require_log(location), _require_log(HUD),
        {"type": "focus_window", "name": "OpenMW"},
        {"type": "sleep", "seconds": 6},
    ]


def build_missing_scenario(profile: str, plugins: list[str]) -> dict:
    """Open a DLC save with only the master and copy its required files."""
    if not plugins:
        raise ValueError("Expected installed DLC")
    run = build_scenario(profile, True)
    run["name"] = f"oblivion-ui-{profile}-missing"
    run["command"].extend(["--skip-menu=1", "--load-savegame={save}"])
    failure = ("Failed to load saved game: TES4 runtime state requires missing content file "
               + re.escape(plugins[0].lower()) + "$")
    notice = "TES4 UI text check: menu=messagemenu labels=3 "
    run["reviewed_error_log"] = [failure]
    run["expected_log"] = ["Selected game profile: oblivion", "Quitting peacefully", failure, notice,
                           *[rf"Saved game dependency {re.escape(file)} is missing\." for file in plugins]]
    run["forbidden_log"].remove("Failed to load saved game")
    run["forbidden_log"].extend(["Applied TES4 runtime state:", "Writing saved game", HUD])
    # Tk reads the game's X selection without taking ownership of it.
    read_clipboard = ("import tkinter as tk; root = tk.Tk(); root.withdraw(); "
                      "print(root.clipboard_get()); root.destroy()")
    run["actions"] = [
        _require_log(notice), {"type": "focus_window", "name": "OpenMW"},
        {"type": "sleep", "seconds": 1.5},
        {"type": "screenshot", "name": "missing.png", "minimum_entropy": .02},
        {"type": "key", "value": "Down"}, {"type": "sleep", "seconds": .5},
        {"type": "key", "value": "Return"}, {"type": "sleep", "seconds": 1.5},
        {"type": "command", "command": [sys.executable, "-c", read_clipboard]},
        {"type": "key", "value": "Escape"}, {"type": "sleep", "seconds": 2},
        {"type": "screenshot", "name": "back.png", "minimum_entropy": .02},
    ]
    run["terminate_after_actions"] = True
    return run


def check_missing(root: Path, profile: str, plugins: list[str], save: Path, variables: dict) -> dict:
    folder = root / "missing"
    manifest = root / "missing.json"
    before = digest(save)
    write_scenario(manifest, build_missing_scenario(profile, plugins), [])
    result = oblivion_compat.run_scenario(
        manifest, folder, {**variables, "save": str(save), "profile_dir": str(folder)})
    if digest(save) != before:
        raise ValueError("Rejected load changed its input save")
    if not result["passed"]:
        raise ValueError(f"See {folder / 'scenario.json'}")
    (copied,) = [a["output"].splitlines() for a in result["actions"] if a["type"] == "command"]
    if copied != plugins:
        raise ValueError(f"Unexpected clipboard contents for missing plugins {copied!r}")
    crop = _screen_crop(folder, profile)
    center = (-240, 285, 240, 610)
    change = _difference(crop("missing", center, True), crop("back", center, True))
    if change < 6:
        raise ValueError("Missing content dialog did not close")
    return {"copy": copied, "save": before, "difference": round(change, 2)}


SAVE_NOTICE = (16, 23, 348, 73)
SAVE_NOTICE_CHANGE = 8


def build_slot_scenario(profile: str) -> dict:
    """Exercise both Load confirmations and accepted edits to disposable saves."""
    run = build_scenario(profile, True)
    run["name"] = f"oblivion-ui-{profile}-slots"
    actions = run["actions"]
    title = next(i for i, a in enumerate(actions) if a.get("name") == "title-load-confirm.png")
    del actions[title + 1:]
    run["expected_log"] = ["Selected game profile: oblivion", "Quitting peacefully", HUD,
                           *[f"TES4 UI text check: menu={name} labels=[1-9]" for name in
                             ("loadmenu", "savemenu", "pausemenu", "messagemenu")]]

    def keys(sequence):
        for key in sequence.split():
            actions.extend([{"type": "key", "value": key}, {"type": "sleep", "seconds": .55}])

    def snap(name, delay=.5):
        actions.extend([{"type": "sleep", "seconds": delay},
                        {"type": "screenshot", "name": name + ".png", "minimum_entropy": .02}])

    def receipt(name):
        # Completing the archive queues a notice. Wait for its first
        # presented frame before advancing to the next save action.
        width, height, _ = PROFILES[profile]
        scale = min(width / 1280, height / 960)
        snap(name)
        actions[-1].update(wait_for_image_seconds=10, abort_on_failure=True, wait_for_change={
            "from": "pause.png", "box": [round(v * scale) for v in SAVE_NOTICE],
            "minimum": SAVE_NOTICE_CHANGE})

    keys("Return")
    actions.append(_require_log(f"Loading saved game 'Quicksave' for character '{PLAYER}'"))
    actions.extend(_resume_actions())
    keys("Escape")
    snap("pause")
    for number in (1, 2):
        keys("Down Return")
        snap("new-" + str(number))
        keys("Return")
        actions.append(_require_log(f"'Save {number}' is saved in"))
        receipt("saved-" + str(number))
    keys("Down Return Down Down Return")
    snap("overwrite")
    keys("Down")
    actions.append({"type": "key", "value": "Return"})
    actions.append(_require_log("'Save 1' is saved in", fresh=True))
    receipt("overwritten")
    keys("Down Down Return")
    snap("reordered")
    keys("Down Delete")
    snap("delete")
    keys("Down Return")
    receipt("deleted")
    keys("Home Return")
    snap("reload-confirm")
    keys("Down Return")
    actions.append(_require_log(f"Loading saved game 'Save 1' for character '{PLAYER}'"))
    actions.append(_require_log(HUD, fresh=True))
    snap("reloaded", 4)
    keys("Escape Down Down Down Down Return End")
    actions.append({"type": "key", "value": "Return"})
    return run


def inspect_slots(folder: Path, profile: str) -> dict:
    crop = _screen_crop(folder, profile)
    # The camera stays still in Pause. Save and delete confirmations
    # use the same notice tile, outside the centered menu.
    change = min(_difference(crop("pause", SAVE_NOTICE), crop(frame, SAVE_NOTICE))
                 for frame in ("saved-1", "saved-2", "overwritten", "deleted"))
    if change < SAVE_NOTICE_CHANGE:
        raise ValueError("Missing save or deletion receipt in Pause")
    # The revised slot is now selected. Its picture should show the
    # original dungeon lighting even though the menu itself is sepia.
    tinted = _tint_fraction(crop("reordered", (52, 264, 420, 481), True))
    if tinted > .2:
        raise ValueError("Menu tint leaked into the save preview")
    return {"notice_change": round(change, 2), "preview_tint": round(tinted, 3)}


def check_slots(root: Path, profile: str, plugins: list[str], save: Path, content: dict, variables: dict) -> dict:
    private = root / "slot-profile"
    slots = private / "user/saves" / PLAYER
    slots.mkdir(parents=True, exist_ok=False)
    before = digest(save)
    copy = slots / save.name
    shutil.copyfile(save, copy)
    manifest = root / "slots.json"
    write_scenario(manifest, build_slot_scenario(profile), plugins)
    folder = root / "slots"
    result = oblivion_compat.run_scenario(manifest, folder, {**variables, "profile_dir": str(private)})
    if digest(save) != before or not copy.exists() or digest(copy) != before:
        raise ValueError("Manual save operations changed the quicksave")
    if not result["passed"]:
        raise ValueError(f"See {folder / 'scenario.json'}")
    remaining = [p for p in slots.glob("*.omwsave") if p != copy]
    if len(remaining) != 1:
        raise ValueError(f"Expected one manual save after deletion, found {remaining}")
    log = (folder / "process.log").read_text(errors="replace")
    if log.count("'Save 1' is saved in") != 2 or log.count("'Save 2' is saved in") != 1:
        raise ValueError("Expected two new manual saves and one overwrite")
    return {**check_save(remaining[0], content), **inspect_slots(folder, profile)}


def _inventory_session(profile: str, name: str, *, location=DUNGEON):
    run = build_scenario(profile, True)
    run["name"] = f"oblivion-ui-{profile}-{name}"
    run["command"].extend(["--skip-menu=1", "--load-savegame={save}"])
    run["terminate_after_actions"] = True
    actions = run["actions"] = _resume_actions(location)
    expected = run["expected_log"] = ["Selected game profile: oblivion", location, HUD, "Quitting peacefully"]
    run["forbidden_log"].append("Console diagnostic:")

    def key(value, delay=.65):
        actions.extend([{"type": "key", "value": value}, {"type": "sleep", "seconds": delay}])

    def capture(name, menu=None, *, settle=1.2, changed_from=None, region=(-99, 310, 99, 647), minimum=8):
        if menu:
            check = f"TES4 UI text check: menu={menu} labels=[1-9]"
            expected.append(check)
            actions.append(_require_log(check))
        actions.extend([{"type": "sleep", "seconds": settle},
                        {"type": "screenshot", "capture": "xvfb", "name": name + ".png", "minimum_entropy": .02}])
        if changed_from:
            # Input receipts and XML layout may precede presentation,
            # especially for overlays on a newly streamed exterior cell.
            width, height, _ = PROFILES[profile]
            scale = min(width / 1280, height / 960)
            box = [round(v * scale) + (width // 2 if i % 2 == 0 else 0) for i, v in enumerate(region)]
            actions[-1].update(wait_for_image_seconds=40, abort_on_failure=True, wait_for_change={
                "from": changed_from + ".png", "box": box, "minimum": minimum})

    def pause(name):
        key("Escape")
        capture("paused-" + name, "pausemenu", changed_from=name)
        key("Escape")
        capture("resumed-" + name, changed_from="paused-" + name)

    return run, key, capture, pause


def _supply_items(run, key, commands):
    actions, expected = run["actions"], run["expected_log"]
    key("grave", 1.25)
    for command in commands:
        actions.extend([{"type": "type", "value": command}, {"type": "sleep", "seconds": .7}])
        key("Return")
        receipt = "Console command succeeded: " + re.escape(command)
        expected.append(receipt)
        actions.append(_require_log(receipt))
    key("grave", 3)


def tome_index(plugins: list[str]) -> int | None:
    # The base master occupies slot zero in the console's form IDs.
    return next((i for i, name in enumerate(plugins, 1) if name.casefold() == "dlcspelltomes.esp"), None)


STAFF_RELEASE = r"M16 staff cast release: actor=dynamic:player:\w+ applied=1 charge="
STAFF_RECHARGE = "TES4 equipment service: repair=0 stacks=1 price=0 soul=150"


def build_staff_scenario(profile: str) -> dict:
    """Exhaust the Staff of Flame and recharge it with a filled Petty Soul Gem."""
    run, key, capture, pause = _inventory_session(profile, "staff")
    run.update(timeout_seconds=900, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    _supply_items(run, key, ("player.additem 1cecc 1", "player.equipitem 1cecc", "player.additem 382d1 1"))
    key("f", 2)
    capture("ready")

    def cast(remaining):
        # Input and the attack state are sampled on successive frames.
        # Keep the button down through wind-up on slow software renderers.
        actions.extend([{"type": "mouse_down"}, {"type": "sleep", "seconds": .7}, {"type": "mouse_up"},
                        _require_log(STAFF_RELEASE + str(remaining) + r"\b"),
                        {"type": "sleep", "seconds": 2}])

    for shot in range(1, 8):
        cast(500 - 63 * shot)
    capture("last")
    actions.append({"type": "mouse_down"})
    capture("dry", settle=.84)
    capture("holding", settle=3.9)
    actions.append({"type": "mouse_up"})
    capture("expired")
    key("F2", 1.8)
    key("Home")
    capture("low", "inventorymenu")
    for _ in range(4):
        key("Right")
    key("Home")
    capture("gem")
    key("Return")
    capture("soul", "rechargemenu")
    key("Home")
    capture("selected")
    pause("selected")
    key("Return")
    actions.append(_require_log(STAFF_RECHARGE))
    capture("back")
    for _ in range(3):
        key("Left")
    key("Home")
    capture("high")
    key("Tab")
    _save_and_reload(actions)
    capture("restored", settle=6)
    cast(146)
    capture("late")
    return run


def build_magic_scenario(profile: str) -> dict:
    """Stack a birthsign, a lesser power and a greater power. Reload while both timers run."""
    run, key, capture, _ = _inventory_session(profile, "magic")
    run["timeout_seconds"] = 900
    actions = run["actions"]
    _supply_items(run, key, ["player.addspell " + spell for spell in ("3beda", "47ae7", "22a6e")])

    def timers(name, count, *, fresh=False):
        # In the prison with empty hands the stock HUD has 14 images.
        # Each timed effect adds an icon and a clock. Use this only for
        # synchronization. Check the icons themselves in inspect_magic.
        images = 14 + count * 2
        actions.append(_require_log(rf"TES4 UI text check: menu=hudmainmenu labels=\d+ images={images} ", fresh=fresh))
        capture(name)

    key("F3")
    key("Home")
    # Miriel's other powers are Eye of Fear and Eye of Night.
    for _ in range(3):
        key("Down")
    capture("hunter", "magicmenu")
    key("Return")
    key("Tab")
    key("c")
    timers("sight", 2)
    key("F3")
    key("Home")
    capture("adrenaline", "magicmenu")
    key("Return")
    key("Tab")
    key("c")
    timers("seven", 7)
    key("F5")
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True)])
    actions.append(_require_log(r"Loading saved game 'Quicksave'(?s:.*?)TES4 UI text check: "
                                r"menu=hudmainmenu labels=\d+ images=28 "))
    # The HUD is laid out while the loading screen is still above it.
    # Allow the transition to finish before sampling the world view.
    capture("restored", settle=5)
    key("F3")
    key("Left")
    key("Home")
    capture("stacked", "magicmenu")
    key("Down")
    capture("strength")
    key("End")
    capture("detect")
    key("Tab")
    timers("five", 5, fresh=True)
    key("F3")
    key("Home")
    capture("remaining", "magicmenu")
    key("Tab")
    timers("expired", 0, fresh=True)
    key("F3")
    key("Home")
    capture("birthsign", "magicmenu")
    return run


def build_consumption_scenario(profile: str) -> dict:
    """Stack the same health effect from clothing, bottles, food and a scroll."""
    run, key, capture, _ = _inventory_session(profile, "consumption")
    run["timeout_seconds"] = 900
    actions = run["actions"]
    _supply_items(run, key, ["player.additem " + item for item in ("80578 1", "92ef 2", "33686 3", "888dc 1")])

    key("F2", 1.5)
    key("Home")
    capture("ring", "inventorymenu")
    key("Return")
    key("F3")
    key("Left")
    key("Home")
    capture("worn", "magicmenu")
    key("F2")
    for _ in range(3):
        key("Right")
    key("Home")
    capture("bottles", "inventorymenu")
    dose = r"Oblivion magic applied: source=content:oblivion\.esm:0092ef "
    for receipt in (dose, dose + "(?s:.*?)" + dose):
        actions.extend([{"type": "key", "value": "Return"},
                        _require_log(receipt),
                        {"type": "sleep", "seconds": .8}])
    key("F3")
    key("Home")
    capture("doses", "magicmenu")
    key("F2")
    key("Home")
    capture("food", "inventorymenu")
    actions.extend([{"type": "key", "value": "Return"},
                    _require_log(r"TES4 ingredient consumed: ingredient=content:oblivion\.esm:033686 magnitude=5 duration=1")])
    key("F3")
    key("Home")
    capture("eaten", "magicmenu")
    key("Right")
    key("End")
    capture("scroll", "magicmenu")
    key("Return")
    key("Tab")
    key("c")
    actions.append(_require_log(r"Oblivion magic applied: source=content:oblivion\.esm:0888dc "))
    capture("cast", settle=3)
    key("F3")
    key("Left")
    key("Home")
    capture("combined", "magicmenu")
    key("Tab")
    key("F5")
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True),
                    _require_log(r"Loading saved game 'Quicksave'(?s:.*?)TES4 UI text check: menu=hudmainmenu ")])
    capture("restored", settle=5)
    key("F3")
    key("Left")
    key("Home")
    capture("sources", "magicmenu")
    return run


def build_scripted_food_scenario(profile: str) -> dict:
    """Compare a blank effect, a start event and a delayed ability from the installed master."""
    run, key, capture, _ = _inventory_session(profile, "scripted-food")
    run["timeout_seconds"] = 900
    _supply_items(run, key, ["player.additem 13186 3", "player.additem 918f0 4", "player.additem 26b08 4"])
    actions = run["actions"]
    key("F2", 1.5)
    for _ in range(3):
        key("Right")
    for move, form, frame in (("End", "026b08", "rat"), ("Home", "013186", "felldew"),
                              ("Down", "0918f0", "apple")):
        key(move)
        capture(frame + "-before", "magicpopupmenu")
        key("Return")
        actions.append(_require_log(r"TES4 ingredient consumed: ingredient=content:oblivion\.esm:" + form))
        capture(frame, "inventorymenu")
    key("F3")
    key("Left")
    key("Home")
    capture("first", "magicmenu")
    key("End")
    capture("last", "magicpopupmenu")
    # Save before the one-second dose expires. A loaded finish event
    # should replace the script icon with Damage Health exactly once.
    key("Tab", .2)
    key("F5", .2)
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True),
                    _require_log(r"'Quicksave' is saved(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)ObScript: addspell "
                                 r"actor=dynamic:player:\w+ spell=content:oblivion\.esm:009617")])
    key("F3", 1.5)
    key("Left")
    key("Home")
    capture("damage", "magicmenu")
    return run


def build_potion_limit_scenario(profile: str) -> dict:
    """Compare four single-effect drinks with four partially instant mixtures."""
    run, key, capture, _ = _inventory_session(profile, "potion-limit")
    _supply_items(run, key, ["player.additem 7fc0f 8", "player.additem 92ef 8"])
    mead = profile != "standard"
    key("F2", 1.5)
    for _ in range(3):
        key("Right")
    key("Home" if mead else "End")
    capture("bottle", "magicpopupmenu")
    for _ in range(4):
        key("Return")
    capture("four")
    key("Return")
    capture("limit", "messagemenu")
    key("Return")
    capture("dismissed")
    key("Tab", 3)
    capture("timers")
    key("F2", 1.5)
    key("End")
    capture("health", "magicpopupmenu")
    # Only two of the three effects of each Mead are still active.
    # All four one-effect health potions still occupy their slots.
    if mead:
        key("Return")
        capture("allowed")
    key("Return")
    notice = "TES4 UI text check: menu=messagemenu labels=[1-9]"
    run["actions"].append(_require_log(notice + "(?s:.*?)" + notice))
    capture("again")
    key("Return")
    key("F3")
    key("Left")
    key("Home")
    capture("sources", "magicmenu")
    key("Tab", 1.5)
    capture("after")
    key("F5")
    run["actions"].append(_require_log("'Quicksave' is saved"))
    return run


def build_quest_drink_scenario(profile: str) -> dict:
    """Use the quest notice, two object-scripted drinks and a timed cure in the prison."""
    run, key, capture, _ = _inventory_session(profile, "quest-drinks")
    run["timeout_seconds"] = 900
    _supply_items(run, key, ["player.additem 977e4 3", "player.additem 185dcd 3",
                             "player.additem 7fc0f 3", "player.additem 92ef 3", "player.additem 3356a 2"])
    actions = run["actions"]
    capture("vintage", "questaddedmenu")
    # Exercise both acknowledging and explicitly replacing the Tutorial.
    if profile != "standard":
        key("Down")
    key("Return", 1.5)
    capture("world")
    key("F2", 1.5)
    for _ in range(3):
        key("Right")
    for index, frame in enumerate(("cure", "sap", "mead", "wine", "health")):
        key("Home" if index == 0 else "Down")
        capture(frame, "magicpopupmenu")
        if frame in ("cure", "mead", "wine"):
            key("Return")
            capture(frame + "-used", "inventorymenu")
    key("F3")
    key("Left")
    key("Home")
    capture("active", "magicmenu")
    key("End")
    capture("last", "magicpopupmenu")
    key("Tab", .2)
    key("F5", .2)
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True)])
    # The first HUD update runs underneath the loading screen, and the
    # fading cure can occupy a slot for several more frames. Wait for
    # the four remaining icon/clock pairs on the empty-handed HUD.
    actions.append(_require_log(r"'Quicksave' is saved(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)"
                                r"TES4 UI text check: menu=hudmainmenu labels=\d+ images=22 "))
    capture("reloaded")
    key("F3", 1.5)
    key("Left")
    key("Home")
    capture("drains", "magicmenu")
    key("Down")
    capture("sources", "magicpopupmenu")
    return run


def build_ability_food_scenario(profile: str) -> dict:
    """Exercise a mixed ability, a scripted ability and a lethal inventory message."""
    run, key, capture, _ = _inventory_session(profile, "ability-food")
    run["timeout_seconds"] = 1200
    _supply_items(run, key, ["player.additem 4a863 3", "player.additem 5589a 4"])
    actions = run["actions"]
    player = r"actor=dynamic:player:\w+ spell=content:oblivion\.esm:"
    key("F2", 1.5)
    for _ in range(3):
        key("Right")
    key("End")
    key("Return")
    actions.append(_require_log("ObScript: addspell " + player + "04b083"))
    key("F3")
    key("Left")
    key("End")
    capture("heart", "magicpopupmenu")
    key("Tab")
    actions.append(_require_log("ObScript: addspell " + player + "04b084"))
    actions.append(_require_log("ObScript: removespell " + player + "04b084"))
    key("F3", 1.5)
    key("Home")
    capture("strength", "magicmenu")
    key("Tab")
    actions.append(_require_log(r"event=scripteffectfinish unit=content:oblivion\.esm:04b085@"))
    capture("expired", "hudmainmenu")
    key("F2", 1.5)
    key("Home")
    key("Return")
    actions.append(_require_log("ObScript: addspell " + player + "06a7ec"))
    key("F3")
    key("Home")
    capture("control", "magicmenu")
    key("Tab")
    actions.append(_require_log("ObScript: addspell " + player + "055fea"))
    key("F5")
    actions.append(_require_log("'Quicksave' is saved"))
    key("F3", 1.5)
    key("End")
    capture("rapture", "magicpopupmenu")
    key("F2")
    key("Home")
    key("Return")
    capture("second", "inventorymenu")
    key("Return")
    actions.append(_require_log(r"native death callback: .*actor=dynamic:player:"))
    capture("overdose", "messagemenu")
    key("Escape")
    capture("paused-overdose", "pausemenu")
    # The item killed the player with inventory still open. Neither
    # Escape nor Return should resume play. Load is the first live row.
    key("Escape")
    capture("blocked")
    key("Return")
    capture("load-list", "loadmenu", changed_from="blocked")
    key("Return")
    actions.append(_require_log(r"menu=loadmenu(?s:.*?)menu=messagemenu labels=3 "))
    capture("confirm-load", changed_from="load-list")
    key("Return")
    actions.append(_require_log(r"native death callback:(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)" + HUD))
    capture("revived", settle=5, changed_from="confirm-load", minimum=30)
    key("Escape")
    capture("alive-pause", "pausemenu", changed_from="revived")
    key("Return")
    capture("alive", changed_from="alive-pause")
    return run


def build_wortcraft_scenario(profile: str) -> dict:
    """Eat raw ingredients in the prison, lower Alchemy and reload the saved doses."""
    run, key, capture, _ = _inventory_session(profile, "wortcraft")
    run["timeout_seconds"] = 900
    _supply_items(run, key, ["player.setav alchemy 100", "player.setav luck 50",
                              "player.additem a7933 3", "player.additem 33664 2",
                              "player.additem 33672 2", "player.additem 2ee72 2", "player.additem a792c 2"])
    key("F2", 1.5)
    for _ in range(3):
        key("Right")
    key("Home")
    capture("ingredients", "inventorymenu")

    # Every stack stays in the list. Use the first one twice to check
    # independent applications behind a single Resist Disease symbol.
    actions = run["actions"]
    for i, form in enumerate(("0a7933", "0a7933", "033664", "033672", "02ee72", "0a792c")):
        if i > 1:
            key("Down")
        receipt = r"TES4 ingredient consumed: ingredient=content:oblivion\.esm:" + form + " "
        actions.extend([{"type": "key", "value": "Return"},
                        _require_log(receipt + "(?s:.*?)" + receipt if i == 1 else receipt),
                        {"type": "sleep", "seconds": .7}])
    capture("used", "inventorymenu")
    key("F3")
    key("Left")
    key("Home")
    capture("effects", "magicmenu")
    key("Down")
    capture("seeds", "magicpopupmenu")
    _supply_items(run, key, ["player.setav alchemy 25"])
    capture("lowered", "magicmenu")
    key("Tab")
    key("F5")
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True),
                    _require_log(r"Loading saved game 'Quicksave'(?s:.*?)TES4 UI text check: menu=hudmainmenu ")])
    key("F3", 1.5)
    key("Left")
    key("Home")
    key("Down")
    capture("restored", "magicmenu")
    return run


def build_tome_scenario(profile: str, index: int) -> dict:
    """Decline and then learn Decaying Taint, read Quarra's Aura and reload."""
    run, key, capture, _ = _inventory_session(profile, "tomes")
    actions = run["actions"]
    _supply_items(run, key, [f"player.additem {index:02x}{book} 1" for book in ("0012ae", "00127c")])

    # A repeated layout can have identical label counts. Wait for the
    # corresponding opening of this exact book before sampling its pixels.
    decaying = r"M13 native book page: base=FormId:0x[0-9a-f]+0012ae first=1 pages=1\b"
    aura = r"M13 native book page: base=FormId:0x[0-9a-f]+00127c first=1 pages=2\b"

    def open_tomes(name):
        key("F2")
        key("Left")
        key("Home")
        capture(name, "inventorymenu")
        key("Return")

    open_tomes("tomes")
    actions.append(_require_log(decaying))
    capture("offer", "messagemenu")
    key("Down")
    key("Return")
    capture("declined", "bookmenu")
    key("BackSpace")
    key("Return")
    actions.append(_require_log(decaying + "(?s:.*?)" + decaying))
    capture("again", "messagemenu")
    actions.extend([{"type": "key", "value": "Return"},
                    _require_log(r"ObScript: addspell actor=dynamic:player:\w+ spell=content:dlcspelltomes\.esp:00120b")])
    capture("added", settle=.9)
    capture("learned", settle=4)
    key("BackSpace")
    key("Down")
    key("Return")
    actions.append(_require_log(aura))
    capture("effects-question", "messagemenu")
    key("Down")
    key("Return")
    capture("effects", "bookmenu")
    key("BackSpace")
    key("Tab")
    key("F3")
    capture("magic", "magicmenu")
    key("Tab")
    key("F5")
    actions.extend([_require_log("'Quicksave' is saved"), {"type": "sleep", "seconds": 1.5},
                    {"type": "key", "value": "F9"}, _require_log(HUD, fresh=True),
                    {"type": "sleep", "seconds": 5}])
    open_tomes("restored")
    actions.append(_require_log("'Quicksave' is saved(?s:.*?)" + decaying))
    capture("reread", "bookmenu")
    return run


def build_quest_item_scenario(profile: str) -> dict:
    """Exercise two protected slots, an OnEquip modal and a saved quest flag change."""
    run, key, capture, _ = _inventory_session(profile, "quest-items")
    actions = run["actions"]
    _supply_items(run, key, ("player.additem 250a0 1", "player.additem 22db5 1"))
    key("F2", 1.5)
    key("Right")
    key("Right")
    key("Home")
    capture("amulet", "inventorymenu")
    # Pickup banners have an item picture. A refusal is the next
    # text-only notice and can be queued behind both pickups.
    banner = "TES4 UI text check: menu=hudsubtitlemenu labels=1 images=0 "
    key("Delete")
    actions.append(_require_log(banner))
    capture("protected", settle=.55)
    key("Return")
    actions.append(_require_log(r"event=onequip unit=content:oblivion\.esm:027589@"))
    # Ignore a refusal still visible behind the amulet message. Wait
    # for the notice from the script's separate UnequipItem command.
    unequip = r"unequipitem owner=dynamic:player:\w+ item=content:oblivion\.esm:0250a0 changed=true"
    notice = unequip + "(?s:.*?)" + banner
    actions.append(_require_log(notice))
    capture("slipped", "messagemenu", settle=.5)
    key("Tab")
    capture("still-open")
    key("Return", 1.5)
    capture("back")
    key("Left")
    key("Home")
    capture("arrow")
    key("Delete")
    notice += "(?s:.*?)" + banner
    actions.append(_require_log(notice))
    capture("denied", settle=.55)
    key("Return")
    actions.append(_require_log(notice + "(?s:.*?)" + banner))
    capture("blocked", settle=.5)
    key("Tab", 2)
    # The Ultimate Heist changes this flag when the player stands on
    # the pressure plate. Reproduce that state in this disposable save.
    _supply_items(run, key, ("setquestobject 22db5 0",))
    key("F5")
    saved = "'Quicksave' is saved"
    actions.append(_require_log(saved))
    key("F9")
    loaded = saved + "(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)" + HUD
    actions.append(_require_log(loaded))
    capture("loaded", settle=2.5)
    key("F2", 1.5)
    key("Right")
    key("Home")
    capture("unprotected")
    key("Delete", 1.4)
    capture("dropped")
    key("Tab", 2.5)
    key("F5")
    actions.append(_require_log(loaded + "(?s:.*?)" + saved))
    return run


COATING = "TES4 weapon poison applied: poison=content:oblivion.esm:08dc73 "


def build_hotkey_scenario(profile: str) -> dict:
    """Bind a bow, dagger and greater power, then check the saved wheel and HUD."""
    run, key, capture, pause = _inventory_session(profile, "hotkeys")
    run.update(timeout_seconds=1100, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    press = _controller_input(run, actions)

    def keys(sequence):
        for value in sequence.split():
            key(value, .9)

    _supply_items(run, key, ("player.additem 25231 1", "player.additem 19171 1",
                             "player.additem 17829 17", "player.additem 8dc73 3"))
    # The tutorial polls for iron arrows during gameplay. Give the quest
    # its turn before opening inventory, which would suspend that poll.
    actions.append(_require_log(r"setstage quest=content:oblivion\.esm:01e723 stage=52\b"))
    capture("lesson", "questaddedmenu")
    keys("Return F2 Right Home Return Down")
    capture("bow", "inventorymenu")
    press("y")
    capture("wheel", "quickkeysmenu")
    press("a")
    capture("bound")
    press("b")
    keys("Down 2 Tab 2")
    capture("blade")
    key("1")
    capture("ranged")

    # The first prompt defaults to No. Choose Yes on the next attempt
    # and check the warning on trying to coat the same weapon again.
    keys("F2 Right Right Home Return")
    capture("question", "messagemenu")
    pause("question")
    key("Return")
    capture("cancel", changed_from="resumed-question")
    keys("Home Return Up Return")
    actions.append(_require_log(re.escape(COATING)))
    capture("accept")
    keys("Home Return")
    capture("twice", changed_from="accept")
    keys("Return Tab")
    capture("hud", changed_from="twice")
    keys("F3 Home 3 Tab 3")
    capture("spell")
    _save_and_reload(actions)
    capture("loaded", settle=3)
    keys("F2 Right Home Down")
    capture("reworn")
    press("y")
    capture("rewheel")
    press("dpad_right")
    capture("choice")
    press("dpad_right")
    capture("magicchoice")
    press("b b")
    key("2")
    capture("blade2")
    key("1")
    capture("bow2")
    return run


def build_item_scenario(profile: str) -> dict:
    """Read a carried book and use maintenance tools from a fresh prison inventory."""
    run, key, capture, pause = _inventory_session(profile, "items")
    # The Old Ways, a filled petty soul gem, repair hammers and two pieces
    # of apparel from the base master. The gauntlets and doublet both need
    # to fit in two lines. The copies live only in this process. No quicksave.
    _supply_items(run, key, ("player.additem 2458e 1", "player.additem 382d1 1", "player.additem c 2",
                             "player.additem 45df7 1", "player.additem 4898b 1"))
    key("F2")
    capture("inventory", "inventorymenu")
    key("Right")
    key("Right")
    key("Home")
    capture("apparel")
    key("Right")
    key("Right")
    key("Home")
    capture("misc")
    key("Return")
    capture("book", "bookmenu")
    key("End")
    capture("last")
    pause("last")
    key("Tab")
    capture("still-reading")
    key("BackSpace")
    capture("returned")
    key("End")
    capture("hammer")
    key("Return")
    capture("repair", "repairmenu")
    pause("repair")
    key("BackSpace")
    key("Home")
    key("Down")
    capture("gem")
    key("Return")
    capture("recharge", "rechargemenu")
    pause("recharge")
    key("BackSpace")
    key("Tab")
    capture("world")
    return run


ARROW_PURCHASE = (r"TES4 merchant trade committed: merchant=content:oblivion\.esm:0234fc "
                  r"chest=content:oblivion\.esm:024c4b item=content:oblivion\.esm:017829 "
                  r"count=(\d+) gold=(\d+) buying=true")


def _save_and_reload(actions, number=1):
    # SDL can acknowledge key release after the save has finished.
    # Anchor on the corresponding save rather than a later log offset.
    saved = "(?s:.*?)".join(["'Quicksave' is saved"] * number)
    loaded = saved + "(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)" + HUD
    actions.extend([{"type": "key", "value": "F5"}, _require_log(saved),
                    {"type": "sleep", "seconds": 2}, {"type": "key", "value": "F9"},
                    _require_log(loaded), {"type": "sleep", "seconds": 5}])


def build_altar_scenario(profile: str) -> dict:
    """Use a Sigil Stone on worn apparel and create and edit a custom spell."""
    run, key, capture, pause = _inventory_session(profile, "altar")
    actions = run["actions"]
    run.update(timeout_seconds=900, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)

    def keys(sequence):
        for value in sequence.split():
            key(value, .85)

    def name(text):
        key("n")
        actions.append(_require_log("menu=texteditmenu labels=[1-9]"))
        actions.append({"type": "type", "value": text})
        key("Return")

    _supply_items(run, key, ("player.additem f 5000", "player.additem 42057 1"))
    keys("F2 Right Right Right Right Home")
    capture("misc", "inventorymenu")
    key("Return")
    capture("stone", "sigilstonemenu")
    pause("stone")
    key("Return")
    capture("items", "repairmenu")
    keys("Home Return")
    capture("selected")
    name("Fire Shield")
    capture("named")
    key("c")
    actions.append(_require_log(r"Oblivion item enchanted: .* gold=0 effects=1 sigil=1"))
    capture("created")
    key("Tab")

    _supply_items(run, key, ("showspellmaking",))
    capture("spell", "spellmakingmenu")
    keys("End Return")
    capture("effect", "effectsettingmenu")
    pause("effect")
    keys("Down Right Down Right")
    capture("modified")
    key("Return")
    capture("added")
    keys("Right Return")
    capture("edit")
    key("BackSpace")
    capture("review")
    name("Restore Health")
    capture("spellnamed")
    key("c")
    actions.append(_require_log(r"Oblivion spell created: id=dynamic:shared-item:\w+ cost=7 gold=21 effects=1"))
    capture("made")
    keys("F3 End")
    capture("spellbook", "magicmenu")
    key("Tab")
    _save_and_reload(actions)
    keys("F3 End")
    capture("loaded", "magicpopupmenu")
    return run


def _read_orrery_letter(actions, key, capture, *, track=False):
    # Persuasion, jail and alchemy all raise the tutorial quest past
    # stage 88. Wait for the next GameMode update after the service.
    actions.append(_require_log(
        r"setstage quest=content:dlcorrery\.esp:11b9fb stage=10\b(?s:.*?)menu=questaddedmenu labels=[1-9]"))
    key("Home")
    capture("letter", settle=2)
    if track:
        key("Down")
    key("Return")


def build_workshop_scenario(profile: str, *, orrery=False) -> dict:
    """Brew three times from one recipe, enchant a dagger and check the results after a reload."""
    run, key, capture, pause = _inventory_session(profile, "workshop")
    actions = run["actions"]
    run.update(timeout_seconds=950, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)

    def keys(sequence):
        for value in sequence.split():
            key(value, .85)

    _supply_items(run, key, ("player.additem f 5000", "player.additem 105e3 1", "player.additem 3365d 3",
                             "player.additem 23d89 3", "player.additem 19171 1", "player.additem 382d1 1"))
    keys("F2 Right Right Right Home")
    capture("apparatus", "inventorymenu")
    key("Return")
    capture("tutorial", "questaddedmenu")
    key("Return")
    capture("mix", "alchemymenu")
    key("Return")
    capture("first", "repairmenu")
    key("Return")
    capture("apple")
    key("Return")
    capture("second")
    pause("second")
    keys("End Return")
    capture("recipe")
    pause("recipe")
    key("c")
    capture("success")
    keys("c c")
    mixed = r"Oblivion mixture created: .* ingredients=2 effects=1 poison=0"
    actions.append(_require_log("(?s:.*?)".join([mixed] * 3)))
    capture("spent")
    key("BackSpace")
    capture("potions")
    key("Tab")
    if orrery:
        _read_orrery_letter(actions, key, capture)
        capture("back", changed_from="letter")

    _supply_items(run, key, ("showenchantment",))
    capture("altar", "enchantmentmenu")
    key("i")
    capture("choose")
    keys("Home Return")
    capture("item")
    key("g")
    capture("gem")
    key("Return")
    capture("ready")
    keys("Home Down Return")
    capture("settings", "effectsettingmenu")
    key("Return")
    capture("added")
    key("n")
    capture("name", "texteditmenu")
    actions.append({"type": "type", "value": "Fire Damage"})
    key("Return")
    capture("named")
    key("c")
    actions.append(_require_log(r"Oblivion item enchanted: .* gold=[1-9]\d* effects=1 sigil=0"))
    capture("created")
    # The open session remembers the potions tab. After loading,
    # the inventory opens at All Items again.
    keys("F2 Left Left Home")
    capture("weapons")
    key("Tab")
    _save_and_reload(actions)
    keys("F2 Right Home")
    capture("loaded")
    keys("Right Right End")
    capture("brews")
    return run


def build_progression_scenario(profile: str) -> dict:
    """Create and reload a class, earn a perk from a book and level up by sleeping."""
    run, key, capture, pause = _inventory_session(profile, "progression")
    actions = run["actions"]
    run.update(timeout_seconds=1250, sdl_input_timeout_seconds=180)
    run["environment"]["OPENMW_OBLIVION_UI_SAFE_ZONE"] = "1"
    press = _controller_input(run, actions)

    def keys(sequence):
        for value in sequence.split():
            key(value, .85)

    actions.append(_require_log("menu=hudsafezone labels=0 images=8 "))
    capture("safe")
    _supply_items(run, key, ("showclassmenu",))
    capture("tutorial", "questaddedmenu")
    key("Return")
    capture("class", "classmenu")
    pause("class")
    key("c")
    capture("skills", "skillsmenu")
    keys("Down Return")  # Magic
    capture("attributes")
    keys("space Down Return")  # Agility and Intelligence
    capture("majors")
    pause("majors")
    # Pick the seven magic skills in the alphabetical list.
    key("Home")
    for steps in (1, 1, 6, 1, 3, 4, 1):
        for _ in range(steps):
            key("Down")
        key("space")
    capture("chosen")
    keys("Down space")
    capture("eighth", "messagemenu")
    keys("Return Return")
    capture("name", "texteditmenu")
    key("Escape")
    capture("cancel")
    keys("Right Return")
    capture("create")
    keys("Down Return")
    capture("declined")
    keys("c Right Right Right Return Return")
    capture("preview")
    keys("Return Down Return")
    key("F1", 2)
    capture("page", "statsmenu")
    key("Tab")
    _save_and_reload(actions)
    key("F1")
    capture("restored")
    key("Tab")

    # One reading of Biography of the Wolf Queen reaches Apprentice.
    # Dismissing the book with B selects the controller perk layout.
    _supply_items(run, key, ("player.setav speechcraft 24", "player.additem 2454b 1",
                             "player.setfactionrank 22296 0", "modpcskill alchemy 10"))
    capture("ready")
    keys("F2 Right Right Right Right Home")
    capture("book", "inventorymenu")
    press("a")
    capture("read", "bookmenu")
    press("b")
    capture("perk", "skillperkmenu")
    press("start")
    capture("paused-perk", "pausemenu")
    press("start")
    capture("resumed-perk")
    press("a")
    capture("back")
    key("Tab")

    # Aim at a guild bed in Chorrol. Activate and sleep for one hour.
    _supply_items(run, key, ("player.moveto 3fe23 -25 106 5",))
    _supply_items(run, key, ("player.setangle z 166", "player.setangle x 33"))
    capture("bed")
    key("space")
    capture("duration", "sleepwaitmenu")
    key("Return")
    actions.append(_require_log("M13 native rest hour: sleeping=true completed=1 total=1"))
    capture("level", "levelupmenu")
    pause("level")
    keys("2 3 6")
    capture("increases")
    key("Return", 3)
    key("F1")
    capture("stats")
    key("Tab")
    _save_and_reload(actions, 2)
    key("F1")
    capture("loaded")
    return run


def _shop_visit(profile: str, label: str, ref: int, destination: str, services: int):
    from oblivion_ui_observer import HELPER
    from oblivion_ui_route import aim, branch, hold, key, repeat, sleep, wait

    run, press, capture, pause = _inventory_session(profile, label)
    actions = run["actions"]
    run.update(timeout_seconds=850, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)

    # The same read-only camera observer as the full course. The SDL
    # driver sends relative mouse motion and keyboard movement.
    observer = ("local ui=(function()\n" + HELPER.read_text() + "\nend)()\n"
                f"local function approach() ui.approachMerchant({ref:#x}) end\n"
                "return { engineHandlers = { onFrame = approach } }\n")
    run["files"][0]["content"] += 'data="{output}/test-data"\ncontent=service-observer.omwscripts\n'
    run["files"][1]["content"] += "\n[Input]\ncamera sensitivity = 0.05\n"
    run["files"].extend([
        {"path": "test-data/service-observer.omwscripts", "content": "PLAYER: scripts/observe_service.lua\n"},
        {"path": "test-data/scripts/observe_service.lua", "content": observer.replace("{", "{{").replace("}", "}}")},
    ])

    def keys(sequence):
        for value in sequence.split():
            press(value, .9)

    press("grave", 1.5)
    for command in ("set GameHour to 12", "player.additem f 5000", destination):
        receipt = "Console command succeeded: " + re.escape(command)
        run["expected_log"].append(receipt)
        actions.extend([{"type": "type", "value": command}, sleep(.7), key("Return"), wait(receipt), sleep(1.2)])
    press("grave", 3)

    def greet():
        actions.extend([
            repeat("Merchant approach ready", [
                wait("Merchant aim", 40, fresh=True), aim("Merchant"), sleep(.3),
                wait("Merchant aim", 20, fresh=True),
                branch("Merchant approach", 20, align=[sleep(.12)], walk=[hold("w", .6)],
                       step=[hold("w", .2)], ready=[sleep(.1)]),
            ], 42, 230, fresh=True),
            sleep(.5), key("space"),
            wait(rf"Native dialogue options ready: topics=\d+ services={services}\b", 60, fresh=True),
        ])

    return run, press, capture, pause, keys, greet


def build_service_scenario(profile: str) -> dict:
    """Visit Fire and Steel during business hours using the prison save."""
    from oblivion_ui_route import key, sleep, wait

    run, press, capture, pause, keys, greet = _shop_visit(
        profile, "services", 0x234fc, "coc ChorrolFireAndSteel", 5)
    actions = run["actions"]
    greet()
    capture("speaker", "dialogmenu")
    keys("Right Right Return")
    capture("shop", "containermenu")
    press("h")
    capture("haggle", "negotiatemenu")
    pause("haggle")
    keys("BackSpace Home Return")
    # The level-one chest contains a replenishing arrow stack as well
    # as ammo from leveled lists. Ask for the whole merged row twice.
    capture("quantity", "quantitymenu")
    pause("quantity")
    keys("End Return")
    capture("ask", "messagemenu")
    press("Down")
    capture("decline")
    pause("decline")
    press("Return")
    capture("declined")
    keys("Home Return End Return")
    capture("again")
    press("Return")
    actions.append(wait(ARROW_PURCHASE, 30))
    capture("bought")
    press("Tab")
    capture("returned")
    keys("Right Return")
    capture("repair", "repairmenu")
    pause("repair")
    press("BackSpace")
    capture("services")
    keys("Right Return")
    capture("lesson", "trainingmenu")
    pause("lesson")
    for number in range(1, 6):
        press("Return")
        actions.append(wait(rf"TES4 training purchased: skill=\d+ base=\d+ lessons={number} cost=\d+"))
        capture(f"trained-{number}")
        press("Return")
    capture("limit")
    pause("limit")
    press("Return")
    capture("done")
    press("BackSpace")
    capture("outside-dialogue")
    actions.extend([key("F5"), wait("'Quicksave' is saved", 240), sleep(1.5),
                    key("F9"), wait(HUD, 300, fresh=True), sleep(4)])
    greet()
    keys("Right Right Return")
    capture("reloaded")
    return run


def build_spell_shop_scenario(profile: str, *, orrery=False) -> dict:
    """Play a persuasion round at Edgar's Discount Spells before buying a spell."""
    run, press, capture, pause, keys, greet = _shop_visit(
        profile, "spell-shop", 0x1fbac, "player.moveto 1fbac 0 -96 0", 3)
    actions = run["actions"]
    greet()
    capture("speaker", "dialogmenu")
    keys("Right Return")
    for step in (110, 120, 130):
        actions.append(_require_log(rf"setstage quest=content:oblivion\.esm:01e723 stage={step}\b"))
        capture(f"tutorial-{step}", "questaddedmenu")
        press("Return")
    capture("round", "persuasionmenu")
    pause("round")
    press("Return")
    for number in range(1, 5):
        capture(f"wedge-{number}")
        press(str(number), 1.25)
    capture("complete")
    keys("BackSpace Right Return")
    capture("shop", "spellpurchasemenu")
    pause("shop")
    press("h")
    capture("haggle", "negotiatemenu")
    keys("BackSpace Home Return")
    capture("ask", "messagemenu")
    keys("Down Return")
    capture("declined", "magicpopupmenu")
    keys("Home Return Return")
    actions.append(_require_log(r"TES4 spell purchase: spell=content:oblivion\.esm:0a9789 price=\d+"))
    capture("bought")
    keys("BackSpace BackSpace")
    if orrery:
        _read_orrery_letter(actions, press, capture)
    capture("world", changed_from="letter" if orrery else None)
    _save_and_reload(actions)
    greet()
    keys("Right Right Return")
    capture("reloaded")
    return run


def build_exploration_scenario(profile: str) -> dict:
    """Pick the Chorrol guild chest and dive and resurface off Weye."""
    from oblivion_ui_route import repeat, sleep

    run, key, capture, pause = _inventory_session(profile, "exploration")
    actions = run["actions"]
    run.update(timeout_seconds=1100, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)
    # Join the guild before activating its chest. Only the camera and
    # location are set here. Resolve the actual lock through the menu.
    _supply_items(run, key, ("player.additem a 50", "player.setfactionrank 22296 0", "player.moveto 94023 -108 5 6"))
    _supply_items(run, key, ("player.setangle z 92", "player.setangle x 37"))
    capture("target", "hudinfomenu")
    key("space")
    capture("lesson", "questaddedmenu")
    key("Return")
    capture("lock", "lockpickmenu")
    pause("lock")
    key("Right")
    key("Up")
    capture("moved")
    key("BackSpace")
    actions.append(_require_log(r"result=lockpick_cancelled ref=content:oblivion\.esm:094023"))
    capture("leave")
    _supply_items(run, key, ("player.setav security 100", "player.additem b 1"))
    key("space")
    capture("skeleton")
    # X can fail even at Security 100. Retry through the UI with an
    # unbreakable pick and stop as soon as the engine accepts the attempt.
    actions.append(repeat(r"result=lockpick_auto_opened ref=content:oblivion\.esm:094023",
                          [{"type": "gamepad_button", "value": "x"}, sleep(1)], 15, 60, fresh=True))
    capture("opened", "containermenu")
    key("Tab")
    # The Weye marker is well above the lake. Go east and north of
    # it into open water with the lake bed safely below the player.
    _supply_items(run, key, ("set GameHour to 12", "player.moveto ac544 2688 1536 -1041"))
    actions.append(_require_log("menu=breathmenu labels=0 images=2 "))
    capture("swim")
    capture("dive", settle=6)
    _supply_items(run, key, ("player.setpos z 130",))
    capture("air")
    actions.extend([{"type": "key", "value": "F5"}, _require_log("'Quicksave' is saved"), sleep(2)])
    return run


BOUNTY_LABEL = (44, 36, 465, 85)


def _approach_guard(run, key, bounty):
    # Let the live guard select his dialogue regardless of the route
    # his AI package takes through the castle.
    _supply_items(run, key, ("player.setangle z 0", "28c83.moveto player 0 92 0",
                             "28c83.setangle z 180", f"player.setcrimegold {bounty}"))
    run["actions"].append(_require_log(f"message text=Current Bounty: {bounty} buttons=0"))


def _guard_session(profile, name):
    run, key, capture, pause = _inventory_session(profile, name)
    run.update(timeout_seconds=1120, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    _supply_items(run, key, ("set GameHour to 12", "player.additem f 900", "player.additem a 5",
                             "coc ChorrolCastleGreatHall"))
    capture("hall", settle=4)
    _approach_guard(run, key, 250)
    capture("accused", "dialogmenu", settle=.5)
    actions.append(_require_log(r"Native dialogue options ready: topics=3 services=0"))
    capture("choices", settle=.4)
    return run, key, capture, pause


def _approach_sleeper(run, key, capture):
    # Angalmo sleeps near the Chorrol guild entrance at three in the morning.
    _supply_items(run, key, ("player.setpos x -526", "player.setpos y 431",
                             "player.setangle z -1.55", "player.setangle x 34"))
    capture("sleeper")


SLEEPER_HIT = r"M15 melee hit committed: actor=dynamic:player:\w+ .* victim=content:oblivion\.esm:023508 "
SLEEPER_ARROW = r"M15 Player arrow impact: id=(\d+) target=content:oblivion\.esm:023508 damage=([\d.]+)"


def build_sneak_scenario(profile: str, weapon: str) -> dict:
    """Strike the same sleeper from a fresh save with each physical attack type."""
    run, key, capture, _ = _inventory_session(profile, "sneak-" + weapon)
    run.update(timeout_seconds=840, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    commands = ["set GameHour to 3"]
    if weapon == "bow":
        commands += ["player.additem 25231 1", "player.additem 17829 17",
                     "player.equipitem 25231", "player.equipitem 17829"]
    elif weapon == "dagger":
        commands += ["player.additem 19171 1", "player.equipitem 19171"]
    elif weapon != "fists":
        raise ValueError(weapon)
    _supply_items(run, key, commands)
    if weapon == "bow":
        actions.append(_require_log(r"setstage quest=content:oblivion\.esm:01e723 stage=52\b"))
        capture("lesson", "questaddedmenu")
        key("Return", 1.1)
    _supply_items(run, key, ["coc ChorrolMagesGuild"])
    actions.append(_require_log("Loading cell ChorrolMagesGuild"))
    capture("guild", settle=4)
    _approach_sleeper(run, key, capture)
    key("Control_L", 1.6)
    capture("aim")
    key("f", 2)
    capture("ready")
    actions.append({"type": "mouse_down"})
    if weapon == "bow":
        capture("draw", settle=2.5)
    else:
        actions.append({"type": "sleep", "seconds": .22})
    actions.append({"type": "mouse_up"})
    hit = SLEEPER_ARROW if weapon == "bow" else SLEEPER_HIT
    actions.append(_require_log(hit + r"(?s:.*?)menu=hudsubtitlemenu labels=1 images=0 "))
    capture("strike", settle=.32)
    capture("alert", settle=.6)
    capture("result", settle=3)
    return run


def build_vampire_scenario(profile: str) -> dict:
    """Let the installed quest handle both dreams, hunger and a single feeding."""
    run, key, capture, pause = _inventory_session(profile, "vampire")
    run.update(timeout_seconds=1100, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    _supply_items(run, key, ("set GameHour to 3", "player.addspell 3db3d", "coc ChorrolMagesGuild"))
    actions.append(_require_log("Loading cell ChorrolMagesGuild"))
    capture("infected", settle=4)
    for level, frame in enumerate(("dream", "dreamtwo"), 1):
        command = f"set PCVampire to {level}"
        _supply_items(run, key, (command,))
        actions.append(_require_log(command + r"(?s:.*?)ObScript: messagebox (?s:.*?)menu=messagemenu labels=2 "))
        capture(frame, changed_from="infected" if level == 1 else "awaken")
        key("Return")
        capture("awaken" if level == 1 else "hunger", changed_from=frame)

    _approach_sleeper(run, key, capture)
    key("Control_L", 1.5)
    key("space")
    capture("alternate", changed_from="sleeper")
    pause("alternate")
    key("End")
    key("Return", 1)
    capture("pocket", "containermenu")
    key("Tab")
    key("Control_L", 1.5)
    key("space")
    capture("choice", changed_from="sleeper")
    key("Home")
    key("Return")
    actions.append(_require_log(r"Native vampire feeding: group="))
    # A second press while the bite is playing should not reopen the
    # interaction menu or count as another meal.
    key("space", .25)
    capture("feeding", settle=.45, changed_from="choice")
    actions.append(_require_log(r"removespell .*spell=content:oblivion\.esm:03bed9(?s:.*?)ObScript: messagebox "))
    capture("fed", changed_from="choice")
    key("Return")
    capture("done", changed_from="fed")
    _save_and_reload(actions)
    capture("loaded")
    key("F3")
    key("Left")
    key("Home")
    capture("condition", "magicpopupmenu")
    return run


def build_pockets_scenario(profile: str) -> dict:
    """Compare the ordinary apple with the weightless Poisoned Apple in both inventories."""
    run, key, capture, pause = _inventory_session(profile, "pockets")
    run.update(timeout_seconds=1100, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    _supply_items(run, key, ("set GameHour to 3", "player.additem 3365d 1",
                             "player.additem 918f0 1", "coc ChorrolMagesGuild"))
    actions.append(_require_log("Loading cell ChorrolMagesGuild"))
    capture("arrive", settle=4)
    _approach_sleeper(run, key, capture)
    key("Control_L", 1.5)
    key("space")
    capture("pocket", "containermenu")
    pause("pocket")
    for button in ("q", "Right", "Right", "Right", "Home"):
        key(button)
    capture("place")
    key("Return")
    actions.append(_require_log("menu=messagemenu labels=2 "))
    capture("denied", changed_from="place")
    pause("denied")
    key("Return")
    capture("kept", changed_from="denied")
    key("End")
    capture("weightless")
    key("Return")
    capture("planted")
    key("e")
    key("Home")
    capture("target")
    key("Tab", 2)
    _save_and_reload(actions)
    capture("loaded")
    key("space")
    capture("again", "containermenu", settle=2)
    for button in ("Right", "Right", "Right", "Home"):
        key(button)
    capture("restored")
    key("Tab")
    key("Control_L")
    return run


def build_fine_scenario(profile: str) -> dict:
    """Pay what the guard asks, then resist an unaffordable second demand."""
    run, key, capture, _ = _guard_session(profile, "fine")
    actions = run["actions"]
    key("End")
    capture("pay")
    key("Return")
    actions.append(_require_log(r"payfine amount=250 evidence=content:oblivion\.esm:02b7b2"))
    capture("response")
    actions.append(_require_log("Loading cell ChorrolExterior12"))
    key("F1")
    actions.append(_require_log("menu=statsmenu labels=[1-9]"))
    key("Left")
    key("Home")
    capture("balance")
    key("Tab")
    key("F2")
    capture("wealth", "inventorymenu")
    key("Tab")
    key("F5")
    actions.append(_require_log("'Quicksave' is saved"))
    capture("settled", settle=2)
    # Outside the castle the next guard can be on the far side of
    # the entrance when the patrol resumes. Use the open hall again
    # for the second demand, after saving at the release point.
    _supply_items(run, key, ("coc ChorrolCastleGreatHall",))
    capture("again", settle=4)
    _approach_guard(run, key, 1200)
    actions.append(_require_log(r"Native dialogue options ready: topics=2 services=0"))
    key("End")
    capture("resist")
    key("Return")
    actions.append(_require_log(r"startcombat actor=content:oblivion\.esm:[a-f0-9]+\b"))
    capture("challenge")
    capture("attacked", settle=6)
    key("Escape")
    capture("danger", "pausemenu")
    return run


def build_arrest_scenario(profile: str, *, orrery=False) -> dict:
    """Let a guard open the arrest dialogue, choose jail and read the confiscation tutorial."""
    run, key, capture, pause = _guard_session(profile, "arrest")
    actions = run["actions"]
    capture("reading", settle=.65)
    # The original clears the bounty about three seconds into the
    # choices, even with the trailing 10 in the result script.
    capture("expired", settle=3.5)
    pause("expired")
    key("Home")
    key("Return")
    capture("reply")
    actions.append(_require_log(r"gotojail hours=48 evidence=content:oblivion\.esm:02b7b2"))
    actions.append(_require_log(r"setstage quest=content:oblivion\.esm:01e723 stage=140\b"))
    capture("learn", "questaddedmenu", settle=3)
    key("Return")
    previous = "learn"
    if orrery:
        _read_orrery_letter(actions, key, capture, track=True)
        previous = "letter"
    capture("confined", changed_from=previous, region=(-300, 245, 300, 690), minimum=22)
    if orrery:
        key("j")
        capture("orrery", "mapmenu")
        key("Return")
        capture("destination", changed_from="orrery", region=(-260, 220, 80, 600))
        key("Tab")
    key("F5")
    actions.append(_require_log("'Quicksave' is saved"))
    capture("jail", settle=2)
    return run


def build_jail_lock_scenario(profile: str) -> dict:
    """Use the retained pick on the cell door in an independent copy of the admission save."""
    run, key, capture, pause = _inventory_session(
        profile, "jail-lock", location="M10 native interior environment: cell=ChorrolCastleDungeon")
    run.update(timeout_seconds=1100, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    _supply_items(run, key, ("player.setpos x -540", "player.setpos y -1449",
                             "player.setangle z -90", "player.setangle x 16"))
    capture("gate", settle=2)
    key("space")
    actions.append(_require_log(r"setstage quest=content:oblivion\.esm:01e723 stage=70\b"))
    capture("lesson", "questaddedmenu")
    pause("lesson")
    key("Return")
    capture("ready", "lockpickmenu", changed_from="lesson")
    for i in range(1, 4):
        if i > 1:
            key("Right")
        # Follow the click cue. Playing from a wall clock would make
        # setting the pin depend on frame time and input delivery.
        actions.append({"type": "key_down", "value": "Up"})
        actions.append(dict(_require_log(f"M5 lockpick: click tumbler {i}"),
                            poll_interval_seconds=.01, timeout_seconds=8))
        actions.extend([{"type": "key_down", "value": "Return"},
                        {"type": "key_up", "value": "Up"},
                        {"type": "key_up", "value": "Return"}])
        actions.append(dict(_require_log(f"M5 lockpick: set tumbler {i}"), timeout_seconds=8))
        if i < 3:
            capture(f"pin{i}")
    actions.append(_require_log(r"result=lockpick_manual_opened ref=content:oblivion\.esm:09502f"))
    capture("unlocked")
    for button in ("F1", "Left", "Home", "Page_Down"):
        key(button)
    capture("record", "statsmenu")
    key("Tab")
    _save_and_reload(actions)
    capture("restored")
    return run


def build_release_scenario(profile: str, *, orrery=False) -> dict:
    """Restart in jail, cancel the sentence prompt, then serve the time and recover the property."""
    run, key, capture, pause = _inventory_session(
        profile, "release", location="M10 native interior environment: cell=ChorrolCastleDungeon")
    run.update(timeout_seconds=1240, sdl_input_timeout_seconds=180)
    actions = run["actions"]
    _controller_input(run, actions)
    key("F2")
    key("End")
    capture("confiscated", "inventorymenu")
    key("Tab")
    # Aim at the cell's bedroll. Only normal activation should open
    # the prison question and make it possible to serve the time.
    _supply_items(run, key, ("player.setpos x -449", "player.setpos y -1650",
                             "player.setangle z 125", "player.setangle x 58"))
    capture("bed", "hudinfomenu", settle=2)
    key("space")
    capture("serve", "messagemenu", changed_from="bed")
    pause("serve")
    key("Down")
    key("Return")
    capture("cancel", changed_from="resumed-serve")
    key("space")
    capture("retry", changed_from="cancel")
    key("Return")
    actions.append(_require_log(r"served sentence hours=48 penalties=[12]\b"))
    actions.append(_require_log(r"menu=messagemenu labels=2 "))
    # The first streamed exterior frame can still be the loading
    # picture. Focus the only reply before recording the message.
    key("Home")
    capture("losses", settle=2)
    pause("losses")
    key("Return")
    capture("free", changed_from="resumed-losses")
    for value in ("F1", "Left", "Home", "Page_Down"):
        key(value, 1)
    capture("stats", "statsmenu")
    key("Tab")
    key("F2")
    key("Home")
    capture("belongings")
    key("Tab")
    _save_and_reload(actions)
    key("F2")
    actions.append(_require_log(
        r"'Quicksave' is saved(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)menu=inventorymenu labels=[1-9]"))
    key("Home")
    capture("restored", settle=3)
    width, height, _ = PROFILES[profile]
    scale = min(width / 1280, height / 960)
    actions[-1].update(wait_for_image_seconds=45, abort_on_failure=True, wait_for_match={
        "from": "belongings.png", "box": [round(v * scale) for v in (76, 275, 657, 719)], "maximum": 5})
    if orrery:
        key("Tab")
        key("j")
        capture("orrery", "mapmenu")
        key("Return")
        capture("destination", changed_from="orrery", region=(-260, 220, 80, 600))
    return run


def build_riding_scenario(profile: str) -> dict:
    """Mount from the side and take the mounted camera through the player menus and F9."""
    run, key, capture, pause = _inventory_session(profile, "riding")
    actions = run["actions"]
    run.update(timeout_seconds=1200, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)
    _supply_items(run, key, ("set GameHour to 12", "player.moveto 3f6fd 0 -119 12"))
    # Reacquire the resident actor after the paddock streams in. The
    # first MoveTo can use the initially placed, unloaded position.
    _supply_items(run, key, ("3f6fd.setownership", "player.moveto 3f6fd 117 0 4",
                             "player.setangle z 270", "player.setangle x 9"))
    capture("approach", "hudinfomenu")
    key("space")
    actions.append(_require_log(r"M5 activation focus: result=object ref=content:oblivion\.esm:03f6fd "))
    capture("rider", settle=2, changed_from="approach")
    key("r")
    capture("saddle", changed_from="rider")
    key("F2")
    # On a busy exterior the map can need several frames after the
    # layout is ready. Compare with the unobstructed riding view.
    width, height, _ = PROFILES[profile]
    left = -width / 2 / min(width / 1280, height / 960)
    panel = (left + 130, 240, left + 512, 675)
    capture("inventory", "inventorymenu", changed_from="saddle", region=panel, minimum=28)
    key("Tab")
    key("F4")
    capture("local", "mapmenu", changed_from="saddle", region=panel, minimum=28)
    key("Right")
    key("Home")
    capture("province", changed_from="local", region=panel, minimum=16)
    pause("province")
    key("Tab")
    _save_and_reload(actions)
    capture("restored")
    scale = min(width / 1280, height / 960)
    box = [round(v * scale) + (width // 2 if i % 2 == 0 else 0)
           for i, v in enumerate((-80, 607, 80, 851))]
    actions[-1].update(wait_for_image_seconds=45, abort_on_failure=True, wait_for_match={
        "from": "saddle.png", "box": box, "maximum": 20})
    key("space")
    capture("left", settle=2, changed_from="restored")
    return run


def build_castle_scenario(profile: str) -> dict:
    """Start on the horse, select Castle Skingrad and reload outside the castle."""
    return _mounted_trip(profile, "castle", "Castle Skingrad", (717, 525))


def build_stables_scenario(profile: str) -> dict:
    """Enable travel saves, ride to an outdoor marker and stay mounted through F9."""
    return _mounted_trip(profile, "stables", "Grateful Pass Stables", (616, 472), enable_travel=True)


def _mounted_trip(profile, name, destination, target, *, enable_travel=False):
    run, key, capture, pause = _inventory_session(profile, name, location="M10 native music state music/explore")
    run.update(timeout_seconds=1200)
    actions = run["actions"]
    width, height, _ = PROFILES[profile]
    scale = min(width / 1280, height / 960)
    left = -width / 2 / scale
    panel = (left + 130, 240, left + 512, 675)
    capture("mounted")
    if enable_travel:
        # Start with all three checks off. Enable Save on Travel in the
        # gameplay menu without changing the shared preference.
        settings, = (f for f in run["files"] if f["path"] == "config/settings.cfg")
        settings["content"] += "\n[Saves]\nautosave = false\n"
        actions.append({"type": "mouse_move_absolute", "x": 8, "y": 8})
        key("Escape", 1.2)
        actions.append(_require_log("TES4 UI text check: menu=pausemenu"))
        # The mounted save is an external input. In the fresh profile
        # Load is disabled, so the second Down reaches Options.
        for command in ("Down", "Down", "Return", "Return"):
            key(command)
        capture("disabled", "gameplaymenu")
        for _ in range(6):
            key("Down")
        key("Return")
        key("Up")
        capture("enabled")
        for _ in range(3):
            key("Escape")
    key("F4", 1.5)
    capture("local", "mapmenu", changed_from="mounted", region=panel, minimum=28)
    key("Right")
    key("Home")
    capture("center", changed_from="local", region=panel, minimum=16)
    # Both destinations are on the atlas centered on the paddock.
    # The book is anchored to the left edge of the screen.
    x, y = target
    actions.append({"type": "mouse_move_absolute", "x": round(x * scale), "y": round(y * scale)})
    capture("target")
    actions.append({"type": "mouse_click"})
    capture("question", "messagemenu", changed_from="target")
    pause("question")
    key("Return")
    trip = rf"Fast travelled to {re.escape(destination)} \((?s:.*?)"
    actions.append(_require_log(trip + "menu=hudmainmenu"))
    capture("arrival", changed_from="resumed-question", region=panel, minimum=25)
    actions.append(_require_log(trip + "'Autosave' is saved"))
    capture("street", settle=4)
    key("F5")
    saved = "'Quicksave' is saved"
    actions.append(_require_log(saved))
    key("F9", 2)
    loaded = saved + "(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)"
    actions.append(_require_log(loaded + "menu=loadingmenu"))
    capture("loading", changed_from="street", region=panel, minimum=20)
    actions.append(_require_log(loaded + HUD))
    capture("restored", settle=5)
    actions[-1].update(wait_for_image_seconds=45, abort_on_failure=True, wait_for_match={
        "from": "street.png", "box": [round(v * scale) for v in (158, 281, 1090, 682)], "maximum": 18})
    return run


def build_harvest_scenario(profile: str) -> dict:
    """Harvest a placed Nirnroot and track Seeking Your Roots from its first notice."""
    run, key, capture, pause = _inventory_session(profile, "harvest")
    actions = run["actions"]
    run.update(timeout_seconds=1150, sdl_input_timeout_seconds=180)
    _controller_input(run, actions)

    # Give the renderer time to leave the loading page before aiming.
    _supply_items(run, key, ("set GameHour to 12", "player.moveto 6f1b8 12 -75 5"))
    _supply_items(run, key, ("player.setangle z -9", "player.setangle x 43"))
    capture("plant", "hudinfomenu", settle=3)
    key("space")
    actions.append(_require_log(r"kind=harvest result=harvested ref=content:oblivion\.esm:06f1b8"))
    actions.append(_require_log(r"setstage quest=content:oblivion\.esm:04e936 stage=10\b"))
    capture("picked", "questaddedmenu", changed_from="plant", region=(-380, 235, 380, 695), minimum=20)
    pause("picked")
    key("Down")
    key("Return")
    capture("gathered", changed_from="resumed-picked", region=(-380, 235, 380, 695), minimum=20)

    # J opens Active Quest. Right opens Current Quests. The first
    # record goes back to Active Quest with a return button.
    width, height, _ = PROFILES[profile]
    left = -width / 2 / min(width / 1280, height / 960)
    heading = (left + 120, 161, left + 514, 219)
    key("j")
    capture("note", "mapmenu", changed_from="gathered", region=heading)
    key("Right")
    key("Home")
    capture("current", changed_from="note", region=heading)
    key("Return")
    capture("active", changed_from="current", region=heading)
    key("BackSpace")
    capture("back", changed_from="active", region=heading)
    key("Tab")
    for value in ("F1", "Left", "End"):
        key(value, 1)
    capture("counts", "statsmenu")
    key("Tab")
    _save_and_reload(actions)
    key("j")
    actions.append(_require_log(r"'Quicksave' is saved(?s:.*?)Loading saved game 'Quicksave'(?s:.*?)menu=mapmenu labels=[1-9]"))
    # Loading, the world and the journal can all arrive after the
    # map layout receipt. Compare against the first journal entry.
    capture("restored")
    scale = min(width / 1280, height / 960)
    actions[-1].update(wait_for_image_seconds=45, abort_on_failure=True, wait_for_match={
        "from": "note.png", "box": [round(v * scale) for v in HARVEST_ENTRY], "maximum": 3})
    return run


def build_wait_scenario(profile: str) -> dict:
    """Try to wait in the air, cancel a running 24-hour wait and reopen the saved clock."""
    run = build_scenario(profile, True)
    run["name"] = f"oblivion-ui-{profile}-wait"
    run["command"].extend(["--skip-menu=1", "--load-savegame={save}"])
    run["terminate_after_actions"] = True
    width, height = run["width"], run["height"]
    zoom = min(width / 1280, height / 960)
    actions = _resume_actions()

    def capture(key, name):
        actions.extend([{"type": "key", "value": key}, {"type": "sleep", "seconds": 1.2},
                        {"type": "screenshot", "name": name + ".png", "minimum_entropy": .02}])

    def snapshot(name):
        return {"type": "screenshot", "capture": "xvfb", "name": name + ".png", "minimum_entropy": .02}

    # Wait for takeoff before sending T. A fixed delay can hit either
    # solid ground or the end of the jump depending on rendering speed.
    actions.extend([
        snapshot("grounded"), {"type": "key", "value": "e"}, _require_log(JUMP),
        {"type": "key", "value": "t"}, _require_log(AIR_WAIT),
        {"type": "sleep", "seconds": 1}, snapshot("in-air"), {"type": "key", "value": "Escape"},
        # Physics resumes on dismissal. Allow software rendering to
        # advance the rest of the jump before trying to open the clock.
        {"type": "sleep", "seconds": 12}, snapshot("landed"),
    ])
    capture("t", "before")
    capture("End", "full-day")
    capture("Return", "starting")
    actions.extend([
        _require_log(REST_HOUR + "3 total=24"),
        # The Cancel button remains live while the hour slider and Wait
        # button are disabled. Its XML position is relative to the center.
        {"type": "mouse_move_absolute", "x": round(width / 2 + 238 * zoom), "y": round(height / 2 + 147 * zoom)},
        {"type": "sleep", "seconds": .32}, {"type": "mouse_click"}, {"type": "sleep", "seconds": 2},
        {"type": "screenshot", "name": "cancelled.png", "minimum_entropy": .02},
        {"type": "key", "value": "F5"}, _require_log("'Quicksave' is saved"),
        {"type": "sleep", "seconds": 1.5}, {"type": "key", "value": "F9"},
        _require_log(HUD, fresh=True), {"type": "sleep", "seconds": 4},
    ])
    capture("t", "resumed")
    run["actions"] = actions
    run["expected_log"] = ["Selected game profile: oblivion", DUNGEON, JUMP, AIR_WAIT, WAIT_MENU, "Quitting peacefully"]
    return run


def verify_airborne_wait(log, crop):
    checks = [JUMP, "M16 native wait eligibility: flags=10 solid_ground=0", AIR_WAIT,
              "M16 native wait eligibility: flags=8 solid_ground=1", WAIT_MENU]
    for pattern in checks:
        found = re.search(pattern, log)
        if not found:
            raise ValueError(f"Unexpected airborne wait sequence, missing {pattern}")
        log = log[found.end():]
    return _check_prison_hud(crop, "in-air", ("grounded", "landed"))


def verify_wait(log: str, before: dict, after: dict) -> dict:
    """Allow input latency, but only persist the hours actually reported before Cancel."""
    ticks = [int(n) for n in re.findall(REST_HOUR + r"(\d+) total=24\b", log)]
    if not 3 <= len(ticks) < 24 or ticks != list(range(1, len(ticks) + 1)):
        raise ValueError(f"Wait did not stop cleanly after Cancel: {ticks}")
    saved, separator, resumed = log.partition("'Quicksave' is saved")
    if not separator or REST_HOUR in resumed or not re.search(WAIT_MENU, saved) or not re.search(WAIT_MENU, resumed):
        raise ValueError("Expected a stopped wait and a reopened clock after reload")
    # The fresh course starts on Last Seed 27. Even a slow cancellation
    # cannot cross a month boundary. Allow ordinary play time around F5.
    elapsed = (after["day"] - before["day"]) * 24 + after["hour"] - before["hour"]
    if (before["year"], before["month"]) != (after["year"], after["month"]) or not 0 <= elapsed - len(ticks) < .5:
        raise ValueError(f"Wait advanced {elapsed} hours after {len(ticks)} updates")
    return {"completed_hours": len(ticks), "elapsed_hours": round(elapsed, 3)}


def build_focus_scenario(profile: str) -> dict:
    """Reopen the save and close the window with a live mouse and keyboard focus."""
    run = build_scenario(profile, True)
    zoom = min(run["width"] / 1280, run["height"] / 960)
    actions = _resume_actions()

    def capture(action, name, settle=0.85):
        actions.extend([action, {"type": "sleep", "seconds": settle},
                        {"type": "screenshot", "name": name + ".png", "minimum_entropy": 0.02}])

    def map_zoom(key, count, name):
        capture({"type": "command", "command": [
            "xdotool", "key", "--repeat", str(count), "--delay", "120", key]}, name)

    for shortcut, page in TAB_PAGES:
        # Building the first paper doll also compiles its shaders on Mesa.
        capture({"type": "key", "value": shortcut}, f"{page}-1", 5 if shortcut == "F1" else 1.5)
        if page == "map":
            # Going past either limit must keep the current map attached.
            map_zoom("equal", 16, "local-near")
            map_zoom("minus", 35, "local-far")
            map_zoom("equal", 25, "local-again")
        for tab in range(2, 6):
            capture({"type": "key", "value": "Right"}, f"{page}-{tab}")
            if page == "stats" and tab == 3:
                capture({"type": "mouse_move_absolute", "x": round(224 * zoom), "y": round(611 * zoom)},
                        "hand-damage")
                capture({"type": "mouse_move_absolute", "x": round(224 * zoom), "y": round(403 * zoom)},
                        "skill-info")
                actions.append({"type": "mouse_move_absolute", "x": 8, "y": 8})
            if page == "map" and tab == 2:
                map_zoom("equal", 47, "atlas-near")
                map_zoom("minus", 50, "atlas-far")
            if page == "map" and tab == 4:
                capture({"type": "key", "value": "Return"}, "quest-selected")
                capture({"type": "key", "value": "BackSpace"}, "quest-list")
        if page == "stats":
            for key, name in (("Down", "step"), ("Page_Down", "middle"), ("End", "last"), ("Home", "first")):
                capture({"type": "key", "value": key}, "statistics-" + name)
        if page == "inventory":
            # Exercise the preview with real pointer events. Keep the entire
            # drag inside the preview, even on the narrowest profile.
            x, y = round(0.79 * run["width"]), run["height"] // 2
            drag = round(0.115 * run["width"])
            capture({"type": "command", "command": [
                "xdotool", "mousemove", str(x), str(y), "sleep", "0.3",
                "click", "--repeat", "5", "--delay", "220", "5"]}, "zoom-out", 1.25)
            capture({"type": "command", "command": [
                "xdotool", "mousedown", "1", "sleep", "0.25", "mousemove_relative", "--",
                str(drag), "0", "sleep", "0.3", "mouseup", "1"]}, "rotate", 1.25)
            capture({"type": "key", "value": "F1"}, "preview-stats", 1.25)
            actions.extend([{"type": "key", "value": "Tab"}, {"type": "sleep", "seconds": 1}])
            capture({"type": "key", "value": "F2"}, "reset", 1.25)
    # Wrap back to all spells. With this character the final two rows are
    # Flare and Heal Minor Wounds. Move off the keyboard focus with the mouse.
    capture({"type": "key", "value": "Right"}, "all-spells")
    for key, name, top in (("End", "last-spell", 652), ("Up", "previous-spell", 572)):
        capture({"type": "key", "value": key}, name)
        # A focused row can render a frame before its effect parchment.
        # Wait for the popup itself without repeating the selection.
        box = _page_region((756, top, 1051, top + 52))
        actions[-1].update(wait_for_image_seconds=10, abort_on_failure=True, wait_for_change={
            "from": "all-spells.png", "box": [round(v * zoom) for v in box], "minimum": 45})
    # Keep keyboard focus on Flare through both resizes. The Xvfb root
    # stays full size, with the game window anchored to its upper left.
    for divisor, name in ((2, "small-window"), (1, "restored-window")):
        capture({"type": "command", "command": [
            "xdotool", "search", "--onlyvisible", "--name", "OpenMW", "windowsize", "--sync",
            str(run["width"] // divisor), str(run["height"] // divisor), "windowmove", "0", "0"]}, name, 1.5)
    capture({"type": "mouse_move_absolute", "x": round(200 * zoom), "y": round(678 * zoom)}, "hover-exit")
    run["name"] = f"oblivion-ui-{profile}-focus"
    run["command"].extend(["--skip-menu=1", "--load-savegame={save}"])
    run["expected_log"] = ["Selected game profile: oblivion", DUNGEON, "Quitting peacefully",
                           *text_checks("magicpopupmenu")]
    run["actions"] = actions
    run["terminate_after_actions"] = True
    return run


def _controller_input(run, actions):
    """Deliver real SDL events without touching the host's input devices."""
    config = run["files"][0]
    config["content"] = config["content"].replace("{profile_dir}/user", "{output}/userdata")
    run.update(sdl_xvfb_input=True, virtual_gamepad="sdl", actions=actions)

    def press(buttons, name=None, settle=0.5):
        for button in buttons.split():
            actions.extend([{"type": "gamepad_button", "value": button},
                            {"type": "sleep", "seconds": 0.35}])
        if name:
            # F12 would switch the input device and interfere with capture.
            actions.extend([{"type": "sleep", "seconds": settle},
                            {"type": "screenshot", "capture": "xvfb", "name": name + ".png",
                             "minimum_entropy": 0.02}])

    return press


def _editor_start(profile: str):
    run = build_scenario(profile, False)
    race = next(i for i, a in enumerate(run["actions"]) if a.get("name") == "race.png")
    actions = run["actions"][:race + 1]
    for action in actions:
        if action["type"] == "screenshot":
            action["capture"] = "xvfb"
    return run, actions, _controller_input(run, actions)


def build_editor_scenario(profile: str) -> dict:
    """Cycle both genders of each playable stock race, inspect bonuses and edit the preview."""
    run, actions, press = _editor_start(profile)

    def key(value):
        actions.extend([{"type": "key", "value": value}, {"type": "sleep", "seconds": 0.45}])

    press("a", "race-options")
    for sex in ("male", "female"):
        key("Home")
        if sex == "female":
            press("dpad_right")
        press("dpad_down")
        for i in range(10):
            press("", f"{sex}-{i}", 0.9)
            if sex == "male":
                key("End")
                press("a", f"bonuses-{i}", 0.8)
                press("a")
                key("Home")
                press("dpad_down")
            press("dpad_right")
        press("", sex + "-wrap", 0.9)

    press("dpad_up dpad_right b", "face")
    press("dpad_down " * 4)
    press("dpad_right " * 4, "aged")
    press("x " * 4, "restored-age")
    press("dpad_down", "complexion")
    press("dpad_right", "tone")
    press("x")
    key("Home")
    press("dpad_down a", "face-options")
    press("a", "shape")
    press("a", "features")
    press("dpad_right", "feature")
    press("x b b dpad_down a", "tone-options")
    press("a", "skin")
    press("dpad_right", "flushed")
    press("x b b dpad_down dpad_down a", "random-question")
    press("b", "random-declined")
    press("a dpad_down a", "random")
    press("dpad_down a", "reset-question")
    press("b", "reset-declined")
    press("x", "restored-face")
    press("b dpad_down dpad_down a", "hair")
    press("dpad_right", "style")
    press("x", "restored-hair")
    press("dpad_down")
    for i in range(16):
        press("dpad_right", f"colour-{i}")
    press("dpad_down dpad_right", "custom-colour")
    press("x", "restored-colour")
    press("b rightshoulder rightshoulder", "rotated")
    press("leftshoulder leftshoulder", "front")
    run.update(name=f"oblivion-ui-{profile}-editor", sdl_input_timeout_seconds=180,
               terminate_after_actions=True, timeout_seconds=600)
    run["expected_log"] = ["Selected game profile: oblivion", DUNGEON,
                           *[f"M11 player assembled: sex={sex} view=portrait" for sex in ("male", "female")],
                           *[f"TES4 UI text check: menu={menu} labels=[1-9]"
                             for menu in ("mainmenu", "racesexmenu", "messagemenu")]]
    return run


def build_naming_scenario(profile: str) -> dict:
    """Cancel an edit, reopen it and finish character creation using the controller."""
    run, actions, press = _editor_start(profile)
    press("b", "empty-name")
    press("a y", "initial")
    press("dpad_down y leftshoulder rightshoulder dpad_down", "draft")
    press("b", "cancelled")
    press("y", "restored")
    # Enter Aya, toggle the middle letter twice and accept. Inspect the
    # intermediate edits as well as the name in the actual autosave.
    press("dpad_up dpad_right dpad_up dpad_down dpad_down dpad_right dpad_up", "edited")
    press("dpad_left y", "capital")
    press("y dpad_right a", "accepted")
    press("b", "race-question")
    press("start", "paused-race-question", 1.25)
    press("start", "resumed-race-question", 1.25)
    press("b", "race-declined")
    press("b dpad_down a")
    stage = "M7 ObScript: setstage quest=" + re.escape(TUTORIAL) + r" stage=10\b"
    actions.append(_require_log(stage))
    press("", "notice", 1)
    press("start", "paused-notice", 1.25)
    press("start", "resumed-notice", 1.25)
    press("a")
    actions.append(_require_log("'Autosave' is saved"))
    press("", "hud", 2)
    run.update(name=f"oblivion-ui-{profile}-naming", sdl_input_timeout_seconds=180, terminate_after_actions=True)
    run["expected_log"] = ["Selected game profile: oblivion", stage, "'Autosave' is saved",
                           r"TES4 UI text check: menu=hudmainmenu labels=\d+ images=[1-9]",
                           *[f"TES4 UI text check: menu={menu} labels=[1-9]"
                             for menu in ("mainmenu", "racesexmenu", "texteditmenu", "questaddedmenu", "pausemenu")]]
    return run


def build_controller_scenario(profile: str) -> dict:
    run = build_scenario(profile, True)
    actions = _resume_actions()
    press = _controller_input(run, actions)
    press("leftstick", "sneaking", 1.7)
    press("leftstick", "standing", 1.7)
    press("b", "inventory", 5)
    press("y", "wheel")
    press("dpad_right", "slot")
    # Keep both axes deflected through capture. Releasing one before
    # sampling the wheel would select its neighbouring cardinal slot.
    actions.extend([{"type": "gamepad_axis", "axis": "left_x", "value": -0.7},
                    {"type": "gamepad_axis", "axis": "left_y", "value": 0.7}])
    press("", "diagonal")
    actions.extend([{"type": "gamepad_axis", "axis": "left_x", "value": 0},
                    {"type": "gamepad_axis", "axis": "left_y", "value": 0}])
    press("b")
    actions.extend([{"type": "gamepad_axis", "axis": "left_x", "value": 0.85},
                    {"type": "sleep", "seconds": 0.18},
                    {"type": "gamepad_axis", "axis": "left_x", "value": 0}])
    press("", "stick-tab")
    press("rightshoulder", "magic", 1.5)
    press("rightshoulder", "map", 1.5)
    press("dpad_right", "atlas")
    press("dpad_down", "place")
    press("dpad_up", "province")
    press("x", "set-marker")
    press("start", "paused-set-marker", 1.25)
    press("start", "resumed-set-marker", 1.25)
    press("a", "landmark")
    press("x", "change-marker")
    press("start", "paused-change-marker", 1.25)
    press("start", "resumed-change-marker", 1.25)
    # The installed choices run Move, Leave, Remove. Check both ways
    # of leaving the pin in place before selecting the last row.
    press("dpad_down a", "kept-marker")
    press("x b", "cancelled-marker")
    press("x dpad_down dpad_down a", "removed-marker")
    press("rightshoulder", "stats", 1.5)
    press("dpad_right dpad_down", "attribute")
    press("dpad_right dpad_down", "athletics")
    press("dpad_down", "blade")
    press("start", "paused-blade", 1.25)
    press("start", "resumed-blade", 1.25)
    press("b start", "pause")
    # The save is loaded from the sibling profile. This private user
    # directory is empty, so the pause menu skips its disabled Load row.
    press("dpad_down dpad_down a", "options")
    press("dpad_down dpad_down dpad_down a", "controller")
    press("dpad_right dpad_down dpad_left dpad_down a dpad_down a", "changed")
    press("a x", "buttons")
    # Releasing A must not complete the capture. Reassign Activate to Y,
    # check Jump lost its former binding, then restore the defaults.
    press("a", "detect")
    press("y", "remapped")
    press("y", "confirm")
    press("dpad_down a", "defaults")
    press("dpad_down " * 8, "scroll")
    press("b b")
    # Switch devices on the same event that chooses Controls.
    actions.extend([{"type": "key", "value": "Return"}, {"type": "sleep", "seconds": 0.9},
                    {"type": "screenshot", "capture": "xvfb", "name": "keyboard.png", "minimum_entropy": 0.02}])
    press("b b dpad_down dpad_down dpad_down a dpad_up")
    # Exit takes effect on the press. The process can finish before polling
    # a release event, so require a receipt for this final press alone.
    actions.append({"type": "key_down", "value": "Return"})

    run["name"] = f"oblivion-ui-{profile}-controller"
    run["command"].extend(["--skip-menu=1", "--load-savegame={save}"])
    run["expected_log"] = ["Selected game profile: oblivion", DUNGEON, "Quitting peacefully",
                           "TES4 UI text check: menu=hudreticle labels=0 images=2 ",
                           *text_checks("quickkeysmenu", "pausemenu", "optionsmenu", "xcontrolsmenu",
                                        "controlsmenu", "messagemenu")]
    return run


def _screen_crop(folder: Path, profile: str):
    from PIL import Image

    width, height, _ = PROFILES[profile]
    scale = min(width / 1280, height / 960)

    @lru_cache(maxsize=3)
    def screen(name):
        with Image.open(folder / (name + ".png")) as source:
            if source.size != (width, height):
                raise ValueError(f"Unexpected {name} size {source.size}")
            return source.convert("RGB")

    def crop(name, box, centered=False):
        x, y, right, bottom = (round(v * scale) for v in box)
        offset = width // 2 if centered else 0
        return screen(name).crop((x + offset, y, right + offset, bottom))

    return crop


def _difference(a, b):
    from PIL import ImageChops, ImageStat
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3


def _page_region(box):
    # The PC XML anchors the four journal pages to the lower left safe
    # zone. Translate the page's design coordinates before pixel scaling.
    left, top, right, bottom = box
    return left + 8, top - 16, right + 8, bottom - 16


def _parchment_fraction(region):
    pixels = region.load()
    total = 0
    for y in range(region.height):
        for x in range(region.width):
            r, g, b = pixels[x, y]
            total += r > 175 and g > 135 and r > b + 20
    return total / (region.width * region.height)


def _check_skill_icons(crop):
    # Each list icon fills the square. Fitting the whole SKIL illustration
    # here instead leaves most of it showing the parchment underneath.
    coverage = []
    for row in range(7):
        top = 235 + row * 70
        icon = crop("stats-3", (93, top, 148, top + 55))
        pixels = icon.load()
        ink = sum(pixels[x, y][1] < 155 for x in range(icon.width) for y in range(icon.height))
        fraction = ink / (icon.width * icon.height)
        if not .25 < fraction < .95:
            raise ValueError(f"Missing or mis-sized skill icon in row {row + 1}")
        coverage.append(round(fraction, 2))
    return coverage


def _check_skill_info(crop):
    # Blade in the starting class has a wrapped description followed by
    # two separately spaced lines for governing attribute and mastery.
    text = crop("skill-info", (775, 395, 940, 650))
    pixels = text.load()
    strokes = []
    for y in range(text.height):
        ink = 0
        for x in range(text.width):
            r, g, _ = pixels[x, y]
            ink += 105 <= r < 152 and 43 <= g < 105 and r > g + 42
        if ink > .10 * text.width:
            strokes.append(y)
    # Ignore isolated border pixels. The gap between paragraphs is at
    # least one line, unlike the gap between wrapped lines.
    lines = [a for a, b in zip(strokes, strokes[1:]) if b == a + 1]
    gaps = [b - a for a, b in zip(lines, lines[1:]) if b - a > .075 * text.height]
    if len(gaps) < 2:
        raise ValueError("Missing attribute or mastery in skill popup")
    return gaps


def _check_statistics(crop):
    # The rank counts follow Training. The last page includes the vampire
    # counters and ends with a separate Nirnroot row. Blank lines are part
    # of the scroll range, even when all the counters are zero.
    result = {}
    for name, gaps in (("stats-5", [3, 11]), ("statistics-step", [2, 10]),
                       ("statistics-middle", [0, 9, 12, 14]), ("statistics-last", [3, 6, 9, 12, 14])):
        blank = []
        for row in range(15):
            center = 253 + row * 32
            label = crop(name, (118, center - 12, 290, center + 11))
            pixels = label.load()
            ink = sum(pixels[x, y][1] < 125 for x in range(label.width) for y in range(label.height))
            if ink < .05 * label.width * label.height:
                blank.append(row)
        if blank != gaps:
            raise ValueError(f"Unexpected gaps on {name} (zero-based rows {blank}, expected {gaps})")
        result[name] = blank
    return result


def _check_prison_atlas(crop):
    # Projecting the prison sewer exit onto the Tamriel map puts these
    # three travel markers southwest of the arrow at the initial XML zoom.
    # Each has bright arches inside a dark frame. Check both so a road
    # or the blank parchment beneath the atlas cannot pass as a marker.
    result = {}
    for district, x, y in (("gardens", 422, 603), ("market", 505, 602), ("prison", 531, 559)):
        marker = crop("map-2", (x - 15, y - 15, x + 15, y + 15))
        pixels = marker.load()
        light = dark = 0
        for row in range(marker.height):
            for col in range(marker.width):
                r, g, b = pixels[col, row]
                light += r > 224 and g > 200 and b > 150
                dark += r < 100 and g < 58 and b < 42
        area = marker.width * marker.height
        if light < .08 * area or dark < .16 * area:
            raise ValueError(f"Misplaced {district} marker on the prison world map")
        result[district] = [round(light / area, 2), round(dark / area, 2)]
    return result


def _check_local_map(crop):
    # The prison is enclosed, and the test hasn't left the opening
    # room. Both unexplored sides should show the XML parchment.
    right = crop("map-1", (853, 350, 1070, 666))
    sides = [_parchment_fraction(crop("map-1", (104, 317, 370, 656))), _parchment_fraction(right)]
    if min(sides) < .8:
        raise ValueError(f"Covered local map parchment {sides}")
    # Missing map paper exposes the lighter journal underneath. Both
    # textures pass the parchment check, with mean blue 183 and 220.
    pixels = right.load()
    blue = sum(pixels[x, y][2] for y in range(right.height) for x in range(right.width))
    if blue / (right.width * right.height) > 201:
        raise ValueError("Missing local map paper")
    # In the opening cell the gold arrow has a fixed heading. Its ink
    # spans 31 of these 131 pixels in both 720p reference captures.
    center = crop("map-1", (523, 421, 697, 580))
    pixels = center.load()
    columns = []
    for y in range(center.height):
        for x in range(center.width):
            r, g, b = pixels[x, y]
            if r > 178 and g > 120 and b < 83:
                columns.append(x)
    arrow = (max(columns) - min(columns) + 1) / center.width if columns else 0
    if not .20 <= arrow <= .29:
        raise ValueError(f"Incorrect local map arrow width ({arrow:.2%})")
    # A blank map also passes a paper-only check. Check the room outline
    # inside the explored area when zoomed in on the starting cell.
    room = crop("local-near", (448, 383, 751, 612))
    pixels = room.load()
    count = 0
    for y in range(room.height):
        for x in range(room.width):
            r, g, b = pixels[x, y]
            count += 94 <= r <= 194 and 55 <= g < 149 and r - g > 22 and g - b > 7
    ink = count / (room.width * room.height)
    if ink < .03:
        raise ValueError(f"Missing local map outline ({ink:.2%})")
    return [round(x, 3) for x in (*sides, ink, arrow)]


def _check_empty_load(crop):
    # Inspect the lettering in the top row, between the frame edges.
    # A blank list and a real save's second line must both fail.
    def ink(name, top):
        area = crop(name, (-476, top, -142, top + 36), centered=True)
        pixels = area.load()
        return sum(pixels[x, y][1] < 137 for x in range(area.width) for y in range(area.height)) / (
            area.width * area.height)

    result = []
    for name in ("empty-load", "empty-load-again"):
        first, second = ink(name, 244), ink(name, 280)
        if first < .035 or second > .03:
            raise ValueError(f"Unexpected empty load row in {name}: {first:.3f} / {second:.3f}")
        result.append(round(first, 3))
    return result


def _check_title_options(crop):
    # The map keeps moving. Check the dark ends of the logo outside
    # Options and the red lettering in the exposed Continue button.
    def ink(name, box, button=False):
        image = crop(name, box, True)
        pixels = image.load()

        def matches(r, g, b):
            return g < 80 and g + 32 < r < 162 if button else max(r, g, b) < 110

        count = sum(matches(*pixels[x, y]) for y in range(image.height) for x in range(image.width))
        return count / (image.width * image.height)

    result = {}
    for name in ("title-options", "title-outside", "title-back"):
        left = ink(name, (-357, 321, -244, 422))
        right = ink(name, (249, 321, 368, 422))
        text = ink(name, (-485, 747, -328, 777), True)
        if min(left, right) < .18 or text < .08:
            raise ValueError(f"Missing logo or choices behind {name}")
        result[name] = [round(v, 3) for v in (left, right, text)]
    return result


def _check_title_focus(crop, resume=True):
    # The map scrolls behind the choices. Sample the bottom edge of the
    # focus box below the letters and above the map's permanent border.
    if resume:
        regions = {"continue": (-491, 780, -336, 789), "new": (-277, 780, -187, 789)}
        steps = (("title-new", ["new"]), ("title-continue", ["continue"]))
    else:
        regions = {"new": (-369, 780, -297, 789), "load": (-228, 780, -156, 789)}
        steps = (("empty-load-focus", ["load"]),)
    seen = {}
    for name, expected in (("title", []), *steps):
        selected = []
        for action, box in regions.items():
            strip = crop(name, box, centered=True)
            pixels = strip.load()
            if any(sum(pixels[x, y][1] < 110 for x in range(strip.width)) >= .7 * strip.width
                   for y in range(strip.height)):
                selected.append(action)
        if selected != expected:
            raise ValueError(f"Unexpected title focus in {name}, saw {selected}, expected {expected}")
        seen[name] = selected
    return seen


def _check_prison_apparel(crop):
    # The four starting garments belong to the player. A red stolen hand
    # covers about 1.4% of this icon strip per garment, too little for the
    # whole-page comparison across Continue to detect.
    region = crop("inventory", (40, 180, 100, 550))
    pixels = region.load()
    total = 0
    for y in range(region.height):
        for x in range(region.width):
            r, g, b = pixels[x, y]
            total += r > 110 and g < 55 and b < 55 and r - g >= 100
    fraction = total / (region.width * region.height)
    if fraction > 0.005:
        raise ValueError(f"Starting apparel marked stolen ({fraction:.2%} of inventory icon strip)")
    return round(fraction, 4)


def _save_notice_ink(crop, name):
    # The first autosave request and the journal update arrive together.
    # Check the far end of the label so "Save" alone cannot pass.
    return _hud_notice_ink(crop, name, 167, 265)


def _hud_notice_ink(crop, name, start, end, *, outlined=False):
    region = crop(name, (start, 40, end, 76))
    pixels = region.load()
    ink = 0
    # In 4:3 a candle lights the stone behind the sneak notice in the
    # same gold as the glyphs. Look for the dark border on two sides.
    radius = max(1, round(region.height / 9))
    for y in range(region.height):
        for x in range(region.width):
            r, g, b = pixels[x, y]
            if g <= 174 or r <= 205 or r <= b + 25:
                continue
            if outlined:
                samples = ((x - radius, y), (x + radius, y), (x, y - radius), (x, y + radius))
                if sum(max(pixels[i, j]) <= 66 for i, j in samples
                       if 0 <= i < region.width and 0 <= j < region.height) < 2:
                    continue
            ink += 1
    return ink / (region.width * region.height)


def _check_save_notice(crop, name="quest"):
    fraction = _save_notice_ink(crop, name)
    if fraction < .04:
        raise ValueError(f"Missing save notice in {name} ({fraction:.2%})")
    if name == "quick":
        # F5 keeps the scene visible under the HUD. The cell-transition
        # ribbon must not also appear at the bottom of the screen.
        ribbon = (-97, 765, 97, 802)
        if _difference(crop("hud", ribbon, True), crop(name, ribbon, True)) > 15:
            raise ValueError("Unexpected transition bar during quicksave")
    return round(fraction, 3)


def _check_initial_autosave(crop, log):
    if log.count("'Autosave' is saved") != 1:
        raise ValueError("Expected a single autosave for the first quest")
    first = _check_save_notice(crop)
    if _save_notice_ink(crop, "resumed-quest") < .04 and _save_notice_ink(crop, "hud") >= .04:
        raise ValueError("Autosave notice reappeared on closing the journal update")
    return first


def _check_starting_spell(crop, resume):
    # DefaultPlayerSpell's restore-health icon has a bright red center.
    # A missing selection and a dimmed, uncastable spell both lack it.
    frame = "reload" if resume else "hud"
    region = crop(frame, (418, 867, 469, 896))
    pixels = region.load()
    red = 0
    for y in range(region.height):
        for x in range(region.width):
            r, g, b = pixels[x, y]
            red += r > 170 and r > max(g, b) + 75
    fraction = red / (region.width * region.height)
    if fraction < .09:
        raise ValueError(f"Missing readied starting spell on {frame} ({fraction:.2%})")
    return round(fraction, 3)


def _check_prison_compass(crop):
    # The prison's NorthMarker rotates the labels one eighth of a turn.
    # The initial view has E on the left and SE (two letters) on the
    # right. Without the rotation they would read NE and E.
    letters = []
    for x in (529, 625):
        region = crop("hud", (x - 21, 877, x + 21, 898))
        pixels = region.load()
        dark = sum(pixels[x, y][1] < 64 for x in range(region.width) for y in range(region.height))
        letters.append(round(dark / (region.width * region.height), 3))
    east, southeast = letters
    if east < .04 or southeast < east * 1.4:
        raise ValueError(f"Unexpected compass heading in Imperial Prison: {letters}")
    return letters


def _check_prison_hud(crop, covered="quest", visible=("hud",)):
    # In this prison cell the bright blue and green bars stand out
    # against the stone even when the scene has no menu tint.
    result = {}
    for name in (covered, *visible):
        region = crop(name, (42, 849, 172, 909))
        pixels = region.load()
        total = 0
        for y in range(region.height):
            for x in range(region.width):
                r, g, b = pixels[x, y]
                total += max(g, b) > r + 30
        result[name] = round(total / (region.width * region.height), 3)
    if result[covered] > 0.03 or any(result[name] < 0.08 for name in visible):
        raise ValueError(f"Unexpected HUD visibility across prompt {result}")
    return result


def _check_page_brackets(crop):
    # Use one side of each resting HUD selection in XML coordinates. The
    # prison equipment and health stay fixed while the indicator moves.
    regions = {
        "stats": (72, 843, 116, 924),
        "inventory": (276, 843, 322, 924),
        "magic": (454, 843, 497, 924),
        "map": (694, 843, 743, 924),
    }
    result = {}
    for page, box in regions.items():
        selected = crop(page, box)
        # Compare against the opposite page, away from any shared edge.
        opposite = {"stats": "magic", "magic": "stats", "inventory": "map", "map": "inventory"}[page]
        change = _difference(selected, crop(opposite, box))
        if change < 8:
            raise ValueError(f"No visible HUD bracket change on {page} compared with {opposite}")
        result[page] = round(change, 2)
    return result


def inspect_editor(folder: Path, profile: str) -> dict:
    """Check the rendered race list, portraits, bonuses and undo targets independently."""
    crop = _screen_crop(folder, profile)

    def portrait(name):
        # The portrait occupies the remaining width to the right of the
        # left-anchored editor. Exclude the moving dungeon behind the head.
        return crop(name, (193, 408, 472, 714), centered=True)

    def label(name):
        return crop(name, (216, 301, 478, 370))

    def require_distinct(rows, what):
        distance, a, b = min((_difference(rows[i], rows[j]), i, j)
                             for i, j in itertools.combinations(range(len(rows)), 2))
        if distance < 2:
            raise ValueError(f"{what} repeated at positions {a} and {b} ({distance:.3f})")
        return round(distance, 3)

    def match(a, b, region=portrait):
        delta = _difference(region(a), region(b))
        if delta > 0.5:
            raise ValueError(f"{b} did not restore {a} ({delta:.3f})")

    report = {}
    for sex in ("male", "female"):
        names = [f"{sex}-{i}" for i in range(10)]
        report[sex + "_races"] = require_distinct(list(map(label, names)), sex + " race label")
        report[sex + "_heads"] = require_distinct(list(map(portrait, names)), sex + " portrait")
        match(names[0], sex + "-wrap", label)
        match(names[0], sex + "-wrap")
    for i in range(10):
        match(f"male-{i}", f"female-{i}", label)
        if _difference(portrait(f"male-{i}"), portrait(f"female-{i}")) < 2:
            raise ValueError(f"Gender toggle did not change portrait {i}")
    bonuses = [crop(f"bonuses-{i}", (-225, 344, 225, 616), centered=True) for i in range(10)]
    if min(map(_parchment_fraction, bonuses)) < 0.4:
        raise ValueError("Missing racial bonuses panel")
    report["bonuses"] = require_distinct(bonuses, "racial bonuses")
    report["colours"] = require_distinct([label(f"colour-{i}") for i in range(16)], "hair colours")
    match("hair", "colour-15")
    match("hair", "restored-colour")
    for a, b in (("face", "aged"), ("face", "random"), ("hair", "style"), ("complexion", "tone"),
                 ("features", "feature"), ("skin", "flushed"), ("hair", "colour-0"),
                 ("hair", "custom-colour"), ("front", "rotated")):
        delta = _difference(portrait(a), portrait(b))
        if delta < 0.02:
            raise ValueError(f"{b} left the preview unchanged")
        report[b] = round(delta, 3)
    for original, restored in (("face", "restored-age"), ("face", "restored-face"),
                               ("face", "random-declined"), ("random", "reset-declined"),
                               ("hair", "restored-hair"), ("male-0", "front")):
        match(original, restored)
    return report


def check_quest_item_save(state: dict) -> None:
    amulet, arrow = ("content:oblivion.esm:" + suffix for suffix in ("0250a0", "022db5"))
    items = state["player"]["inventory"]
    kept = [i for i in items if i["base"] == amulet]
    if len(kept) != 1 or kept[0]["count"] != 1 or kept[0]["equipped_slots"] or not kept[0]["script_owner"]:
        raise ValueError("Expected the amulet to remain unequipped with its script")
    if state["quest_book_flags"].get(arrow) is not False or any(i["base"] == arrow for i in items):
        raise ValueError("Expected the quest flag cleared and the arrow out of inventory")
    loose = [r["reference"] for r in state["native_loose_weapons"] if r["base"] == arrow]
    if len(loose) != 1 or not any(r["key"] == loose[0] and not r["deleted"] and r["enabled"]
                                 and r["custom_state"]["count"] == 1 and (r["dropper"] or "").startswith("dynamic:player:")
                                 for r in state["references"]):
        raise ValueError("Expected exactly one dropped quest arrow")


def inspect_quest_items(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_quest_item_save(load_save(path))
    crop = _screen_crop(folder, profile)
    results = {}
    banner = (30, 28, 693, 96)
    for item, notice in (("amulet", "protected"), ("arrow", "denied"), ("arrow", "blocked")):
        row = (70, 222, 552, 293)
        delta = _difference(crop(item, banner), crop(notice, banner))
        if delta < 5 or _difference(crop(item, row), crop(notice, row)) > 2:
            raise ValueError(f"Expected {notice} to leave the {item} row in place")
        results[notice] = round(delta, 2)
    for before, after in (("protected", "slipped"), ("denied", "blocked")):
        if _difference(crop(before, banner), crop(after, banner)) < 5:
            raise ValueError(f"Stale equipment banner at {after}")
    modal = (-329, 375, 329, 590)
    opened = crop("slipped", modal, True)
    if (_difference(opened, crop("still-open", modal, True)) > 2
            or _difference(opened, crop("back", modal, True)) < 12):
        raise ValueError("Tab must leave the scripted amulet message open until acknowledged")
    return results


def check_hotkey_save(state, data, log):
    base = "content:oblivion.esm:"
    items = state["player"]["inventory"]
    for form, slot, key, count, coating in (
            ("025231", 1 << 16, 0, 1, base + "08dc73"), ("019171", 0, 1, 1, None),
            ("017829", 1 << 17, -1, 17, None), ("08dc73", 0, -1, 2, None)):
        item, = (i for i in items if i["base"] == base + form)
        if (item["equipped_slots"], item["hotkey"], item["count"], item["weapon_poison"]) != (slot, key, count, coating):
            raise ValueError(f"Unexpected equipment, hotkey, count or coating on {form}")
    if log.count(COATING) != 1:
        raise ValueError("Expected exactly one coating transaction")

    # Spells only appear in the shared quick keys. Resolve all three
    # FormIds with the save's own master list, including in the DLC run.
    header, = (subs for _, _, kind, subs in _save_records(data) if kind == b"TES3")
    masters = [data[o+8:e].rstrip(b"\0").lower() for tag, o, e in header if tag == b"MAST"]
    table, = (subs for _, _, kind, subs in _save_records(data) if kind == b"KEYS")
    if len(table) < 6 or [tag for tag, _, _ in table[:6]] != [b"TYPE", b"ID__"] * 3:
        raise ValueError("Missing hotkey bindings")
    for i, (kind, form) in enumerate(((0, 0x25231), (0, 0x19171), (1, 0x47adf))):
        (_, start, end), (_, offset, stop) = table[2*i:2*i+2]
        expected = struct.pack("<BII", 3, form, masters.index(b"oblivion.esm"))
        if data[start+8:end] != struct.pack("<I", kind) or data[offset+8:stop] != expected:
            raise ValueError(f"Wrong quick key {i + 1}")


def inspect_hotkeys(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_hotkey_save(load_save(save), save.read_bytes(), (folder / "process.log").read_text(errors="replace"))
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "question")
    width, height, _ = PROFILES[profile]
    right = width / min(width / 1280, height / 960)
    title = (right - 430, 230, right - 130, 295)
    # The bow can pass behind the transparent corners of the spell
    # frame during quickload. Compare the emblem inside the ring.
    weapon, spell = (312, 854, 393, 931), (420, 866, 466, 912)
    for a, b, box in (("wheel", "bound", title), ("rewheel", "choice", title), ("choice", "magicchoice", title),
                      ("blade", "ranged", weapon), ("blade2", "bow2", weapon), ("hud", "spell", spell)):
        delta = _difference(crop(a, box), crop(b, box))
        if delta < 7:
            raise ValueError(f"Expected a different hotkey on {b} ({delta:.2f})")
        results[b] = round(delta, 2)
    for a, b, box in (("spell", "loaded", spell), ("blade", "blade2", weapon), ("hud", "bow2", weapon)):
        delta = _difference(crop(a, box), crop(b, box))
        if delta > 5:
            raise ValueError(f"HUD hotkey changed from {a} to {b} ({delta:.2f})")
    # Only the coated bow has the green drop to the left of the
    # ammunition counter. The dagger and uncoated bow are controls.
    for page in ("ranged", "hud", "loaded", "blade2", "bow2"):
        badge = crop(page, (315, 891, 347, 930))
        colors = badge.getcolors(badge.width * badge.height)
        green = sum(n for n, (r, g, b) in colors if g > 112 and g > 1.3 * r and g > 1.5 * b)
        if (green >= 20) != (page in ("hud", "loaded", "bow2")):
            raise ValueError(f"Unexpected poison badge on {page} ({green} pixels)")
        results["poison_" + page] = green
    return results


def inspect_items(folder: Path, profile: str) -> dict:
    crop = _screen_crop(folder, profile)

    def change(before, after, region, centered=True):
        return round(_difference(crop(before, region, centered), crop(after, region, centered)), 2)

    book = (-391, 119, 391, 782)
    results = {
        "page": change("book", "last", book),
        "resume": change("last", "resumed-last", book),
        "tab": change("last", "still-reading", book),
        "inventory": change("misc", "returned", (58, 176, 557, 851), False),
        "apparel": change("apparel", "misc", (79, 220, 531, 430), False),
        "selection": change("hammer", "gem", (57, 221, 571, 667), False),
        "service": change("repair", "recharge", (-209, 205, 225, 331)),
    }
    if (results["page"] < 10 or results["apparel"] < 4 or results["selection"] < 2 or results["service"] < 7
            or max(results[name] for name in ("resume", "tab", "inventory")) > 3):
        raise ValueError(f"Unexpected inventory or book page after item action {results}")

    # The book overlaps the left edge of the inventory on 4:3 displays.
    width, height, _ = PROFILES[profile]
    if width / height > 1.56:
        results["behind"] = change("misc", "book", (73, 215, 187, 738), False)
        if results["behind"] > 8:
            raise ValueError(f"Missing inventory behind book {results}")
    center = (-90, 324, 90, 611)
    for name in ("last", "repair", "recharge"):
        paused = "paused-" + name
        overlay = change(name, paused, center)
        paper = round(_parchment_fraction(crop(paused, center, True)), 3)
        restored = change(name, "resumed-" + name, center)
        if overlay < 12 or paper < .5 or restored > 3:
            raise ValueError(f"Unexpected {name} across Pause ({overlay}, {paper}, {restored})")
        results[name] = [overlay, paper, restored]

    results["bars"] = _check_prison_hud(crop, "repair", ("world", "hammer", "gem"))
    results["bars"].update(_check_prison_hud(crop, "recharge", ()))
    return results


def check_staff_charge(state, log):
    items = state["player"]["inventory"]
    staff, = [i for i in items if i["base"] == "content:oblivion.esm:01cecc"]
    if staff["count"] != 1 or staff["charge"] != 209:
        raise ValueError("Expected 59 remaining charge plus 150 points from the petty soul")
    if any(i["base"] == "content:oblivion.esm:0382d1" for i in items):
        raise ValueError("The recharge left the filled gem in inventory")
    before, after = log.split(STAFF_RECHARGE)
    expected = [500 - 63 * n for n in range(1, 8)]
    releases = STAFF_RELEASE + r"(\d+)\b"
    if list(map(int, re.findall(releases, before))) != expected:
        raise ValueError("Expected seven staff releases before the insufficient charge warning")
    if re.findall(releases, after) != ["146"]:
        raise ValueError("Expected one successful staff attack after loading the recharged item")


def inspect_staff(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_staff_charge(load_save(save), (folder / "process.log").read_text(errors="replace"))
    crop = _screen_crop(folder, profile)
    notice = [round(_hud_notice_ink(crop, name, 50, 254, outlined=True), 3)
              for name in ("last", "dry", "holding", "expired", "back", "late")]
    if notice[1] < .035 or max(notice[:1] + notice[2:]) >= .015:
        raise ValueError(f"Expected only the initial out-of-charge warning and no gem removal banner ({notice})")
    # Hover the same staff before and after recharging. Only the charge
    # and uses line should change within the tooltip.
    footer = (815, 378, 1117, 412)
    charge = _difference(crop("low", footer), crop("high", footer))
    description = (804, 267, 1137, 357)
    effects = _difference(crop("low", description), crop("high", description))
    if charge < 3 or effects > 5:
        raise ValueError(f"Unexpected staff tooltip change (charge {charge:.2f}, effects {effects:.2f})")
    # The workbench is centered. Focusing the staff should show its
    # popup while keeping the selected row's charge readable even at 4:3.
    def on_focus(box):
        return _difference(crop("soul", box, True), crop("selected", box, True))

    column = on_focus((140, 304, 284, 361))
    popup = on_focus((268, 252, 611, 554))
    if column > 3 or popup < 15:
        raise ValueError(f"Obscured recharge value or missing popup (column {column:.2f}, popup {popup:.2f})")
    return {"notice": notice, "charge": round(charge, 2), "effects": round(effects, 2),
            "column": round(column, 2), "popup": round(popup, 2), "pause": _check_modal_pause(crop, "selected")}


def check_magic_save(state: dict) -> None:
    actor, = (v for v in state["native_actor_values"] if v["actor"].startswith("dynamic:player:"))
    base = "content:oblivion.esm:"
    warrior = [a for a in actor["passive_abilities"] if a["spell"] == base + "022a6e"]
    if len(warrior) != 1 or [(m[2], m[3]) for m in warrior[0]["effects"]] != [(0, 10), (5, 10)]:
        raise ValueError("Missing the Warrior birthsign bonuses to Strength and Endurance")
    if not any(a["spell"] == base + "047ae7" for a in actor["used_powers"]):
        raise ValueError("Missing the use of Adrenaline Rush")
    actual = [(m["source"], m["code"], m["actor_value"], m["duration"], m["magnitude"])
              for m in actor["timed_magic"]
              if 0 <= m["elapsed"] < m["duration"]]
    expected = [(base + "03beda", b"NEYE", 41, 30, 1), (base + "03beda", b"DTCT", 58, 30, 100)]
    expected.extend((base + "047ae7", b"FOAT", av, 60, 50) for av in (3, 0, 4, 5))
    expected.append((base + "047ae7", b"FOHE", 8, 60, 25))
    if actual != [(source, int.from_bytes(code, "little"), av, duration, magnitude)
                  for source, code, av, duration, magnitude in expected]:
        raise ValueError(f"Unexpected saved effects for Hunter's Sight and Adrenaline Rush {actual}")


def _night_eye_pixel(r, g, b):
    # The shader package puts green midway between red and blue, up
    # to rounding and clipping. Dark gray alone is not evidence of it.
    return b - r > 8 and r < g <= b and (abs(2 * g - r - b) <= 11 or b >= 253)


def _check_night_eye(crop, frames):
    results = {}
    for name, enabled in frames:
        # A patch below notifications, away from clocks and the reticle.
        region = crop(name, (125, 242, 628, 612))
        area = region.width * region.height
        colors = region.getcolors(area)
        blue = sum(n for n, rgb in colors if _night_eye_pixel(*rgb)) / area
        if (enabled and blue < .85) or (not enabled and blue > .1):
            raise ValueError(f"Unexpected Night-Eye tint in {name} ({blue:.3f})")
        if enabled:
            # This part of the prison wall is mid-blue on the original.
            # Both an unlit tint and the full additive ambient boost can
            # have the right hue while losing most of the stone detail.
            green = sum(n * rgb[1] for n, rgb in colors) / area
            if not 45 <= green <= 140:
                raise ValueError(f"Unexpected Night-Eye brightness in {name} ({green:.1f})")
            results[name + "-brightness"] = round(green, 1)
        results[name + "-vision"] = round(blue, 3)
    return results


def _check_effect_icons(crop, profile, captures):
    width, height, _ = PROFILES[profile]
    right = width / min(width / 1280, height / 960)
    results = {}
    for name, count in captures:
        # The XML places the 63-unit icons 75 units apart. Count the
        # colored centers, excluding the blue world behind them.
        coverage = []
        for i in range(8):
            x = right - 95 - 75 * i
            patch = crop(name, (x - 18, 72, x + 18, 108))
            colored = sum(n for n, rgb in patch.getcolors(patch.width * patch.height)
                          if max(rgb) - min(rgb) > 80 and not _night_eye_pixel(*rgb))
            coverage.append(round(colored / (patch.width * patch.height), 3))
        if any((fraction > .08) != (i < count) for i, fraction in enumerate(coverage)):
            raise ValueError(f"Expected {count} HUD icons in {name}, measured {coverage}")
        results[name] = coverage
    return results


def inspect_magic(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_magic_save(load_save(path))
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (
        ("sight", 2), ("seven", 7), ("restored", 7), ("five", 5), ("expired", 0)))
    results.update(_check_night_eye(crop, (
        ("sight", True), ("seven", True), ("restored", True), ("five", False), ("expired", False))))
    # Two contributions to Endurance, then one after the temporary
    # bonus expires. Also check the cleared rows and keyboard focus.
    for key, start, end, box in (("source", "remaining", "birthsign", (760, 320, 1070, 360)),
                                 ("list", "remaining", "birthsign", (85, 410, 515, 580)),
                                 ("focus", "stacked", "strength", (96, 231, 645, 317))):
        results[key] = round(_difference(crop(start, box), crop(end, box)), 2)
        if results[key] < 4:
            raise ValueError(f"Missing Active Effects {key} change between {start} and {end}")
    return results


def check_consumption_save(state: dict) -> None:
    base = "content:oblivion.esm:"
    actor, = (v for v in state["native_actor_values"] if v["actor"].startswith("dynamic:player:"))
    items = state["player"]["inventory"]
    for form, expected in (("080578", 1), ("0092ef", 0), ("033686", 2), ("0888dc", 0)):
        stacks = [i for i in items if i["base"] == base + form]
        if sum(i["count"] for i in stacks) != expected:
            raise ValueError(f"Unexpected remaining count for {form}")
        if form == "080578" and not any(i["equipped_slots"] for i in stacks):
            raise ValueError("The Heirloom Ring was not equipped")
    live = actor["timed_magic"]
    expected = [(base + "0092ef", 0, 50)] * 2 + [(base + "0888dc", 3, 60)]
    if [(e["source"], e["origin"], e["magnitude"]) for e in live] != expected:
        raise ValueError("Expected two independent health potions and one scroll after the food expired")
    if len({e["application"] for e in live}) != 3 or any(
            e["code"] != int.from_bytes(b"FOHE", "little") or e["actor_value"] != 8
            or e["duration"] != 60 or not 0 < e["elapsed"] < e["duration"] for e in live):
        raise ValueError("Missing health timer or invalid application identity")


def inspect_consumption(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_consumption_save(load_save(path))
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("cast", 1), ("restored", 1)))
    # Every additional contribution changes the amount or the body of
    # the first row's popup. The scroll replaces the short food effect.
    for start, end in (("worn", "doses"), ("doses", "eaten"), ("eaten", "combined"),
                       ("combined", "sources")):
        box = (765, 231, 1060, 456)
        delta = round(_difference(crop(start, box), crop(end, box)), 2)
        if (end == "sources" and delta > 4) or (end != "sources" and delta < 2):
            raise ValueError(f"Unexpected source popup change from {start} to {end} ({delta})")
        results[end] = delta
    return results


def check_wortcraft_save(state: dict) -> None:
    base = "content:oblivion.esm:"
    actor, = (v for v in state["native_actor_values"] if v["actor"].startswith("dynamic:player:"))
    items = state["player"]["inventory"]
    # Code, resolved actor value, duration and magnitude. Light's EFIT
    # field is unused. Night-Eye uses a switch with no displayed amount.
    expected = [("0a7933", b"RSDI", 63, 30, 8)] * 2 + [
        ("033664", b"CHML", 46, 27, 7), ("033672", b"NEYE", 41, 9, 1),
        ("02ee72", b"FOAT", 6, 28, 7), ("0a792c", b"LGHT", 0, 82, 21)]
    for form, *_ in expected:
        if sum(i["count"] for i in items if i["base"] == base + form) != 1:
            raise ValueError(f"Wrong remaining stack for {form}")
    live = actor["timed_magic"]
    actual = [(e["source"], e["code"], e["actor_value"], e["duration"], e["magnitude"]) for e in live]
    if actual != [(base + form, int.from_bytes(code, "little"), av, duration, magnitude)
                  for form, code, av, duration, magnitude in expected]:
        raise ValueError(f"Changed Wortcraft effects after lowering Alchemy {actual}")
    if len({e["application"] for e in live}) != len(live) or any(
            e["origin"] != 6 or not 0 < e["elapsed"] < e["duration"] for e in live):
        raise ValueError("Missing ingredient timer or invalid application identity")


def inspect_wortcraft(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_wortcraft_save(load_save(path))
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("effects", 5), ("lowered", 5), ("restored", 5)))
    for frame in ("effects", "lowered", "restored"):
        box = (765, 230, 1080, 427)
        delta = round(_difference(crop("seeds", box), crop(frame, box)), 2)
        if (frame == "effects" and delta < 4) or (frame != "effects" and delta > 4):
            raise ValueError(f"Unexpected Wortcraft source popup in {frame} ({delta})")
        results[frame + "-popup"] = delta
    return results


def check_scripted_food_save(log: str, state: dict) -> None:
    base = "content:oblivion.esm:"
    player, = (actor["actor"] for actor in state["native_actor_values"] if actor["actor"].startswith("dynamic:player:"))
    inventory = state["player"]["inventory"]
    for form, count in (("013186", 2), ("0918f0", 3), ("026b08", 3)):
        if sum(item["count"] for item in inventory if item["base"] == base + form) != count:
            raise ValueError(f"Wrong remaining scripted ingredient count for {form}")
    timers = [script["timed_effect"] for script in state["script_instances"] if "timed_effect" in script
              and script["timed_effect"]["source"] in {base + form for form in ("013186", "0918f0", "026b08")}]
    if sorted(t["source"] for t in timers) != [base + "013186", base + "0918f0"] or any(
            t.get("caster") != player or not 0 < t["remaining_seconds"] < 1 for t in timers):
        raise ValueError(f"Expected two player-owned ingredient timers {timers}")
    _, written, since_save = log.partition("'Quicksave' is saved")
    _, loaded, after = since_save.partition("Loading saved game 'Quicksave'")
    finish = "event=scripteffectfinish unit=" + base + "0c4319"
    grant = "ObScript: addspell actor=" + player + " spell=" + base + "009617"
    if (not written or not loaded or after.count(finish) != 1 or after.count(grant) != 1
            or after.index(grant) < after.index(finish)):
        raise ValueError("Expected one Poisoned Apple finish and one ability grant after loading")


def _check_script_icons(crop, profile, reference, frames):
    # The purple script icon has a muted center. Measure the full icon
    # against the same spot in the prison with no running effects.
    width, height, _ = PROFILES[profile]
    right = width / min(width / 1280, height / 960)
    results = {}
    for frame, count in frames:
        for i in range(max(3, count + 1)):
            x = right - 95 - 75 * i
            box = (x - 30, 60, x + 30, 120)
            delta = round(_difference(crop(reference, box), crop(frame, box)), 2)
            if (delta > 10) != (i < count):
                raise ValueError(f"Unexpected script icon {i} in {frame} ({delta})")
            results[f"{frame}-icon-{i}"] = delta
    return results


def inspect_scripted_food(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_scripted_food_save((folder / "process.log").read_text(errors="replace"), load_save(path))
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("rat", 0), ("damage", 1)))
    # A partial stack stays under the same cursor. Compare the focused
    # popup with itself before the dose and with that row out of focus.
    for frame, y, other in (("rat", 427, "felldew"), ("felldew", 269, "rat"), ("apple", 348, "rat")):
        box = (784, y - 21, 896, y + 21)
        popup = crop(frame, box)
        change = _difference(popup, crop(frame + "-before", box))
        contrast = _difference(popup, crop(other, box))
        if change > 10 or contrast < 30:
            raise ValueError(f"Lost {frame} tooltip after eating ({change=}, {contrast=})")
        results[f"{frame}-popup"] = [round(change, 2), round(contrast, 2)]
    results.update(_check_script_icons(crop, profile, "rat", (("felldew", 1), ("apple", 2))))
    return results


def check_potion_limit_save(state: dict, mixed: bool) -> None:
    mead, health = ("content:oblivion.esm:" + form for form in ("07fc0f", "0092ef"))
    player, = (a for a in state["native_actor_values"] if a["actor"].startswith("dynamic:player:"))
    applications = {}
    for effect in player["timed_magic"]:
        if effect["source"] not in (mead, health):
            continue
        if effect["origin"] != 0 or not 0 < effect["elapsed"] < effect["duration"] == 60:
            raise ValueError(f"Unexpected potion timer {effect}")
        applications.setdefault(effect["application"], []).append(
            (effect["source"], effect["actor_value"], effect["magnitude"]))
    expected = []
    for source, doses, contributions in ((mead, 4 if mixed else 0, [(1, 1), (2, 1)]),
                                         (health, 1 if mixed else 4, [(8, 50)])):
        count = sum(i["count"] for i in state["player"]["inventory"] if i["base"] == source)
        if count != 8 - doses:
            raise ValueError(f"Wrong remaining bottle count for {source}: {count}")
        expected.extend([[(source, av, amount) for av, amount in contributions]] * doses)
    if sorted(sorted(effects) for effects in applications.values()) != sorted(expected):
        raise ValueError(f"Unexpected applications after the drink limit notices {applications}")


def inspect_potion_limit(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    mixed = profile != "standard"
    check_potion_limit_save(load_save(path), mixed)
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("timers", 2 if mixed else 1), ("after", 3 if mixed else 1)))
    for name in ("limit", "again"):
        # The inventory underneath also has parchment, especially at 4:3.
        # Check the panel over the character and the dark upper frame.
        panel = _parchment_fraction(crop(name, (90, 425, 322, 527), True))
        frame = _parchment_fraction(crop(name, (-320, 359, -70, 391), True))
        if panel < .7 or frame > .25:
            raise ValueError(f"Missing drink limit prompt in {name}")
        results[name + "-panel"] = round(panel, 3)
    return results


def check_quest_drink_save(state: dict, journal, track: bool) -> None:
    base = "content:oblivion.esm:"
    vintage = base + "185fed"
    selected, dates = journal
    quest, = (q for q in state["quests"] if q["quest"] == vintage)
    if (selected != (vintage if track else TUTORIAL) or quest["stage"] != 10
            or quest["completed_stages"] != [10] or dates.get((vintage, 10, 0)) != (27, 7, 433)):
        raise ValueError(f"Unexpected Vintage quest or selection {quest}, {selected}")
    for form, count in (("0977e4", 2), ("185dcd", 2), ("07fc0f", 2), ("0092ef", 3), ("03356a", 2)):
        if sum(item["count"] for item in state["player"]["inventory"] if item["base"] == base + form) != count:
            raise ValueError(f"Unexpected bottle count for {form}")
    player, = (a for a in state["native_actor_values"] if a["actor"].startswith("dynamic:player:"))
    cure, = (s["timed_effect"] for s in state["script_instances"] if s.get("timed_effect", {}).get("source")
             == base + "0977e4")
    if not 0 < cure["remaining_seconds"] < 1:
        raise ValueError(f"Expected a pending cure timer {cure}")
    effects = [t for t in player.get("timed_magic", []) if t["source"] in {base + "185dcd", base + "07fc0f"}]
    actual = sorted((t["source"], t["actor_value"], t["magnitude"], t["duration"]) for t in effects)
    expected = [(base + "07fc0f", 1, 1, 60), (base + "07fc0f", 2, 1, 60),
                (base + "185dcd", 1, 10, 120), (base + "185dcd", 3, 10, 120), (base + "185dcd", 41, 1, 240)]
    if (actual != expected or len({t["application"] for t in effects}) != 2
            or len({(t["source"], t["application"]) for t in effects}) != 2
            or [player["values"][i][1] for i in (1, 2, 3)] != [-11, -1, -10]):
        raise ValueError(f"Expected both drinks with five timed contributions {effects}")


def inspect_quest_drinks(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_quest_drink_save(load_save(path), read_journal(path.read_bytes()), profile != "standard")
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("world", 0), ("reloaded", 4)))
    results.update(_check_night_eye(crop, (("world", False), ("reloaded", True))))
    if _parchment_fraction(crop("vintage", (-270, 385, 270, 595), True)) < .5:
        raise ValueError("Expected the Vintage quest notification over the dungeon")
    return results


def check_ability_food_save(log: str, state: dict) -> None:
    base = "content:oblivion.esm:"
    player, = (actor for actor in state["native_actor_values"] if actor["actor"].startswith("dynamic:player:"))
    doses = state["player"]["inventory"]
    for form, count in (("04a863", 2), ("05589a", 3)):
        if sum(item["count"] for item in doses if item["base"] == base + form) != count:
            raise ValueError(f"Wrong ability ingredient count for {form}")
    effects = player.get("timed_magic", [])
    if (any(e["source"] in (base + "04b083", base + "04b084") for e in effects)
            or any(s["unit"].startswith(base + "04b085@") for s in state["script_instances"])):
        raise ValueError("Heart of Order remained active after expiry")
    active = [e for e in effects if e["source"] == base + "055fea"]
    if len(active) != 7 or any(e["duration"] != 60 or not 0 <= e["elapsed"] < 60 for e in active):
        raise ValueError(f"Expected all seven Greenmote effects, got {active}")
    # The original Strength and Health bonuses must be gone. Greenmote
    # drains three attributes and fortifies three others by ten.
    if [player["values"][i][1] for i in (0, 1, 3, 4, 5, 6, 8)] != [-10, -10, -10, 10, 10, 10, 0]:
        raise ValueError("Unexpected attribute or health modifiers after Greenmote")
    if base + "06a7ec" not in state["player_scripted_abilities"]:
        raise ValueError("Missing Greenmote control ability")
    controllers = [s for s in state["script_instances"] if s["unit"].startswith(base + "055feb@")]
    if len(controllers) != 1 or controllers[0]["context"] != player["actor"]:
        raise ValueError("Wrong owner or number of Greenmote controllers")
    before, saved, after = log.partition("'Quicksave' is saved")
    grant = "ObScript: addspell actor=" + player["actor"] + " spell=" + base
    if not saved or any(before.count(grant + key) != 1 for key in ("04b083", "04b084", "06a7ec", "055fea")):
        raise ValueError("An ability was granted more than once or not at all")
    food = "ingredient consumed: ingredient=" + base + "05589a"
    # The third dose opens the message while executing its script. The
    # combat service delivers death separately at the next phase boundary.
    second, _, third = after.partition("ObScript: messagebox text=")
    if (before.count(food) != 1 or second.count(food) != 1 or third.count(food) != 1
            or "native death callback:" in before or "native death callback:" in second):
        raise ValueError("Expected the overdose only on the third dose")
    death = third.partition("native death callback:")[2].split("\n", 1)[0]
    if "ObScript: messagebox text=" in third or "actor=" + player["actor"] not in death:
        raise ValueError("Expected the Greenmote message and player death")


def inspect_ability_food(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_ability_food_save((folder / "process.log").read_text(errors="replace"), load_save(path))
    crop = _screen_crop(folder, profile)
    results = _check_effect_icons(crop, profile, (("heart", 0), ("expired", 0), ("control", 0), ("rapture", 7)))
    results.update(_check_script_icons(crop, profile, "heart", (("strength", 3),)))
    edge, center = (-299, 420, -191, 540), (-94, 321, 94, 640)
    background = _difference(crop("overdose", edge, True), crop("paused-overdose", edge, True))
    overlay = _difference(crop("overdose", center, True), crop("paused-overdose", center, True))
    if background > 3 or overlay < 10:
        raise ValueError(f"Expected Pause above the overdose prompt ({background=}, {overlay=})")
    results["paused-overdose"] = [round(background, 2), round(overlay, 2)]
    blocked = _difference(crop("paused-overdose", center, True), crop("blocked", center, True))
    if blocked > 3:
        raise ValueError(f"Escape resumed play after the fatal message ({blocked:.2f})")
    results["blocked"] = round(blocked, 2)
    results.update(_check_effect_icons(crop, profile, (("revived", 7), ("alive", 7))))
    # The reload must clear both the dead player's prompt and the book.
    # Return on the next visit to Pause resumes play again.
    back = _difference(crop("alive", center, True), crop("revived", center, True))
    if back > 8:
        raise ValueError(f"Return failed to resume play after reloading ({back:.2f})")
    results["resume"] = round(back, 2)
    return results


def check_tome_save(log: str, state: dict) -> None:
    plugin = "content:dlcspelltomes.esp:"
    spell = plugin + "00120b"
    before, saved, after = log.partition("'Quicksave' is saved")
    if not saved or "Loading saved game 'Quicksave'" not in after or not re.search(
            r"M13 native book page: base=FormId:0x[0-9a-f]+0012ae first=1 pages=1\b", after):
        raise ValueError("Expected to reread Decaying Taint from the tome quicksave")
    if not re.search(r"M13 native book page: base=FormId:0x[0-9a-f]+00127c first=1 pages=2\b", before):
        raise ValueError("Expected two pages of effects in Quarra's Aura")
    grants = re.findall(r"ObScript: addspell actor=dynamic:player:\w+ spell=(content:dlcspelltomes\.esp:\w+)", log)
    if grants != [spell] or not state["player_spell_overrides"].get(spell):
        raise ValueError("Expected exactly one learned spell from the two books")
    books = [i for i in state["player"]["inventory"] if i["base"] == plugin + "0012ae"]
    if len(books) != 1 or books[0]["count"] != 1 or not books[0].get("script_owner"):
        raise ValueError("Missing carried tome or script owner")
    scripts = [s for s in state["script_instances"] if s["unit"].startswith(plugin + "00124f@")
               and s["context"] == books[0]["script_owner"]]
    if len(scripts) != 1 or len(scripts[0]["locals"]) < 2 or scripts[0]["locals"][1]["value"] != 1:
        raise ValueError("The tome did not remember the player's answer")


def inspect_tomes(folder: Path, profile: str) -> dict:
    path, = (folder / "user/saves").glob("*/Quicksave.omwsave")
    check_tome_save((folder / "process.log").read_text(errors="replace"), load_save(path))
    crop = _screen_crop(folder, profile)
    center = (-351, 360, 351, 607)
    opened = crop("declined", center, True)
    if any(_difference(crop(name, center, True), opened) < 12 for name in ("offer", "again")):
        raise ValueError("Expected to be offered the spell again after declining")
    if any(_difference(crop(name, center, True), opened) > 2 for name in ("learned", "reread")):
        raise ValueError("Learning the spell should leave the book open without another prompt")
    box = (25, 26, 462, 118)
    notice = _difference(crop("added", box), crop("learned", box))
    if notice < 6:
        raise ValueError("Missing spell added notice over the open tome")
    # The stock two-page spread places three illustrated effects on
    # the left and the last two at the top of the facing page.
    ink = []
    for x, y in ((-520, 430), (-520, 546), (-520, 662), (28, 110), (28, 222)):
        icon = crop("effects", (x, y, x + 66, y + 80), True).convert("L")
        ink.append(sum(icon.histogram()[:145]) / (icon.width * icon.height))
    if min(ink) < .14:
        raise ValueError("Check the effect icons, captions and page break in Quarra's Aura")
    return {"notice": notice, "effects": ink}


def check_merchant_save(log: str, state: dict) -> dict:
    """Join the purchase and training receipts to the saved player and merchant stock."""
    trades = re.findall(ARROW_PURCHASE, log)
    lessons = [tuple(map(int, match)) for match in re.findall(
        r"TES4 training purchased: skill=(\d+) base=(\d+) lessons=(\d+) cost=(\d+)", log)]
    if len(trades) != 1 or log.count("TES4 merchant trade committed:") != 1:
        raise ValueError(f"Expected one confirmed purchase after declining the first offer, got {trades}")
    count, price = map(int, trades[0])
    # Iron arrows from the vendor list add to the 20 in the base chest.
    if count <= 20 or price <= 0:
        raise ValueError(f"Expected the combined row of arrows, got {trades}")
    if ([(skill, base, number) for skill, base, number, _ in lessons] != [(12, 5 + n, n) for n in range(1, 6)]
            or any(cost <= 0 for _, _, _, cost in lessons)):
        raise ValueError(f"Expected five paid Armorer lessons, got {lessons}")
    player = state["player"]
    stock, = [ref for ref in state["references"] if ref["key"] == "content:oblivion.esm:024c4b"]

    def total(owner, item):
        return sum(row["count"] for row in owner["inventory"] if row["base"] == "content:oblivion.esm:" + item)

    values = player["actor_values"]
    results = {"arrows": total(player, "017829"), "remaining": total(stock, "017829"),
               "gold": total(player, "00000f"), "lessons": values.get("pc_training_count"),
               "advances": values.get("skill_advances.12")}
    balance = 5000 - price - sum(cost for _, _, _, cost in lessons)
    if results != {"arrows": count, "remaining": 0, "gold": balance, "lessons": 5, "advances": 5}:
        raise ValueError(f"Saved merchant transaction differs from receipts {trades}, {lessons}, {results}")
    return results


def _check_modal_pause(crop, *pages):
    results = {}
    region = (-99, 310, 99, 647)
    for name in pages:
        original = crop(name, region, True)
        delta = _difference(original, crop("paused-" + name, region, True))
        if delta < 12 or _difference(original, crop("resumed-" + name, region, True)) > 3:
            raise ValueError(f"Expected Pause to cover and restore {name}")
        results[name] = round(delta, 2)
    return results


def _created_records(data, kinds):
    # The native snapshot contains ownership. The separate dynamic
    # records supply the actual magic effect, name and enchantment link.
    for _, _, kind, subs in _save_records(data):
        if kind in kinds:
            yield kind, {tag: data[start + 8:end] for tag, start, end in subs}


def _created_key(record):
    value = record[b"NAME"]
    if len(value) != 9 or value[0] != 4:
        raise ValueError("Expected a generated item ID")
    return f"dynamic:shared-item:{int.from_bytes(value[1:], 'little') + 1:016x}"


def check_altar_save(state, records):
    clothes, enchantment, spell = (records[k] for k in (b"CLOT", b"ENCH", b"SPEL"))
    if (clothes.get(b"FNAM") != b"Fire Shield\0" or clothes.get(b"ENAM") != enchantment[b"NAME"]
            or enchantment[b"ENID"][-4:] != b"FISH"):
        raise ValueError("Expected Fire Shield linked to the enchanted pants")
    if (spell.get(b"FNAM") != b"Restore Health\0" or spell[b"ENID"][-4:] != b"REHE"
            or spell[b"ENAM"] != struct.pack("<5I", 1, 1, 1, 4, 4)
            or state["player_spell_overrides"].get(_created_key(spell)) is not True):
        raise ValueError("Expected the edited touch spell on the player")
    items = state["player"]["inventory"]
    pants, = (i for i in items if i["base"] == _created_key(clothes))
    if pants["count"] != 1 or pants["equipped_slots"] != 8:
        raise ValueError("Enchanting worn pants must retain the leg slot")
    if any(i["base"] in ("content:oblivion.esm:027318", "content:oblivion.esm:042057") for i in items):
        raise ValueError("Expected the original pants and Sigil Stone to be consumed")
    if sum(i["count"] for i in items if i["base"] == "content:oblivion.esm:00000f") != 4979:
        raise ValueError("Expected one spellmaking payment and no Sigil Stone fee")


def inspect_altar(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    records = dict(_created_records(save.read_bytes(), (b"CLOT", b"ENCH", b"SPEL")))
    check_altar_save(load_save(save), records)
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "stone", "effect")
    region = (66, 209, 680, 722)
    delta = _difference(crop("spellbook", region), crop("loaded", region))
    if delta > 3:
        raise ValueError(f"Created spell changed after reload ({delta:.2f})")
    results["loaded"] = round(delta, 2)
    return results


def check_workshop_save(log, state, records, potions):
    dagger, magic = (records[k] for k in (b"WEAP", b"ENCH"))
    player = state["player"]
    items = player["inventory"]
    # Alchemy advances while mixing. The next potion can have a
    # different duration or price, so account for every generated ID.
    doses = 0
    for potion in potions:
        if potion.get(b"FNAM") != b"Restore Fatigue\0" or potion[b"ENID"][-4:] != b"REFA":
            raise ValueError("Expected Restore Fatigue from apple and bread")
        stack, = (i for i in items if i["base"] == _created_key(potion))
        doses += stack["count"]
    if doses != 3 or player["actor_values"].get("pc_misc_stat.12") != 3:
        raise ValueError("Expected three successful brews")
    if (dagger.get(b"FNAM") != b"Fire Damage\0" or dagger.get(b"ENAM") != magic[b"NAME"]
            or magic[b"ENID"][-4:] != b"FIDG"):
        raise ValueError("Expected Fire Damage on the dagger")
    receipts = re.findall(r"Oblivion item enchanted: .* charge=(\d+) cost=(\d+) gold=(\d+) effects=1 sigil=0", log)
    if len(receipts) != 1:
        raise ValueError("Expected one paid weapon enchantment")
    charge, cost, price = map(int, receipts[0])
    kind, saved_cost, saved_charge, _ = struct.unpack("<4I", magic[b"ENDT"])
    if not 0 < cost <= charge or not 0 < price <= 5000 or (kind, saved_cost, saved_charge) != (1, cost, charge):
        raise ValueError("Expected a usable cast-on-strike enchantment matching the quote")

    weapon, = (i for i in items if i["base"] == _created_key(dagger))
    if weapon["count"] != 1 or weapon["charge"] != charge:
        raise ValueError("Expected a fully charged weapon")
    counts = {base: sum(i["count"] for i in items if i["base"] == "content:oblivion.esm:" + base)
              for base in ("00000f", "0105e3", "03365d", "023d89", "019171", "0382d1")}
    if counts.pop("00000f") != 5000 - price or counts.pop("0105e3") != 1 or any(counts.values()):
        raise ValueError("Wrong workshop balance, missing mortar or unused materials")
    return {"charge": charge, "cost": cost, "price": price, "doses": doses}


def inspect_workshop(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    creations = list(_created_records(save.read_bytes(), (b"ALCH", b"ENCH", b"WEAP")))
    potions = [record for kind, record in creations if kind == b"ALCH"]
    log = (folder / "process.log").read_text(errors="replace")
    results = check_workshop_save(log, load_save(save), dict(creations), potions)
    crop = _screen_crop(folder, profile)
    results.update(_check_modal_pause(crop, "second", "recipe"))
    region = (78, 172, 521, 243)
    delta = _difference(crop("weapons", region), crop("loaded", region))
    if delta > 3:
        raise ValueError(f"Enchanted weapon changed after reload ({delta:.2f})")
    results["loaded"] = round(delta, 2)
    return results


def check_progression_save(state: dict) -> None:
    player = state["player"]
    if not player["class"].startswith("dynamic:player-class:"):
        raise ValueError("Missing custom class")
    if "content:oblivion.esm:02454b" not in player.get("awarded_skill_books", []):
        raise ValueError("Missing Speechcraft book award")
    expected = {"level": 2, "speechcraft.base": 25, "intelligence.base": 50, "willpower.base": 31,
                "endurance.base": 41, "agility.base": 50, "alchemy.base": 40}
    for skill in ("alteration", "conjuration", "destruction", "illusion", "mysticism", "restoration"):
        expected[skill + ".base"] = 30
    for key, value in expected.items():
        actual = player["actor_values"].get(key)
        if actual != value:
            raise ValueError(f"Expected {key} {value} after advancement, got {actual}")


def inspect_progression(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_progression_save(load_save(save))
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "class", "majors", "perk", "level")
    safe = crop("safe", (-10, 0, 10, 60), True)
    colors = [safe.getpixel((safe.width // 2, y)) for y in range(safe.height)]
    if not (any(r > g + 80 for r, g, _ in colors) and any(g > r + 80 for r, g, _ in colors)):
        raise ValueError("Missing safe zone guides")
    for page, loaded in (("page", "restored"), ("stats", "loaded")):
        region = (60, 190, 545, 650)
        delta = _difference(crop(page, region), crop(loaded, region))
        if delta > 3:
            raise ValueError(f"Changed stats after reload at {page}")
        results[loaded] = round(delta, 2)
    return results


def check_spell_purchase(log: str, state: dict) -> int:
    # The wheel and the time spent choosing sectors can change the final
    # disposition. Use the actual agreed price for the balance check.
    prices = re.findall(r"TES4 spell purchase: spell=content:oblivion\.esm:0a9789 price=(\d+)", log)
    if len(prices) != 1 or int(prices[0]) <= 0:
        raise ValueError("Expected one paid spell purchase")
    price = int(prices[0])
    if state["player_spell_overrides"].get("content:oblivion.esm:0a9789") is not True:
        raise ValueError("Missing purchased spell")
    player = state["player"]
    if player["actor_values"].get("pc_misc_stat.25") != 1:
        raise ValueError("Expected one joke in the completed persuasion round")
    gold = sum(i["count"] for i in player["inventory"] if i["base"] == "content:oblivion.esm:00000f")
    if gold != 5000 - price:
        raise ValueError(f"Unexpected gold after spell purchase ({gold}, price {price})")
    return price


def inspect_spell_shop(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    log = (folder / "process.log").read_text(errors="replace")
    crop = _screen_crop(folder, profile)
    results = {"price": check_spell_purchase(log, load_save(save))}
    for name, box in (("round", (36, 82, 421, 520)), ("shop", (95, 169, 550, 250))):
        region = (-99, 310, 99, 647)
        if (_difference(crop(name, region, True), crop("paused-" + name, region, True)) < 12
                or _difference(crop(name, box), crop("resumed-" + name, box)) > 3):
            raise ValueError(f"Pause did not restore {name}")
    wheel = (36, 82, 421, 389)
    for number in range(1, 4):
        delta = _difference(crop(f"wedge-{number}", wheel), crop(f"wedge-{number + 1}", wheel))
        if delta < 3:
            raise ValueError(f"Persuasion wheel did not turn after action {number}")
        results[f"wedge-{number}"] = round(delta, 2)
    row = (180, 170, 465, 233)
    if (_difference(crop("shop", row), crop("declined", row)) > 4
            or _difference(crop("declined", row), crop("bought", row)) < 4
            or _difference(crop("bought", row), crop("reloaded", row)) > 4):
        raise ValueError("Buying the spell should remove the first offer until and after reload")
    return results


def check_exploration_save(state):
    player = state["player"]
    chest, = (r for r in state["references"] if r["key"] == "content:oblivion.esm:094023")
    if chest["lock_level"] != 0 or not chest["custom_state"].get("unlocked_with_lockpick"):
        raise ValueError("Guild chest remained locked")
    values = player["actor_values"]
    if values.get("pc_misc_stat.8") != 1 or values.get("pc_misc_stat.9", 0) != 0:
        raise ValueError("Expected a successful attempt without breaking picks")
    for base, count in (("00000a", 50), ("00000b", 1)):
        if sum(i["count"] for i in player["inventory"] if i["base"] == "content:oblivion.esm:" + base) != count:
            raise ValueError("Missing picks after using the Skeleton Key")


def _breath_fill(image):
    # The blue sky and water can be the same colour as the gauge.
    # Count only cyan columns immediately below its gold upper rim.
    pixels = image.load()
    middle = image.height // 2

    def bar(x):
        rim = (pixels[x, y] for y in range(middle))
        fill = (pixels[x, y] for y in range(middle, image.height))
        return (any(r > 125 and g > 100 and r > b + 45 and g > b + 35 for r, g, b in rim)
                and any(b > 130 and g > r + 35 and b > r + 65 for r, g, b in fill))

    return sum(bar(x) for x in range(image.width))


def _check_lock_mechanism(crop):
    # The dark keeper covers the bright end of the sliding bolt.
    # Sample the interiors on either side of the fixed brass edge.
    def brightness(x):
        area = crop("lock", (x, 467, x + 24, 548), True).convert("L")
        return sum(count * gray for count, gray in area.getcolors()) / (area.width * area.height)

    contrast = brightness(240) - brightness(316)
    if contrast < 15:
        raise ValueError(f"The bolt covers the lock's keeper ({contrast:.1f})")
    results = {"keeper": round(contrast, 2)}
    # Follow the tip inside the slot and the longer Skeleton Key handle.
    for name, region in (("moved", (-101, 503, 59, 551)), ("skeleton", (-552, 486, -358, 535))):
        delta = _difference(crop("lock", region, True), crop(name, region, True))
        if delta < 2:
            raise ValueError(f"Missing pick change at {name}")
        results[name] = round(delta, 2)
    return results


def inspect_exploration(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_exploration_save(load_save(save))
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "lock")
    results.update(_check_lock_mechanism(crop))

    swim, dive, air = (_breath_fill(crop(frame, (-135, 84, 135, 108), True)) for frame in ("swim", "dive", "air"))
    if not swim > dive > 40 or air > 12:
        raise ValueError(f"Expected falling breath followed by a clear HUD ({swim}, {dive}, {air})")
    results["breath"] = [swim, dive, air]
    return results


def _check_sneak_contact(weapon, log):
    if weapon == "bow":
        release, = re.findall(r"M15 Player arrow released: id=(\d+) draw=1 .* damage=([\d.]+)", log)
        impact, = re.findall(SLEEPER_ARROW, log)
        # The sleeping mage wears robes. A novice's unenchanted arrow
        # should do twice its release damage, exactly once.
        if (release[0] != impact[0] or float(release[1]) <= 0
                or not math.isclose(float(impact[1]), 2 * float(release[1]), rel_tol=.001)):
            raise ValueError(f"Unexpected sneak arrow damage {release}, {impact}")
    elif len(re.findall(SLEEPER_HIT, log)) != 1:
        raise ValueError(f"Expected a single {weapon} hit on the sleeping guild member")


def inspect_sneak(folder: Path, profile: str, weapon: str) -> dict:
    _check_sneak_contact(weapon, (folder / "process.log").read_text(errors="replace"))
    crop = _screen_crop(folder, profile)

    def motion(box, page="ready"):
        return _difference(crop("aim", box, True), crop(page, box, True))

    # Compare against the crouched view of the same bed. A successful hit
    # alone doesn't catch missing fists, a hidden blade or a misplaced bow.
    if weapon == "fists":
        visible = min(motion((-330, 532, -74, 785)), motion((120, 538, 335, 784)))
    elif weapon == "dagger":
        visible = motion((236, 292, 437, 730))
    else:
        visible = motion((-301, 169, -209, 731))
        arm = motion((-135, 612, 114, 835), "draw")
        eye = motion((-100, 407, 100, 532), "draw")
        if arm < 10 or eye > 17:
            raise ValueError(f"Expected a full draw below the sneak eye ({arm:.2f}, {eye:.2f})")
    if visible < 4:
        raise ValueError(f"Expected {weapon} in the crouched ready pose ({visible:.2f})")

    def ink(page):
        # The last word extends well beyond the following bounty notice.
        return min(_hud_notice_ink(crop, page, left, right, outlined=True)
                   for left, right in ((48, 185), (425, 598)))

    before = ink("ready")
    if weapon == "bow":
        before = max(before, ink("draw"))
    hit = max(ink("strike"), ink("alert"))
    if before >= .015 or hit < .032:
        raise ValueError(f"Expected a sneak bonus only after the {weapon} hit ({before:.3f}, {hit:.3f})")
    return {"ready": round(before, 3), "bonus": round(hit, 3), "pose": round(visible, 2)}


def check_vampire_save(state):
    base = "content:oblivion.esm:"
    values = state["player"]["actor_values"]
    powers = state["player_spell_overrides"]
    if (values.get("pc_misc_stat.24") != 1 or values.get("pc_misc_stat.26") != 1
            or state["globals"].get(base + "024161") != 1
            or not powers.get(base + "03beda") or powers.get(base + "03bed9") is not False):
        raise ValueError("Expected one infection and feeding, first-stage hunger and the corresponding powers")


def inspect_vampire(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_vampire_save(load_save(save))
    log = (folder / "process.log").read_text(errors="replace")
    focus = r"M5 activation focus: result=object ref=content:oblivion\.esm:023508 "
    visits = re.split(focus, log)
    if len(visits) != 3 or any("menu=messagemenu labels=3 " not in part for part in visits[1:]):
        raise ValueError("Expected two choices on each approach to the sleeping guild member")
    if "menu=containermenu " not in visits[1] or "menu=containermenu " in visits[2]:
        raise ValueError("Only the sneaking approach should open the actor's inventory")
    group, = re.findall(r"Native vampire feeding: group=(\w+)", visits[2])
    if "Native vampire approach: marker=content:oblivion.esm:01c76a " not in visits[2]:
        raise ValueError("Expected to approach the occupied side of the bed")
    if (group != "vampirefeedbedright" or f'animation playing: ref="Player" group={group} ' not in visits[2]
            or visits[2].index("Native vampire feeding:") > visits[2].find("ObScript: messagebox ")):
        raise ValueError("Expected the occupied bed's feeding animation before the quest responds")
    if ("removespell actor=dynamic:player:0000000000000001 spell=content:oblivion.esm:03bed9"
            not in visits[-1] or visits[-1].count("ObScript: messagebox ") != 1):
        raise ValueError("The second activation should end the hungry state with a single notice")
    crop = _screen_crop(folder, profile)
    # The first row stays Feed. Compare the second button, excluding
    # both the focus border above it and the frame beneath it.
    box = (-112, 529, 112, 565)
    standing = crop("choice", box, True)
    change = _difference(standing, crop("alternate", box, True))
    if change < 8:
        raise ValueError("Sneaking should replace Talk with Pickpocket until standing again")
    return {"sneak": round(change, 2), "pause": _check_modal_pause(crop, "alternate")}


def check_pockets_save(state):
    base = "content:oblivion.esm:"
    sleeper, = (r for r in state["references"] if r["key"] == base + "023508")

    def apples(owner):
        return tuple(sum(row["count"] for row in owner["inventory"] if row["base"] == base + item)
                     for item in ("03365d", "0918f0"))

    if apples(state["player"]) != (1, 0) or apples(sleeper) != (0, 1):
        raise ValueError("Expected only the weightless apple to change hands")


def inspect_pockets(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_pockets_save(load_save(save))
    log = (folder / "process.log").read_text(errors="replace")
    focus = r"M5 activation focus: result=object ref=content:oblivion\.esm:023508 "
    _, initial, restored = re.split(focus, log)
    if ("menu=containermenu " not in restored or "menu=messagemenu labels=2 " not in initial
            or "menu=hudsubtitlemenu labels=1 images=1 " in initial):
        raise ValueError("Expected a single-button refusal, a quiet transfer and another visit after loading")
    crop = _screen_crop(folder, profile)
    prompt = (-226, 405, 226, 540)
    original = crop("place", prompt, True)
    if (_difference(original, crop("denied", prompt, True)) < 12
            or _difference(original, crop("kept", prompt, True)) > 4):
        raise ValueError("The placement warning must leave the selected item intact")
    row = (94, 236, 448, 316)
    moved = _difference(crop("weightless", row), crop("planted", row))
    received = _difference(crop("pocket", row), crop("target", row))
    restored = _difference(crop("target", row), crop("restored", row))
    if min(moved, received) < 5 or restored > 4:
        raise ValueError(f"Check the apple in both lists and after reload ({moved}, {received}, {restored})")
    return {"transfer": round(moved, 2), "restored": round(restored, 2),
            "pause": _check_modal_pause(crop, "pocket", "denied")}


def check_fine_save(state):
    base = "content:oblivion.esm:"
    player = state["player"]
    values, = (a for a in state["native_actor_values"] if a["actor"] == "dynamic:player:0000000000000001")
    if (player["cell"] != base + "000844" or values["bounty"]["normal"] != 0
            or player["actor_values"].get("pc_misc_stat.4") != 250 or state["native_crime"]["jails"]):
        raise ValueError("Payment did not clear the bounty and release the player")
    held = {}
    for item in player["inventory"]:
        key = item["base"]
        held[key] = held.get(key, 0) + item["count"]
    if held.get(base + "00000f") != 650 or held.get(base + "00000a") != 5:
        raise ValueError("Expected exactly one fine and no confiscation of lawful property")


def check_arrest_responses(log):
    choices = re.findall("Native dialogue options ready: topics=([0-9]+) services=0", log)
    if choices != ["3", "2"] or log.count("ObScript: payfine amount=") != 1 or "ObScript: gotojail " in log:
        raise ValueError("Expected Pay Gold only on the first visit, then Resist Arrest")
    # The second patrol can intercept the player before the first
    # guard returns. The speaker who issued the demand must attack.
    demand, = re.findall(r"Native dialogue menu: actor=(\S+) info=\S+ choices=2 goodbye=0", log)
    combat, = re.findall(r"ObScript: startcombat actor=(\S+)", log)
    if combat != demand:
        raise ValueError("The guard did not attack after resistance")
    return {"options": [int(n) for n in choices], "attacker": combat}


def inspect_fine(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_fine_save(load_save(save))
    return check_arrest_responses((folder / "process.log").read_text(errors="replace"))


# The five PositionWorld commands in the Orrery quest script place the
# quest's bandits in Tamriel. Check the saved cells as well as the
# coordinates so a move within the original holding cell cannot pass.
ORRERY_BANDITS = {
    "129c3e": ("031d55", (-146946, 30079, 12829)),
    "129c40": ("007c4e", (-112173, 44504, 12772)),
    "129c41": ("007d13", (-116541, 18501, 7788)),
    "129c42": ("00a842", (-174006, 6376, 6253)),
    "129c43": ("00a7a0", (-182351, 27022, 5341)),
}


def _check_orrery_targets(state):
    quest, = (q for q in state["quests"] if q["quest"] == "content:dlcorrery.esp:11b9fb")
    if quest["stage"] != 10 or 10 not in quest["completed_stages"]:
        raise ValueError("Missing Orrery quest")
    for actor_id, (cell, spawn) in ORRERY_BANDITS.items():
        key = "content:dlcorrery.esp:" + actor_id
        target, = (r for r in state["references"] if r["key"] == key)
        if (not target["enabled"] or target["cell"] != "content:oblivion.esm:" + cell
                or not math.dist(target["position"][:3], spawn) <= 64):
            raise ValueError(f"Missing Orrery bandit near its objective ({key})")


def _check_orrery_marker(crop):
    # The selected quest centers the province map on Camp Ales.
    # The green pointer sits immediately above the camp icon.
    results = {}
    for page in ("orrery", "destination"):
        region = crop(page, (-300, 303, 80, 621), True)
        green = sum(n for n, (r, g, b) in region.getcolors(1 << 20)
                    if g > 105 and g > 1.1 * r and g > 1.4 * b)
        if (green >= 20) != (page == "destination"):
            raise ValueError(f"Unexpected quest pointer on {page} ({green} pixels)")
        results[page] = green
    return results


def check_arrest_save(state, *, orrery=False):
    base = "content:oblivion.esm:"
    actor = state["player"]
    arrest, = state["native_crime"]["arrests"]
    sentence, = state["native_crime"]["jails"]
    if (actor["cell"] != base + "02898e" or actor["actor_values"].get("pc_misc_stat.4") != 250
            or arrest["authority"] != base + "028c83" or arrest["assessed_fine"] != 250
            or not arrest["confiscation_committed"] or arrest["fine_committed"]
            or not arrest["transition_committed"] or sentence["transaction"] != arrest["transaction"]
            or sentence["remaining_hours"] != 48 or sentence["release_committed"]
            or sentence["evidence"] != base + "02b7b2"):
        raise ValueError("Expected a two-day sentence in Castle Chorrol")
    chest, = (r for r in state["references"] if r["key"] == sentence["evidence"])
    property_counts = {i["base"]: i["count"] for i in chest["inventory"]}
    allowed = [(base + "00000a", 1)]
    if orrery:
        _check_orrery_targets(state)
        allowed.append(("content:dlcorrery.esp:11b9fd", 1))
    if (property_counts.get(base + "00000a") != 4 or property_counts.get(base + "00000f") != 900
            or sorted((i["base"], i["count"]) for i in actor["inventory"]) != sorted(allowed)):
        raise ValueError("Expected one lockpick left and the rest of the property in evidence")
    tutorial, = (q for q in state["quests"] if q["quest"] == TUTORIAL)
    if tutorial["stage"] != 140 or 140 not in tutorial["completed_stages"]:
        raise ValueError("Missing confiscation tutorial")


def inspect_arrest(folder: Path, profile: str, *, orrery=False) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_arrest_save(load_save(save), orrery=orrery)
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "expired")
    if orrery:
        selected, dates = read_journal(save.read_bytes())
        if (selected != "content:dlcorrery.esp:11b9fb"
                or dates.get((selected, 10, 0)) != dates.get((TUTORIAL, 140, 0))
                or (selected, 10, 0) not in dates):
            raise ValueError("Expected a dated and tracked Orrery entry beside the admission notice")
        body = (-262, 351, 262, 577)
        letter = crop("letter", body, True)
        if (_difference(letter, crop("learn", body, True)) < 10 or _parchment_fraction(letter) < .45):
            raise ValueError("Orrery letter did not replace the prison tutorial")
        results.update(_check_orrery_marker(crop))
    for page in ("choices", "reading"):
        label = crop(page, BOUNTY_LABEL)
        delta = _difference(label, crop("expired", BOUNTY_LABEL))
        if delta < 12 or _difference(label, crop("choices", BOUNTY_LABEL)) > 6:
            raise ValueError(f"Missing or unstable bounty during {page} ({delta:.2f})")
        results[page] = round(delta, 2)
    return results


def check_jail_lock_save(state, *, orrery=False):
    check_arrest_save(state, orrery=orrery)
    gate, = (r for r in state["references"] if r["key"] == "content:oblivion.esm:09502f")
    values, = (a for a in state["native_actor_values"] if a["actor"] == "dynamic:player:0000000000000001")
    if (gate["lock_level"] != 0 or not gate["custom_state"].get("unlocked_with_lockpick")
            or values["bounty"]["normal"] != 50 or state["player"]["actor_values"].get("pc_misc_stat.8") != 1):
        raise ValueError("Expected one picked prison gate and a new bounty of 50")


def inspect_jail_lock(folder: Path, profile: str, *, orrery=False) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_jail_lock_save(load_save(save), orrery=orrery)
    log = (folder / "process.log").read_text(errors="replace")
    if "lockpick_auto" in log or "lockpick_broken" in log:
        raise ValueError("The retained pick must open the lock manually on the first attempt")
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "lesson")
    for name, previous, x in (("pin1", "ready", -116), ("pin2", "pin1", 0)):
        box = (x - 24, 320, x + 24, 526)
        change = _difference(crop(name, box, True), crop(previous, box, True))
        if change < 5:
            raise ValueError(f"Expected a raised tumbler at {name} ({change:.2f})")
        results[name] = round(change, 2)
    return results


def check_release_save(before, after, log):
    base = "content:oblivion.esm:"
    original, = before["native_crime"]["jails"]
    sentence, = after["native_crime"]["jails"]
    player = after["player"]
    if (sentence["transaction"] != original["transaction"] or sentence["remaining_hours"] != 0
            or not all(sentence[k] for k in ("time_penalty_committed", "skill_penalty_committed",
                                             "property_committed", "release_committed"))
            or player["cell"] != base + "000844" or player["actor_values"].get("pc_misc_stat.0") != 2):
        raise ValueError("Expected release outside Castle Chorrol after two days")
    a, b = before["clock"], after["clock"]
    hours = (b["day"] - a["day"]) * 24 + b["hour"] - a["hour"]
    if (a["year"], a["month"]) != (b["year"], b["month"]) or not 48 <= hours < 49:
        raise ValueError(f"Unexpected elapsed sentence time ({hours})")

    def items(state):
        chest, = (r for r in state["references"] if r["key"] == original["evidence"])
        return chest["inventory"], state["player"]["inventory"]

    held, retained = items(before)
    remaining, returned = items(after)

    def counts(inventory):
        totals = {}
        for item in inventory:
            totals[item["base"]] = totals.get(item["base"], 0) + item["count"]
        return totals

    if remaining or counts(returned) != counts(held + retained):
        raise ValueError("Property lost or duplicated during release")
    skills = ("armorer athletics blade block blunt handtohand heavyarmor alchemy alteration conjuration "
              "destruction illusion mysticism restoration acrobatics lightarmor marksman mercantile "
              "security sneak speechcraft").split()
    old, new = before["player"]["actor_values"], player["actor_values"]
    losses = {}
    for skill in skills:
        key = skill + ".base"
        if old[key] != new[key]:
            losses[skill] = old[key] - new[key]
    if sum(losses.values()) != 2 or any(x not in (1, 2) for x in losses.values()):
        raise ValueError(f"Unexpected skill penalties {losses}")
    if re.findall(r"served sentence hours=48 penalties=(\d+)", log) != [str(len(losses))]:
        raise ValueError("Release did not match the skill changes")
    return {"hours": round(hours, 3), "losses": losses}


def inspect_release(folder: Path, profile: str, admission: Path, *, orrery=False) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    log = (folder / "process.log").read_text(errors="replace")
    after = load_save(save)
    results = check_release_save(load_save(admission), after, log)
    crop = _screen_crop(folder, profile)
    if orrery:
        if any(f"Dropping moved ref tag for {int(ref, 16)} " in log for ref in ORRERY_BANDITS):
            raise ValueError("Dropped a moved quest target during load")
        if read_journal(save.read_bytes()) != read_journal(admission.read_bytes()):
            raise ValueError("Quest selection or dates changed during the sentence")
        _check_orrery_targets(after)
        results.update(_check_orrery_marker(crop))
    results["pause"] = _check_modal_pause(crop, "serve", "losses")
    box = (-178, 416, 178, 542)
    if _difference(crop("bed", box, True), crop("cancel", box, True)) > 5:
        raise ValueError("Cancelling did not return to the bed")
    if _difference(crop("retry", box, True), crop("serve", box, True)) > 5:
        raise ValueError("Activating the bed again did not repeat the question")
    if _parchment_fraction(crop("free", box, True)) > .2:
        raise ValueError("A second acknowledgement was required after release")
    return results


def _player_horse(state):
    player = state["player"]
    horse, = (r for r in state["references"] if r["key"] == "content:oblivion.esm:03f6fd")
    link, = (r for r in state["mounts"] if r["rider"] == "dynamic:player:0000000000000001")
    if (link["last_ridden"] != horse["key"] or link["horse"] != horse["key"]
            or horse["owner"] != "content:oblivion.esm:000007" or player["actor_values"].get("pc_misc_stat.33", 0)):
        raise ValueError("Expected the player's own horse to remain the last ridden")
    return player, horse, link["mounted"]


def check_riding_save(state):
    player, horse, mounted = _player_horse(state)
    p, h = player["position"], horse["position"]
    if (not mounted or player["cell"] != horse["cell"] or math.dist(p[:2], h[:2]) > 1 or p[2] <= h[2]
            or abs(math.remainder(p[5] - h[5], math.tau)) > .01 or abs(p[3]) > .01):
        raise ValueError("The player should sit above the saddle facing along the horse's heading")


def inspect_riding(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_riding_save(load_save(save))
    crop = _screen_crop(folder, profile)
    # Compare the neck and mane below the crosshair. Avoid the compass
    # and the location notice that appears on returning to the world.
    box = (-80, 607, 80, 851)
    before = crop("saddle", box, True)
    after = crop("restored", box, True)
    restored = _difference(before, after)
    changed = _difference(crop("left", box, True), after)
    if restored > 20 or changed < 10:
        raise ValueError(f"Expected the mounted view until dismount ({restored:.2f}, {changed:.2f})")
    return {"reload": round(restored, 2), "dismount": round(changed, 2), "pause": _check_modal_pause(crop, "province")}


def check_castle_save(state):
    player, horse, mounted = _player_horse(state)
    references = {r["key"]: r for r in state["references"]}
    for subject, marker in ((player, "098352"), (horse, "0545d4")):
        destination = references["content:oblivion.esm:" + marker]
        if math.dist(subject["position"][:2], destination["position"][:2]) > 1:
            raise ValueError("Expected the castle entrance and the Skingrad horse marker")
    if mounted or player["cell"] == horse["cell"]:
        raise ValueError("Travel to the castle must leave the horse outside")


def _check_trip_notice(crop, stabled):
    # The notice about the horse extends well past the autosave label.
    # Check both halves on arrival, before the shorter message replaces it.
    head = _save_notice_ink(crop, "arrival")
    tail = _hud_notice_ink(crop, "arrival", 406, 645)
    if head < .04 or (tail >= .04) != stabled:
        raise ValueError(f"Wrong mounted travel notice ({head:.3f}, {tail:.3f})")
    return [round(head, 3), round(tail, 3)]


def inspect_castle(folder: Path, profile: str) -> dict:
    for slot in ("Autosave", "Quicksave"):
        save, = (folder / "user/saves").glob(f"*/{slot}.omwsave")
        check_castle_save(load_save(save))
    crop = _screen_crop(folder, profile)
    return {"pause": _check_modal_pause(crop, "question"), "notice": _check_trip_notice(crop, True)}


def check_stables_save(state):
    check_riding_save(state)
    stable, = (r for r in state["references"] if r["key"] == "content:oblivion.esm:09de88")
    if math.dist(state["player"]["position"][:2], stable["position"][:2]) > 1:
        raise ValueError("Expected mounted arrival at Grateful Pass Stables")


def inspect_stables(folder: Path, profile: str) -> dict:
    settings = (folder / "config/settings.cfg").read_text()
    if not re.search(r"(?m)^save on travel\s*=\s*true\s*$", settings):
        raise ValueError("Save on Travel was not enabled in Gameplay")
    if not re.search(r"(?m)^autosave\s*=\s*false\s*$", settings):
        raise ValueError("Save on Travel must not change the general autosave setting")
    for slot in ("Autosave", "Quicksave"):
        save, = (folder / "user/saves").glob(f"*/{slot}.omwsave")
        check_stables_save(load_save(save))
    crop = _screen_crop(folder, profile)
    box = (-80, 607, 80, 851)
    mane = _difference(crop("street", box, True), crop("restored", box, True))
    if mane > 20:
        raise ValueError(f"Lost mounted view at the stable after F9 ({mane:.2f})")
    option = (76, 634, 140, 673)
    change = _difference(crop("disabled", option, True), crop("enabled", option, True))
    if change < 2:
        raise ValueError(f"Save on Travel display did not change ({change:.2f})")
    return {"pause": _check_modal_pause(crop, "question"), "reload": round(mane, 2), "option": round(change, 2),
            "notice": _check_trip_notice(crop, False)}


def check_harvest_save(state, journal):
    base = "content:oblivion.esm:"
    plant, = (r for r in state["references"] if r["key"] == base + "06f1b8")
    if plant["enabled"] or plant["deleted"] or not plant["custom_state"].get("harvested"):
        raise ValueError("Nirnroot was not harvested")
    player = state["player"]
    if (sum(i["count"] for i in player["inventory"] if i["base"] == base + "04e940") != 1
            or player["actor_values"].get("pc_misc_stat.27") != 1):
        raise ValueError("Expected a single Nirnroot and one statistics increment")
    selected, dates = journal
    key = base + "04e936"
    quest, = (q for q in state["quests"] if q["quest"] == key)
    if (selected != key or quest["stage"] != 10 or quest["completed_stages"] != [10]
            or dates.get((key, 10, 0)) != (27, 7, 433)):
        raise ValueError("Expected the dated Seeking Your Roots entry as the active quest")


HARVEST_ENTRY = (85, 240, 538, 424)


def inspect_harvest(folder: Path, profile: str) -> dict:
    save, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    check_harvest_save(load_save(save), read_journal(save.read_bytes()))
    crop = _screen_crop(folder, profile)
    results = _check_modal_pause(crop, "picked")
    body = HARVEST_ENTRY
    for page in ("active", "restored"):
        delta = _difference(crop("note", body), crop(page, body))
        if delta > 3:
            raise ValueError(f"Journal entry changed on {page} ({delta:.2f})")
        results[page] = round(delta, 2)
    delta = _difference(crop("current", body), crop("back", body))
    if delta > 3:
        raise ValueError(f"Back changed the current quest list ({delta:.2f})")
    results["back"] = round(delta, 2)
    return results


def inspect_services(folder: Path, profile: str) -> dict:
    log = (folder / "process.log").read_text(errors="replace")
    before, saved, after = log.partition("'Quicksave' is saved")
    if not saved or "Loading saved game 'Quicksave'" not in after or not re.search(
            r"Native dialogue options ready: topics=\d+ services=5", after):
        raise ValueError("Expected to revisit Rasheda from the service quicksave")
    path, = (folder / "userdata/saves").glob("*/Quicksave.omwsave")
    results = check_merchant_save(before, load_save(path))
    crop = _screen_crop(folder, profile)
    center = (-90, 324, 90, 611)
    for name in ("haggle", "quantity", "decline", "repair", "lesson", "limit"):
        original = crop(name, center, True)
        paused = crop("paused-" + name, center, True)
        overlay = round(_difference(original, paused), 2)
        paper = round(_parchment_fraction(paused), 3)
        restored = round(_difference(original, crop("resumed-" + name, center, True)), 2)
        if overlay < 12 or paper < .5 or restored > 3:
            raise ValueError(f"Unexpected {name} across Pause ({overlay}, {paper}, {restored})")
        results[name] = [overlay, paper, restored]

    def difference(a, b, region, centered=False):
        return round(_difference(crop(a, region, centered), crop(b, region, centered)), 2)

    # Declining must keep the first row, buying all of it must remove it,
    # and loading must not refill it. Compare the name and value inside
    # the selection border, which appears after the first Home key.
    row = (110, 187, 466, 225)
    results["declined"] = difference("shop", "declined", row)
    results["bought"] = difference("declined", "bought", row)
    results["reloaded"] = difference("bought", "reloaded", row)
    results["confirmation"] = difference("ask", "again", (-227, 425, 227, 525), True)
    results["warning"] = difference("lesson", "limit", (-230, 475, 230, 831), True)
    if (results["bought"] < 4 or results["warning"] < 3 or results["confirmation"] > 3
            or max(results["declined"], results["reloaded"]) > 4):
        raise ValueError(f"Unexpected purchase, training or reloaded stock {results}")

    # The roof above Rasheda stays in view between services. Bartering
    # should leave it clear. Every lesson should show the same Armorer
    # notice, without interleaved currency icons or payment messages.
    banner = (29, 26, 406, 91)
    results["transfer"] = difference("speaker", "returned", banner)
    notices = [difference("services", f"trained-{n}", banner) for n in range(1, 6)]
    results["skill"] = max(notices)
    if results["transfer"] > 4 or results["skill"] < 8:
        raise ValueError(f"Unexpected transfer or skill notice {results}")
    # A delayed capture can miss a short-lived notice. Compare the
    # visible ones, leaving the five saved skill advances mandatory.
    visible = [f"trained-{n}" for n, value in enumerate(notices, 1) if value > 8]
    if visible and any(difference(visible[0], other, banner) > 4 for other in visible[1:]):
        raise ValueError(f"Unexpected change in lesson notices {notices}")
    return results


def _check_paused_notice(crop, name):
    # The first tutorial is wide enough that its icon, date and the
    # first words of each line should remain visible on the left.
    choice = name.startswith("race-") or name.endswith("-marker")
    edge = (-290, 410, -181, 546) if choice else (-399, 356, -181, 568)
    center = (-94, 321, 94, 640)
    notice = (-294, 384, 294, 573) if choice else (-402, 312, 401, 641)
    paused, restored = f"paused-{name}", f"resumed-{name}"
    background = _difference(crop(name, edge, True), crop(paused, edge, True))
    overlay = _difference(crop(name, center, True), crop(paused, center, True))
    resumed = _difference(crop(name, notice, True), crop(restored, notice, True))
    if background > 3 or resumed > 3 or overlay < 10:
        kind = "character choice" if name.startswith("race-") else "tutorial"
        if name.endswith("-marker"):
            kind = "waypoint question"
        raise ValueError(f"Unexpected {kind} across Pause ({background:.2f}, {overlay:.2f}, {resumed:.2f})")
    return [round(x, 2) for x in (background, overlay, resumed)]


def inspect_naming(folder: Path, profile: str) -> dict:
    crop = _screen_crop(folder, profile)
    # Keep the blinking caret and the moving face outside the comparison
    # as far as possible. The selected name is centered on the parchment.
    def field(name):
        return crop(name, (-65, 442, 65, 495), True)

    results = {}
    for before, after in (("initial", "draft"), ("initial", "restored"), ("restored", "edited"),
                          ("edited", "capital")):
        difference = _difference(field(before), field(after))
        if after == "restored":
            if difference > 3:
                raise ValueError(f"Cancelled controller name was retained ({difference})")
        elif difference < 4:
            raise ValueError(f"No visible name change from {before} to {after} ({difference})")
        results[after] = round(difference, 2)
    results["pause-choice"] = _check_paused_notice(crop, "race-question")
    results["pause-notice"] = _check_paused_notice(crop, "notice")
    results["notice-hud"] = _check_prison_hud(crop, "resumed-notice")
    return results


def _check_prison_reticle(crop):
    # The prison wall is dark grey. Look for the gold outer edges of
    # the eye, separately from the crosshair that stays in its center.
    def gold(name, box):
        region = crop(name, box, True)
        count = 0
        for y in range(region.height):
            for x in range(region.width):
                r, g, b = region.getpixel((x, y))
                count += r > 30 and r > g and r - b > 12 and g - b > 4
        return round(count / (region.width * region.height), 3)

    result = {}
    for name in ("sneaking", "standing"):
        left = gold(name, (-28, 467, -18, 495))
        right = gold(name, (18, 467, 31, 495))
        center = gold(name, (-5, 476, 6, 485))
        result[name] = (left, right, center)
        eye_matches = min(left, right) >= .06 if name == "sneaking" else max(left, right) <= .03
        if center < .15 or not eye_matches:
            raise ValueError(f"Unexpected prison reticle {result}")
    return result


def _check_controller_waypoint(crop):
    # A closed dialog alone does not demonstrate marker placement. Only
    # count the blue pin inside the atlas, well clear of the button hints.
    blue = {}
    for screen in ("province", "landmark", "kept-marker", "cancelled-marker", "removed-marker"):
        region = crop(screen, _page_region((535, 392, 695, 540)))
        blue[screen] = sum(n for n, (r, g, b) in region.getcolors(region.width * region.height)
                           if b > r + 55 and b > g + 38)
    absent = blue["province"], blue["removed-marker"]
    present = blue["landmark"], blue["kept-marker"], blue["cancelled-marker"]
    if min(present) - max(absent) < 25 or abs(absent[0] - absent[1]) > 5 or max(present) - min(present) > 5:
        raise ValueError(f"Map marker did not survive Leave and Cancel until Remove: {blue}")
    return blue


def _check_pause_overlay(crop, page):
    left = _page_region((105, 245, 439, 670))
    status = (48, 869, 398, 932)
    center = (-99, 310, 99, 647)
    result = {}
    for name in ("paused", "resumed"):
        frame = f"{name}-{page}"
        background = _difference(crop(page, left), crop(frame, left))
        overlay = _difference(crop(page, center, True), crop(frame, center, True))
        if _difference(crop(page, status), crop(frame, status)) > 3:
            raise ValueError(f"{frame} lost the player status strip")
        if background > 3:
            raise ValueError(f"{frame} lost the underlying page ({background:.2f})")
        if name == "paused" and (overlay < 12 or _parchment_fraction(crop(frame, center, True)) < .5):
            raise ValueError(f"Missing pause overlay on {page}")
        if name == "resumed" and overlay > 5:
            raise ValueError(f"{frame} did not restore the page ({overlay:.2f})")
        result[name] = [round(background, 2), round(overlay, 2)]
    return result


def inspect_controller(folder: Path, profile: str) -> dict:
    crop = _screen_crop(folder, profile)
    width, height, _ = PROFILES[profile]
    right = width / min(width / 1280, height / 960)
    results = {}

    def changed(name, first, second, box, centered=True):
        value = _difference(crop(first, box, centered), crop(second, box, centered))
        if value < 8:
            raise ValueError(f"No visible change in {name} from {first} to {second}")
        results[name] = round(value, 2)

    changed("wheel-selection", "wheel", "slot", (right - 337, 321, right - 227, 426), False)
    results["reticle"] = _check_prison_reticle(crop)
    changed("stick-wheel", "slot", "diagonal", (right - 410, 506, right - 305, 607), False)
    # This character owns apparel only. Moving to Weapons must clear
    # the first rows on the page, even with an invisible cursor.
    changed("stick-tab", "inventory", "stick-tab", _page_region((100, 233, 440, 365)), False)
    changed("attribute", "stats", "attribute", _page_region((124, 233, 622, 612)), False)
    # With the pointer hidden, only the narrow lower edge of the XML
    # focus frame changes here. The skill name and meter stay fixed.
    changed("skill-frame", "athletics", "blade", _page_region((100, 430, 660, 446)), False)
    changed("skill-picture", "athletics", "blade", _page_region((876, 211, 1045, 348)), False)
    results["pause-skill"] = _check_pause_overlay(crop, "blade")
    focus = _page_region((100, 430, 660, 446))
    if _difference(crop("blade", focus), crop("resumed-blade", focus)) > 2:
        raise ValueError("Pause changed the selected skill")
    # Both maps are anchored to the left page. Modal confirmations are
    # centered on the display, including on widescreen layouts.
    changed("world-map", "map", "atlas", _page_region((265, 321, 950, 645)), False)
    changed("place", "place", "province", (435, 448, 795, 542), False)
    changed("place-dialog", "province", "set-marker", (-230, 409, 230, 597))
    changed("edit-dialog", "set-marker", "change-marker", (-130, 428, 130, 570))
    results["marker"] = _check_controller_waypoint(crop)
    for name in ("set-marker", "change-marker"):
        results["pause-" + name] = _check_paused_notice(crop, name)
    changed("toggles", "controller", "changed", (108, 464, 205, 590))
    changed("list", "buttons", "scroll", (-256, 299, 222, 665))
    changed("device", "controller", "keyboard", (-190, 219, 185, 608))
    # Sample the image bounds separately. A new focus highlight or caption
    # alone must not pass the check for transferring a button between rows.
    icons = {"activate": (163, 298, 214, 348), "jump": (163, 617, 214, 667)}
    changed("capture", "buttons", "detect", icons["activate"])
    for action, box in icons.items():
        changed(action, "buttons", "remapped", box)
        restored = _difference(crop("buttons", box, True), crop("defaults", box, True))
        if restored > 2:
            raise ValueError(f"Defaults did not restore the {action} icon")
        results[action + "-restored"] = round(restored, 2)
    return results


def _tint_fraction(region):
    # The menu shader preserves luminance. A pixel's channel differences
    # are constant except near black (clipped blue) or white. Allow for
    # 8-bit rounding, dithering and filtering at geometry boundaries.
    pixels = region.load()
    count = 0
    for y in range(region.height):
        for x in range(region.width):
            r, g, b = pixels[x, y]
            count += 18 <= r - g <= 24 and 31 <= g - b <= 51
    return count / (region.width * region.height)


def inspect_focus(folder: Path, profile: str) -> dict:
    """Check tab selection, keyboard wrap, tooltip placement and mouse handoff."""
    screen = _screen_crop(folder, profile)

    def crop(name, box):
        return screen(name, _page_region(box))

    # Compare the tab strip, even for categories with empty lists. A missing
    # menu differs far more than a moved selection with the same parchment.
    report = {}
    strip = (43, 750, 725, 889)
    for _, page in TAB_PAGES:
        tabs = [crop(f"{page}-{n}", strip) for n in range(1, 6)]
        changes = [_difference(a, b) for i, a in enumerate(tabs) for b in tabs[i + 1:]]
        if min(changes) < 4 or max(changes) > 45:
            raise ValueError(f"Missing or repeated {page} tab, differences {changes}")
        report[page] = [round(x, 2) for x in changes]

    report["local-map"] = _check_local_map(crop)
    report["skill-icons"] = _check_skill_icons(crop)
    # The Hand to Hand popup has a fist and damage count beside the
    # mastery label. Both regions need ink on the popup's parchment.
    damage = [_parchment_fraction(crop("hand-damage", box))
              for box in ((1030, 755, 1062, 784), (1070, 765, 1091, 785))]
    if not all(.45 < fraction < .9 for fraction in damage):
        raise ValueError(f"Missing Hand to Hand damage or illustration: {damage}")
    report["hand-damage"] = [round(value, 2) for value in damage]
    report["skill-info"] = _check_skill_info(crop)
    edge = (100, 430, 660, 446)
    focus = _difference(crop("stats-3", edge), crop("skill-info", edge))
    if focus < 8:
        raise ValueError("No focus frame on hover in the skill list")
    report["skill-frame"] = round(focus, 2)
    report["statistic-groups"] = _check_statistics(crop)
    report["prison-atlas"] = _check_prison_atlas(crop)
    # Both map pages show the cell. The journal replaces the cell name
    # with a separate heading for each of its three tabs.
    titles = [crop(f"map-{i}", (95, 198, 660, 240)) for i in range(1, 6)]
    shared = _difference(titles[0], titles[1])
    headings = [_difference(a, b) for i, a in enumerate(titles[1:]) for b in titles[i + 2:]]
    if shared > 2 or min(headings) < 4:
        raise ValueError(f"Unexpected map and journal headings {shared}, {headings}")
    report["map-headings"] = [round(x, 2) for x in (shared, *headings)]
    # Selecting a current quest goes to Active Quest with the Map
    # action. Backspace must return to the list before the next tab.
    for name, ref in (("quest-selected", "map-3"), ("quest-list", "map-4")):
        header = (95, 198, 1045, 240)
        difference = _difference(crop(name, header), crop(ref, header))
        if difference > 2:
            raise ValueError(f"Journal transition {name} did not match {ref}: {difference}")
        report[name] = round(difference, 2)
    local = (452, 406, 778, 626)
    atlas = (296, 332, 935, 646)
    for name, reference, box in (("local-near", "local-far", local), ("local-again", "local-far", local),
                                 ("atlas-near", "atlas-far", atlas)):
        difference = _difference(crop(name, box), crop(reference, box))
        if difference < 7:
            raise ValueError(f"Map did not zoom between {name} and {reference}: {difference}")
        report[name] = round(difference, 2)

    # Stay inside the scrolling text, clear of the player model and the thumb.
    # A single step must visibly move the text, and Home must restore it.
    top, step, middle, last, first = (crop(name, (104, 220, 620, 685)) for name in
                                      ("stats-5", "statistics-step", "statistics-middle",
                                       "statistics-last", "statistics-first"))
    scrolling = [_difference(a, b) for a, b in ((top, step), (step, middle), (middle, last), (top, last))]
    restored = _difference(top, first)
    if min(scrolling) < 2 or restored > 1:
        raise ValueError(f"Statistics did not scroll and return to the first row: {scrolling}, Home {restored}")
    report["statistics"] = [round(x, 2) for x in (*scrolling, restored)]

    width, height, _ = PROFILES[profile]
    screen_width = width / min(width / 1280, height / 960)
    preview = (0.68 * screen_width, 220, 0.91 * screen_width, 820)
    near, far, turned, stats, reset = (screen(name, preview) for name in
                                       ("inventory-5", "zoom-out", "rotate", "preview-stats", "reset"))
    # The zoomed-out model exposes more of the tinted wall. Switching to
    # Stats should preserve the turn and distance, reopening resets both.
    change = _tint_fraction(far) - _tint_fraction(near)
    moves = [_difference(a, b) for a, b in ((near, far), (far, turned), (turned, stats), (near, reset))]
    if change < 0.05 or min(moves[:2]) < 6 or max(moves[2:]) > 4:
        raise ValueError(f"Unexpected preview zoom, rotation or reset: background delta {change}, changes {moves}")
    report["preview"] = [round(x, 3) for x in (change, *moves)]

    panel = (40, 220, 630, 732)
    if _difference(crop("magic-1", panel), crop("all-spells", panel)) > 4:
        raise ValueError("Right did not return from active effects to all spells")
    # The effect parchment is immediately to the right of the focused row.
    # Compare equal-sized regions without depending on glyph antialiasing.
    for name, active in (("last-spell", 1), ("previous-spell", 0), ("small-window", 0),
                         ("restored-window", 0), ("hover-exit", 1)):
        divisor = 2 if name == "small-window" else 1
        regions = [screen(name, tuple(v / divisor for v in _page_region((756, top, 1051, top + 52))))
                   for top in (572, 652)]
        coverage = [_parchment_fraction(region) for region in regions]
        if coverage[active] < 0.5 or coverage[1 - active] > 0.2:
            raise ValueError(f"Unexpected tooltip position in {name}, coverage {coverage}")
        report[name] = [round(x, 3) for x in coverage]
    return report


def _check_video_rows(crop, profile, resume):
    """Inspect the legend and the values inside the fixed selection frames."""
    width, height, _ = PROFILES[profile]
    legend = (-406, 746, -183, 779)
    change = _difference(crop("resolution-focused", legend, True), crop("brightness", legend, True))
    if (change < 8 if width * 3 > height * 4 else change > 1):
        raise ValueError(f"Unexpected widescreen legend change on {profile}: {change}")
    result = {"legend": round(change, 2)}
    if resume:
        for option, y, levels in (("blood", 593, ("high", "off", "low")),
                                  ("water", 325, ("normal", "high")),
                                  ("shadow", 257, ("high", "off", "low"))):
            box = (66, y - 19, 193, y + 19)
            values = [crop(option + "-" + level, box, True) for level in levels]
            changes = [_difference(a, b) for a, b in itertools.combinations(values, 2)]
            if min(changes) < 6:
                raise ValueError(f"Indistinguishable {option} settings: {changes}")
            if _difference(values[0], crop(option + "-restored", box, True)) > 1:
                raise ValueError(f"Failed to restore {option} setting")
            result[option] = [round(value, 2) for value in changes]
    return result


def inspect_pages(folder: Path, profile: str, resume: bool, *, addons: bool = False) -> dict:
    """Check the shipped parchment, page changes and prompts in XML coordinates.

    These are coarse visual checks for the stock Data files. Keep the captures
    for inspection of the artwork, individual strings, clipping and focus.
    """
    crop = _screen_crop(folder, profile)
    results = {}

    def parchment(name, box, low, high=1.0, centered=False):
        fraction = _parchment_fraction(crop(name, box, centered).resize((96, 72)))
        if not low <= fraction <= high:
            raise ValueError(f"Unexpected {name} parchment coverage {fraction:.2%} in {box}")
        results.setdefault(name, []).append(round(fraction, 3))

    def different(left, right, box, centered=False):
        difference = _difference(crop(left, box, centered), crop(right, box, centered))
        if difference < 8:
            raise ValueError(f"No visible change from {left} to {right} in {box}")
        results[left + "-" + right] = round(difference, 2)

    panel = (40, 260, 615, 704)
    center = (-306, 400, 306, 537)
    parchment("title", center, 0.45, centered=True)
    different("title", "continue" if resume else "new", (-300, 382, 300, 565), True)
    results["title-focus"] = _check_title_focus(crop, resume)
    if not resume:
        results["empty-load-row"] = _check_empty_load(crop)
        parchment("empty-load", (80, 265, 410, 453), .85, centered=True)
    else:
        results["title-options-ink"] = _check_title_options(crop)
        different("title-options", "title-gameplay", (-310, 320, 310, 610), True)
        different("title-gameplay", "title-back", (-310, 320, 310, 610), True)
        for name in ("credits", "credits-page"):
            parchment(name, (-510, 235, -300, 712), 0.4, centered=True)
        different("title", "credits", (-450, 216, 450, 742), True)
        different("credits", "credits-page", (-360, 215, 360, 730), True)
        parchment("return-title", center, 0.45, centered=True)
        different("return-title", "title-exit", (-300, 382, 300, 565), True)
        different("title-exit", "title-stay", (-300, 382, 300, 565), True)
        for name in ("save", "load", "title-load", "title-load-cancel"):
            parchment(name, (-400, 250, -70, 690), 0.56, centered=True)
            prompt = "delete-confirm" if name == "title-load-cancel" else name + "-confirm"
            different(name, prompt, (-276, 368, 276, 588), True)
        if addons:
            parchment("downloads", (-210, 315, 210, 635), 0.5, centered=True)
            different("last-download", "download-details", (-260, 385, 260, 565), True)
    if not resume:
        parchment("race", panel, 0.6)
        parchment("name", center, 0.75, centered=True)
        for frame in ("inline-name", "inline-typed", "name-accepted"):
            parchment(frame, panel, 0.6)
        different("inline-name", "inline-typed", (262, 128, 438, 180))
        different("name-accepted", "name-erased", (262, 128, 438, 180))
        name_box = (255, 126, 445, 179)
        if _difference(crop("name-accepted", name_box), crop("name-restored", name_box)) > 1:
            raise ValueError("Escape failed to restore the inline character name")
        different("race", "khajiit", (705, 250, 1220, 905))
        parchment("quest", center, 0.65, centered=True)
        results["quest-hud"] = _check_prison_hud(crop)
        results["pause-choice"] = _check_paused_notice(crop, "race-confirm")
        results["pause-quest"] = _check_paused_notice(crop, "quest")
        results["resumed-quest-hud"] = _check_prison_hud(crop, "resumed-quest")
        log = (folder / "process.log").read_text(errors="replace")
        results["autosave-notice"] = _check_initial_autosave(crop, log)
        results["quicksave-notice"] = _check_save_notice(crop, "quick")
        for menu, blocked in (("journal", "blocked-load"), ("pause", "blocked-save")):
            # The panel stays in place. The full warning extends across
            # the top edge, beyond the end of a normal saving notice.
            different(menu, blocked, (320, 34, 715, 80))
            unchanged = (-216, 308, 216, 644) if menu == "pause" else (98, 250, 558, 380)
            if _difference(crop(menu, unchanged, menu == "pause"),
                           crop(blocked, unchanged, menu == "pause")) > 2:
                raise ValueError(f"Shortcut changed the open {menu}")
        if log.count("'Quicksave' is saved") != 1 or "Loading saved game '" in log:
            raise ValueError("A blocked save shortcut wrote or loaded a character")
        results["compass"] = _check_prison_compass(crop)
    results["readied"] = _check_starting_spell(crop, resume)
    parchment("reload" if resume else "hud", center, 0, 0.15, centered=True)
    for name in ("wait", "wait-max"):
        parchment(name, (-279, 335, 279, 600), 0.70, centered=True)
    different("wait", "wait-max", (-187, 388, -127, 435), True)
    parchment("paused-wait", (-102, 305, 102, 650), 0.50, centered=True)
    different("wait-max", "paused-wait", (-85, 309, 85, 645), True)
    for box in ((-220, 388, 215, 435), (-115, 443, 115, 498)):
        if _difference(crop("wait-max", box, True), crop("resumed-wait", box, True)) > 2:
            raise ValueError("Pause did not preserve the wait duration")
    parchment("wait-cancel", center, 0, 0.15, centered=True)
    for name in ("options", "gameplay", "video", "resolutions", "audio", "controls", "bindings", "mouse", "gamepad"):
        parchment(name, (-200, 281, 200, 652), 0.5, centered=True)
    different("resolutions", "resolutions-back", (-90, 653, 74, 716), True)
    different("controls", "swapped", (76, 516, 164, 576), True)
    for left, right in (("bindings", "mouse"), ("mouse", "gamepad")):
        different(left, right, (-108, 198, 108, 253), True)
    different("bindings", "binding-change", (-259, 680, 259, 768), True)
    # Check Back, the displaced key. Forward also loses its focus
    # highlight when the user clicks Defaults.
    for before, after, box in (("bindings", "keys-swapped", (119, 332, 166, 395)),
                               ("attack", "mouse-swapped", (82, 537, 117, 582))):
        different(before, after, box, True)
        device = after.split("-")[0]
        for expected, frame in [(after, device + "-preserved"), (before, device + "-restored")]:
            if _difference(crop(expected, box, True), crop(frame, box, True)) > 2:
                raise ValueError(f"Binding did not match {expected} in {frame}")
    different("keys-reset", "keys-cancel", (-259, 400, 259, 540), True)
    if _difference(crop("keys-swapped", (119, 332, 166, 395), True),
                   crop("keys-cancel", (119, 332, 166, 395), True)) > 2:
        raise ValueError("Cancelling the reset changed keyboard bindings")
    texture = (34, 354, 221, 421)
    different("texture-large", "texture-medium", texture, True)
    different("texture-medium", "texture-small", texture, True)
    if _difference(crop("texture-large", texture, True), crop("texture-restored", texture, True)) > 1:
        raise ValueError("Texture size did not wrap back to its initial setting")
    results["video-rows"] = _check_video_rows(crop, profile, resume)
    # Sample a strip of the prison wall clear of the paper and avatar.
    for name in ("wait", "stats", "inventory", "magic", "pause", "wait-cancel", "reload" if resume else "quest"):
        tinted = name in ("wait", "stats", "inventory", "magic", "pause")
        fraction = _tint_fraction(crop(name, (140, 24, 1010, 81)))
        if (tinted and fraction < 0.80) or (not tinted and fraction > 0.15):
            raise ValueError(f"Unexpected {name} background tint coverage {fraction:.2%}")
        results[name + "-tint"] = round(fraction, 3)
    for name in ("wait", "pause", "options"):
        fraction = _tint_fraction(crop(name, (78, 843, 518, 925)))
        if fraction < 0.9:
            raise ValueError(f"HUD still visible under {name}")
        results[name + "-hud-hidden"] = round(fraction, 3)
    width, height, _ = PROFILES[profile]
    screen_width = width / min(width / 1280, height / 960)
    for name in ("stats", "inventory", "magic"):
        box = (0.675 * screen_width, 288, 0.90 * screen_width, 826)
        fraction = _tint_fraction(crop(name, box))
        if fraction > 0.70:
            raise ValueError(f"Missing or tinted character preview on {name} ({fraction:.2%} background)")
        results[name + "-preview"] = round(1 - fraction, 3)
    for page in ("stats", "inventory", "magic", "map", "journal"):
        parchment(page, (138, 849, 603, 916), 0.18)
    results["brackets"] = _check_page_brackets(crop)
    for page in ("stats", "inventory", "magic"):
        parchment(page, panel, 0.40)
    different("stats", "inventory", panel)
    different("inventory", "magic", panel)
    different("stats", "magic", panel)
    results["inventory-stolen"] = _check_prison_apparel(crop)
    results["pause-inventory"] = _check_pause_overlay(crop, "inventory")
    parchment("map", panel, 0.7)
    parchment("journal", (794, 390, 1140, 702), 0.6)
    parchment("pause", (-102, 305, 102, 650), 0.50, centered=True)
    different("pause", "quit", center, True)
    return results


def check_save(path: Path, content: dict[str, str] | None = None, *, controller_name=False) -> dict:
    state = load_save(path)
    if content is not None:
        loaded = {item["plugin"]: item["fingerprint"] for item in state["content"]}
        if loaded != content:
            raise ValueError(f"Unexpected saved content {loaded}, expected {content}")
    player = state["player"]
    stage = next((q["stage"] for q in state["quests"] if q["quest"] == TUTORIAL), -1)
    expected = ({"name": "Aya", "female": False, "race": "content:oblivion.esm:000907", "cell": PRISON}
                if controller_name else {"name": PLAYER, "female": True, "race": KHAJIIT, "cell": PRISON})
    actual = {key: player.get(key) for key in expected}
    if actual != expected or not player["appearance"] or stage < 10:
        raise ValueError(f"Unexpected saved character or quest state {actual}, tutorial stage {stage}")
    _, dates = read_journal(path.read_bytes())
    tutorial = [date for (quest, number, _), date in dates.items() if quest == TUTORIAL and number == 10]
    if tutorial != [(27, 7, 433)]:
        raise ValueError(f"Unexpected tutorial journal dates {tutorial}")
    return {**actual, "tutorial_stage": stage, "tutorial_date": tutorial[0],
            "schema_version": state["schema_version"], "sha256": digest(path)}


def compare_reload(root: Path, profile: str) -> dict:
    """Check the static portions of the player pages, excluding the animated model."""
    before = _screen_crop(root / "new", profile)
    after = _screen_crop(root / "continue", profile)
    rect = (40, 260, 615, 704)
    difference = {}
    for page in ("stats", "inventory", "magic", "journal"):
        difference[page] = round(_difference(before(page, rect), after(page, rect)), 3)
        # Leave room for hover changes and renderer rounding. A missing page
        # or a navigation failure changes the entire region by much more.
        if difference[page] > 5:
            raise ValueError(f"{page} changed on reload, mean channel difference {difference[page]}")
    return difference


def parse_options(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--data", type=Path, default=os.environ.get("OBLIVION_DATA", DEFAULT_DATA))
    parser.add_argument("--openmw", type=Path, default=SOURCE / "build/openmw")
    parser.add_argument("--resources", type=Path, default=SOURCE / "build/resources")
    parser.add_argument("--profile", choices=PROFILES, action="append")
    parser.add_argument("--dlc-list", action="store_true", help="Load plugins in Data/DLCList.txt order in every run")
    parser.add_argument("--all-actions", action="store_true",
                        help="Include every optional interaction and the character editor. Add --dlc-list for plugins.")
    parser.add_argument("--save-actions", action="store_true",
                        help="Create, overwrite, delete and reload saves in a separate disposable profile")
    parser.add_argument("--item-actions", action="store_true",
                        help="Check books, maintenance, hotkeys, poison, quest items and Spell Tomes when loaded")
    parser.add_argument("--magic-actions", action="store_true",
                        help="Check staff charges, powers, apparel, potions, food, scrolls and effects across quickload")
    parser.add_argument("--service-actions", action="store_true",
                        help="Barter, repair and train at Fire and Steel, then persuade a spell merchant and buy a spell")
    parser.add_argument("--progression-actions", action="store_true",
                        help="Make a class, read a skill book, sleep, level up and reload")
    parser.add_argument("--craft-actions", action="store_true",
                        help="Use a Sigil Stone, edit a spell, mix potions and enchant a weapon")
    parser.add_argument("--crime-actions", action="store_true",
                        help="Pay and resist arrest, then check confiscation, the sentence, penalties and manual escape")
    parser.add_argument("--stealth-actions", action="store_true",
                        help="Check vampire dreams, feeding, restored powers, pickpocketing and sneak attack notices")
    parser.add_argument("--exploration-actions", action="store_true",
                        help="Pick a lock, dive, resurface, follow the Nirnroot quest and use the map while riding")
    parser.add_argument("--character-editor", action="store_true",
                        help="Cycle the ten stock races, inspect their bonuses and exercise the face and hair controls")
    args = parser.parse_args(argv)
    if args.all_actions:
        for option in vars(args):
            if option.endswith("_actions") or option == "character_editor":
                setattr(args, option, True)
    return parser, args


def main() -> int:
    parser, args = parse_options()
    for path in (args.openmw, args.resources, args.data / "Oblivion.esm"):
        if not path.exists():
            parser.error(f"Missing {path}")
    plugins = installed_dlc(args.data) if args.dlc_list else []
    orrery = any(p.casefold() == "dlcorrery.esp" for p in plugins)
    content = {name.casefold(): "sha256:" + digest(args.data / name) for name in ["Oblivion.esm", *plugins]}
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    addons = has_addons(args.data)
    report = {"executable": digest(args.openmw), "master": content["oblivion.esm"].removeprefix("sha256:"),
              "addons": addons, "plugins": plugins, "content": content,
              "runs": {}, "passed": False}
    try:
        for name in args.profile or PROFILES:
            root = output / name
            root.mkdir()
            run = report["runs"][name] = {}
            variables = {"data": str(args.data.resolve()), "resources": str(args.resources.resolve()),
                         "openmw": str(args.openmw.resolve()), "profile_dir": str(root)}
            for step in ("new", "continue"):
                manifest = root / (step + ".json")
                write_scenario(manifest, build_scenario(name, step == "continue", addons=addons), plugins)
                print(f"Running {name} {step}", flush=True)
                result = oblivion_compat.run_scenario(manifest, root / step, variables)
                run[step] = result["passed"]
                if not result["passed"]:
                    raise ValueError(f"See {root / step / 'scenario.json'}")
                run[step + "_pages"] = inspect_pages(root / step, name, step == "continue", addons=addons)
                saves = list((root / "user/saves").glob("*/Quicksave.omwsave"))
                if len(saves) != 1:
                    raise ValueError(f"Expected one quicksave, found {saves}")
                verified = check_save(saves[0], content)
                if run.setdefault("save", verified) != verified:
                    raise ValueError("Continue changed the saved character")
            run["reload_difference"] = compare_reload(root, name)
            if args.save_actions:
                print(f"Running {name} manual saves and deletion", flush=True)
                run["slots"] = check_slots(root, name, plugins, saves[0], content, variables)
            def visit(label, scenario, inspect, *, source=None):
                folder = root / label
                manifest = root / (label + ".json")
                source = source or saves[0]
                before = digest(source)
                write_scenario(manifest, scenario, plugins)
                result = oblivion_compat.run_scenario(manifest, folder, {
                    **variables, "profile_dir": str(folder), "save": str(source)})
                if not result["passed"]:
                    raise ValueError(f"See {folder / 'scenario.json'}")
                if digest(source) != before:
                    raise ValueError(f"{label} scenario changed the input quicksave")
                run[label] = inspect(folder, name)

            if args.item_actions:
                print(f"Running {name} inventory reading and maintenance", flush=True)
                visit("items", build_item_scenario(name), inspect_items)
                print(f"Running {name} bow poison and mixed controller and keyboard hotkeys", flush=True)
                visit("hotkeys", build_hotkey_scenario(name), inspect_hotkeys)
                print(f"Running {name} protected quest items and a scripted equip message", flush=True)
                visit("quest-items", build_quest_item_scenario(name), inspect_quest_items)
                if (index := tome_index(plugins)) is not None:
                    print(f"Running {name} spell tome dialogue and reload", flush=True)
                    visit("tomes", build_tome_scenario(name, index), inspect_tomes)
            if args.magic_actions:
                print(f"Running {name} staff depletion and soul gem recharge", flush=True)
                visit("staff", build_staff_scenario(name), inspect_staff)
                print(f"Running {name} powers and timed effects", flush=True)
                visit("powers", build_magic_scenario(name), inspect_magic)
                print(f"Running {name} apparel, potions, food and scrolls", flush=True)
                visit("consumption", build_consumption_scenario(name), inspect_consumption)
                print(f"Running {name} raw ingredients and saved Alchemy effects", flush=True)
                visit("wortcraft", build_wortcraft_scenario(name), inspect_wortcraft)
                print(f"Running {name} scripted ingredients and delayed ability", flush=True)
                visit("scripted-food", build_scripted_food_scenario(name), inspect_scripted_food)
                print(f"Running {name} quest drinks and active sources", flush=True)
                visit("quest-drinks", build_quest_drink_scenario(name), inspect_quest_drinks)
                print(f"Running {name} potion limits before and after resuming play", flush=True)
                visit("potion-limit", build_potion_limit_scenario(name), inspect_potion_limit)
                print(f"Running {name} Heart of Order and Greenmote overdose", flush=True)
                visit("ability-food", build_ability_food_scenario(name), inspect_ability_food)
            if args.service_actions:
                print(f"Running {name} merchant and training dialogue", flush=True)
                visit("services", build_service_scenario(name), inspect_services)
                print(f"Running {name} persuasion and spell purchase", flush=True)
                visit("spell-shop", build_spell_shop_scenario(name, orrery=orrery), inspect_spell_shop)
            if args.progression_actions:
                print(f"Running {name} custom class, skill perk and level up", flush=True)
                visit("progression", build_progression_scenario(name), inspect_progression)
            if args.craft_actions:
                print(f"Running {name} Sigil Stone and spellmaking", flush=True)
                visit("altar", build_altar_scenario(name), inspect_altar)
                print(f"Running {name} alchemy and weapon enchanting", flush=True)
                visit("workshop", build_workshop_scenario(name, orrery=orrery), inspect_workshop)
            if args.stealth_actions:
                print(f"Running {name} vampire dreams and feeding", flush=True)
                visit("vampire", build_vampire_scenario(name), inspect_vampire)
                print(f"Running {name} pickpocket placement and refusal", flush=True)
                visit("pockets", build_pockets_scenario(name), inspect_pockets)
                for weapon in ("fists", "dagger", "bow"):
                    print(f"Running {name} {weapon} sneak attack and damage notice", flush=True)
                    visit("sneak-" + weapon, build_sneak_scenario(name, weapon),
                          lambda path, profile, item=weapon: inspect_sneak(path, profile, item))
            if args.crime_actions:
                print(f"Running {name} payment and resistance", flush=True)
                visit("fine", build_fine_scenario(name), inspect_fine)
                print(f"Running {name} guard dialogue and jail admission", flush=True)
                visit("arrest", build_arrest_scenario(name, orrery=orrery),
                      lambda path, profile: inspect_arrest(path, profile, orrery=orrery))
                print(f"Running {name} prison sentence and release", flush=True)
                admission, = (root / "arrest/userdata/saves").glob("*/Quicksave.omwsave")
                visit("release", build_release_scenario(name, orrery=orrery),
                      lambda path, profile: inspect_release(path, profile, admission, orrery=orrery), source=admission)
                print(f"Running {name} manual prison lock", flush=True)
                visit("jail-lock", build_jail_lock_scenario(name),
                      lambda path, profile: inspect_jail_lock(path, profile, orrery=orrery), source=admission)
            if args.exploration_actions:
                print(f"Running {name} lockpicking and breath meter", flush=True)
                visit("exploration", build_exploration_scenario(name), inspect_exploration)
                print(f"Running {name} Nirnroot harvest and active quest", flush=True)
                visit("harvest", build_harvest_scenario(name), inspect_harvest)
                print(f"Running {name} mounted inventory, maps and reload", flush=True)
                visit("riding", build_riding_scenario(name), inspect_riding)
                print(f"Running {name} mounted travel to Castle Skingrad", flush=True)
                ride, = (root / "riding/userdata/saves").glob("*/Quicksave.omwsave")
                visit("castle", build_castle_scenario(name), inspect_castle, source=ride)
                print(f"Running {name} mounted travel to Grateful Pass Stables", flush=True)
                visit("stables", build_stables_scenario(name), inspect_stables, source=ride)
            if plugins:
                print(f"Running {name} missing DLC rejection and copy", flush=True)
                run["missing"] = check_missing(root, name, plugins, saves[0], variables)
            focus = root / "focus.json"
            write_scenario(focus, build_focus_scenario(name), plugins)
            print(f"Running {name} tab navigation and focused window close", flush=True)
            result = oblivion_compat.run_scenario(focus, root / "focus", {**variables, "save": str(saves[0])})
            run["focus"] = result["passed"]
            if not result["passed"]:
                raise ValueError(f"See {root / 'focus/scenario.json'}")
            run["navigation"] = inspect_focus(root / "focus", name)
            controller = root / "controller.json"
            write_scenario(controller, build_controller_scenario(name), plugins)
            print(f"Running {name} SDL controller navigation and remapping", flush=True)
            result = oblivion_compat.run_scenario(controller, root / "controller", {**variables, "save": str(saves[0])})
            run["controller"] = result["passed"]
            if not result["passed"]:
                raise ValueError(f"See {root / 'controller/scenario.json'}")
            run["bindings"] = inspect_controller(root / "controller", name)
            naming = root / "naming.json"
            write_scenario(naming, build_naming_scenario(name), plugins)
            print(f"Running {name} controller character naming", flush=True)
            folder = root / "naming"
            result = oblivion_compat.run_scenario(naming, folder, variables)
            if not result["passed"]:
                raise ValueError(f"See {folder / 'scenario.json'}")
            autosave, = (folder / "userdata/saves").glob("*/Autosave.omwsave")
            run["naming"] = check_save(autosave, content, controller_name=True)
            run["name_edits"] = inspect_naming(folder, name)
            if args.character_editor:
                editor = root / "editor.json"
                write_scenario(editor, build_editor_scenario(name), plugins)
                print(f"Running {name} character editor", flush=True)
                folder = root / "editor"
                result = oblivion_compat.run_scenario(editor, folder, variables)
                if not result["passed"]:
                    raise ValueError(f"See {folder / 'scenario.json'}")
                run["character_editor"] = inspect_editor(folder, name)
            rest = root / "wait.json"
            write_scenario(rest, build_wait_scenario(name), plugins)
            print(f"Running {name} wait cancellation and quickload", flush=True)
            folder = root / "wait"
            result = oblivion_compat.run_scenario(rest, folder, {
                **variables, "profile_dir": str(folder), "save": str(saves[0])})
            if not result["passed"]:
                raise ValueError(f"See {folder / 'scenario.json'}")
            saved, = (folder / "user/saves").glob("*/Quicksave.omwsave")
            log = (folder / "process.log").read_text(errors="replace")
            run["airborne_wait"] = verify_airborne_wait(log, _screen_crop(folder, name))
            run["wait"] = verify_wait(log, load_save(saves[0])["clock"], load_save(saved)["clock"])
            if check_save(saves[0], content) != run["save"]:
                raise ValueError("Menu navigation changed the saved character")
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        (output / "verification.json").write_text(json.dumps(report, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
