#!/usr/bin/env python3
"""Exercise the title, character creation, journal and save UI with normal input.

Requires the user's game data, a built engine, Xvfb, xdotool, ImageMagick and
Pillow. Captures and saves stay under a fresh output directory. No account,
desktop session, game installation, or existing user profile is changed.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys

import oblivion_compat
from tes4_runtime_state import load_save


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


def build_scenario(profile: str, resume: bool) -> dict:
    width, height, scaling = PROFILES[profile]
    actions = []
    expected = ["Selected game profile: oblivion", "Quitting peacefully"]
    zoom = min(width / 1280, height / 960)

    def wait(pattern):
        actions.append({"type": "wait_log", "pattern": pattern, "timeout_seconds": 150})
        expected.append(pattern)

    def delay(seconds):
        actions.append({"type": "sleep", "seconds": seconds})

    def key(value):
        actions.append({"type": "key", "value": value})
        delay(0.45)

    def snap(name, settle=0.45):
        delay(settle)
        actions.append({"type": "screenshot", "name": name + ".png", "minimum_entropy": 0.02})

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
    key("Return")
    snap("continue" if resume else "new")
    key("Return")
    if resume:
        wait("Loading saved game 'Quicksave' for character '" + PLAYER + "'")
        wait("M10 native music state music/dungeon")
        snap("reload", 4)
    else:
        wait(r"(?i)M10 video playback: video[\\/]OblivionIntro\.bik")
        expected.append("M10 native new-game start: ImperialDungeon01")
        snap("intro", 4)
        key("Escape")
        wait("M10 native music state music/dungeon")
        snap("race", 3)
        click(350, 153)
        snap("name")
        actions.append({"type": "type", "value": PLAYER, "delay_ms": 80})
        key("Return")
        click(558, 248)
        click(558, 339)
        wait("M11 player assembled: sex=female view=third")
        snap("khajiit")
        click(506, 805)
        wait("M7 ObScript: setstage quest=" + re.escape(TUTORIAL) + " stage=10")
        snap("quest", 1.2)
        key("Return")
        wait("'Autosave' is saved")
        snap("hud")
    for shortcut, screen in (("F1", "stats"), ("F2", "inventory"), ("F3", "magic"), ("F4", "map")):
        key(shortcut)
        snap(screen)
    key("Tab")
    key("j")
    snap("journal")
    key("Tab")
    if not resume:
        key("F5")
        wait("'Quicksave' is saved")
    key("Escape")
    snap("pause")
    click(width / zoom / 2, 636)
    snap("quit")
    key("Up")
    actions.append({"type": "key", "value": "Return"})
    return {
        "schema_version": 1,
        "name": f"oblivion-ui-{profile}-{'continue' if resume else 'new'}",
        "cwd": "{source}",
        "environment": {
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
        "forbidden_log": ["Selected game profile: morrowind", "Error in frame", "onFrame failed",
                          "Failed to load saved game", "Failed to save game", "RigGeometry did not find bone",
                          "Warning: detected OpenGL error", "doesn.t match OpenMW binary",
                          "Segmentation fault", "Assertion.*failed", "Aborted"],
    }


def inspect_pages(folder: Path, profile: str, resume: bool) -> dict:
    """Check the shipped parchment, page changes and prompts in XML coordinates.

    These are coarse visual checks for the stock Data files. Keep the captures
    for inspection of the artwork, individual strings, clipping and focus.
    """
    from PIL import Image, ImageChops, ImageStat

    width, height, _ = PROFILES[profile]
    scale = min(width / 1280, height / 960)
    results = {}
    screens = {}

    def crop(name, box, centered=False):
        if name not in screens:
            with Image.open(folder / (name + ".png")) as source:
                if source.size != (width, height):
                    raise ValueError(f"Unexpected {name} size {source.size}")
                screens[name] = source.convert("RGB")
        x, y, right, bottom = (round(v * scale) for v in box)
        offset = width // 2 if centered else 0
        return screens[name].crop((x + offset, y, right + offset, bottom))

    def parchment(name, box, low, high=1.0, centered=False):
        region = crop(name, box, centered).resize((96, 72))
        pixels = region.load()
        total = 0
        for y in range(region.height):
            for x in range(region.width):
                r, g, b = pixels[x, y]
                total += r > 175 and g > 135 and r > b + 20
        fraction = total / (region.width * region.height)
        if not low <= fraction <= high:
            raise ValueError(f"Unexpected {name} parchment coverage {fraction:.2%} in {box}")
        results.setdefault(name, []).append(round(fraction, 3))

    def different(left, right, box, centered=False):
        change = ImageChops.difference(crop(left, box, centered), crop(right, box, centered))
        difference = sum(ImageStat.Stat(change).mean) / 3
        if difference < 8:
            raise ValueError(f"No visible change from {left} to {right} in {box}")
        results[left + "-" + right] = round(difference, 2)

    panel = (40, 260, 615, 704)
    center = (-306, 400, 306, 537)
    parchment("title", center, 0.45, centered=True)
    different("title", "continue" if resume else "new", (-300, 382, 300, 565), True)
    if not resume:
        parchment("race", panel, 0.6)
        parchment("name", center, 0.75, centered=True)
        different("race", "khajiit", (705, 250, 1220, 905))
        parchment("quest", center, 0.65, centered=True)
    parchment("reload" if resume else "hud", center, 0, 0.15, centered=True)
    for page in ("stats", "inventory", "magic", "map", "journal"):
        parchment(page, (130, 865, 595, 932), 0.18)
    for page in ("stats", "inventory", "magic"):
        parchment(page, panel, 0.40)
    different("stats", "inventory", panel)
    different("inventory", "magic", panel)
    different("stats", "magic", panel)
    parchment("map", panel, 0, 0.35)
    parchment("journal", (794, 390, 1140, 702), 0.6)
    parchment("pause", (-102, 305, 102, 650), 0.50, centered=True)
    different("pause", "quit", center, True)
    return results


def check_save(path: Path) -> dict:
    state = load_save(path)
    player = state["player"]
    stage = next((q["stage"] for q in state["quests"] if q["quest"] == TUTORIAL), -1)
    expected = {"name": PLAYER, "female": True, "race": KHAJIIT, "cell": PRISON}
    actual = {key: player.get(key) for key in expected}
    if actual != expected or not player["appearance"] or stage < 10:
        raise ValueError(f"Unexpected saved character or quest state {actual}, tutorial stage {stage}")
    return {**actual, "tutorial_stage": stage, "schema_version": state["schema_version"], "sha256": digest(path)}


def compare_reload(root: Path, profile: str) -> dict:
    """Check the static portions of the player pages, excluding the animated model."""
    from PIL import Image, ImageChops, ImageStat

    width, height, _ = PROFILES[profile]
    scale = min(width / 1280, height / 960)
    rect = tuple(round(v * scale) for v in (40, 260, 615, 704))
    difference = {}
    for page in ("stats", "inventory", "magic", "journal"):
        with Image.open(root / "new" / (page + ".png")) as before, \
                Image.open(root / "continue" / (page + ".png")) as after:
            changes = ImageChops.difference(before.crop(rect).convert("RGB"), after.crop(rect).convert("RGB"))
        difference[page] = round(sum(ImageStat.Stat(changes).mean) / 3, 3)
        # Leave room for hover changes and renderer rounding. A missing page
        # or a navigation failure changes the entire region by much more.
        if difference[page] > 5:
            raise ValueError(f"{page} changed on reload, mean channel difference {difference[page]}")
    return difference


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--data", type=Path, default=os.environ.get("OBLIVION_DATA", DEFAULT_DATA))
    parser.add_argument("--openmw", type=Path, default=SOURCE / "build/openmw")
    parser.add_argument("--resources", type=Path, default=SOURCE / "build/resources")
    parser.add_argument("--profile", choices=PROFILES, action="append")
    args = parser.parse_args()
    for path in (args.openmw, args.resources, args.data / "Oblivion.esm"):
        if not path.exists():
            parser.error(f"Missing {path}")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    report = {"executable": digest(args.openmw), "master": digest(args.data / "Oblivion.esm"),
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
                manifest.write_text(json.dumps(build_scenario(name, step == "continue"), indent=2) + "\n")
                print(f"Running {name} {step}", flush=True)
                result = oblivion_compat.run_scenario(manifest, root / step, variables)
                run[step] = result["passed"]
                if not result["passed"]:
                    raise ValueError(f"See {root / step / 'scenario.json'}")
                run[step + "_pages"] = inspect_pages(root / step, name, step == "continue")
                saves = list((root / "user/saves").glob("*/Quicksave.omwsave"))
                if len(saves) != 1:
                    raise ValueError(f"Expected one quicksave, found {saves}")
                verified = check_save(saves[0])
                if run.setdefault("save", verified) != verified:
                    raise ValueError("Continue changed the saved character")
            run["reload_difference"] = compare_reload(root, name)
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        (output / "verification.json").write_text(json.dumps(report, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
