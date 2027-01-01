#!/usr/bin/env python3
"""Play from the Oblivion title through the tutorial, then restart and Continue.

The test profile includes a read-only player observer. Its messages guide the
mouse, keyboard and SDL controller. All screenshots, saves, exact input
manifests and observer sources stay in a private output directory.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys

import oblivion_compat
from oblivion_ui_observer import adapt_observer
from oblivion_ui_regression import DEFAULT_DATA, PLAYER, SOURCE, build_scenario, digest
from oblivion_ui_route import adapt_actions, key, press, quit_game, release, sleep, snap, wait
import sewer_regression
import verify_oblivion_sewer_escape as sewer_audit
from tes4_runtime_state import load_save


def build_course(args, out):
    manifest = sewer_regression.prepare(args, out)
    data = json.loads(manifest.read_text())
    files = {f["path"]: f for f in data["files"]}
    config = files["config/openmw.cfg"]
    config["content"] = (config["content"].replace("start=ImperialDungeon01\n", "")
                         .replace("skip-menu=1", "skip-menu=0").replace("new-game=1", "new-game=0"))
    files["config/settings.cfg"]["content"] += "\n[Game]\ndifficulty = 0\n"
    observer = files["test-data/scripts/tutorial_passage_observer.lua"]
    observer["content"] = adapt_observer(observer["content"])
    data.update(name="Oblivion title, new game and tutorial escape", terminate_after_actions=False,
                virtual_gamepad="sdl", sdl_input_timeout_seconds=300, actions=adapt_actions(data["actions"]))
    data["environment"].update(OPENMW_OBLIVION_UI_AUDIT="1", LP_NUM_THREADS="3",
                               __GLX_VENDOR_LIBRARY_NAME="mesa", SDL_VIDEO_DRIVER="x11")
    data["forbidden_log"].append(r"Changed setting: \[Game\] difficulty = -?[1-9]\d*")
    if getattr(args, "with_sound", False):
        # Process installed music and speech at normal speed on the private
        # display. Keep the user's output device free during a long replay.
        data["command"].remove("--no-sound=1")
        data["environment"]["ALSOFT_DRIVERS"] = "null"
        data["expected_log"].extend([
            r'Playing "music/special/tes4title\.mp3"', "M10 voice playback:", "M11 lip companion:",
        ])
        data["forbidden_log"].append("Failed to create audio decoder")
    data["expected_log"].extend("TES4 UI text check: menu=" + menu + " labels=" for menu in (
        "mainmenu", "racesexmenu", "classmenu", "skillsmenu", "questaddedmenu", "statsmenu"))
    data["expected_log"].extend([
        "Selected game profile: oblivion", "Joined northern patrol both dead",
        "character_menu command=showbirthsignmenu", "Before exiting the sewers.*buttons=4",
        "setstage quest=content:oblivion.esm:01e723 stage=100", "Quitting peacefully",
    ])
    data["forbidden_log"].extend([
        "TES4 UI text overflow", "TES4 UI text overlap", "TES4 UI missing image",
        "Selected game profile: morrowind", "Failed to save game", "doesn.t match OpenMW binary",
    ])
    oblivion_compat.validate_scenario_manifest(data)
    sewer_regression.write(manifest, data)
    return manifest


def build_continue(name: str) -> dict:
    """Drive the actual returning title, with the same observer in the content list."""
    data = build_scenario("wide", True)
    config = next(f for f in data["files"] if f["path"] == "config/openmw.cfg")
    config["content"] += 'data="{observer}"\ncontent=tutorial-passage-observer.omwscripts\n'
    data["environment"].update(OPENMW_M15_EVENTS="{output}/combat-events.jsonl",
                               OPENMW_M15_RUN_ID="ui-continue", OPENMW_M15_EPOCH="3")
    opening = []
    for action in data["actions"]:
        if action.get("pattern", "").startswith("M10 native music state"):
            break
        if action["type"] == "wait_log":
            action.update(pattern=action["pattern"].replace(PLAYER, re.escape(name)),
                          abort_on_failure=True, timeout_seconds=240)
        opening.append(action)
    else:
        raise ValueError("Returning title has no Continue handoff")
    data.update(name="Oblivion exterior Continue", timeout_seconds=720)

    def changed(name, previous, box, minimum=12):
        return {**snap(name), "wait_for_image_seconds": 60, "abort_on_failure": True,
                "wait_for_change": {"from": previous + ".png", "box": box, "minimum": minimum}}

    # Layout precedes presentation. Under load the first frame can take
    # seconds after the HUD audit, leaving keys queued on the loading page.
    # Require the health bars to replace the loading art, then the book to
    # open and close, without replaying any of the toggle inputs.
    bars = [36, 641, 130, 674]
    book = [38, 133, 420, 485]
    prompt = [365, 258, 914, 450]
    pause_heading = [549, 210, 735, 296]
    # Place the flag off the player arrow. Navigate the three-choice prompt
    # in button order and remove the flag before saving the character again.
    marker = [
        {"type": "mouse_move_absolute", "x": 530, "y": 327}, sleep(.5),
        press("Shift_L"), sleep(.4), {"type": "mouse_click"}, sleep(.4), release("Shift_L"),
        changed("set-marker", "map", prompt), key("Return"), sleep(.75),
        changed("marked", "set-marker", prompt), key("x"), sleep(.75),
        changed("move-marker", "marked", prompt), key("Down"), sleep(.4), key("Down"), sleep(.4),
        key("Return"), sleep(.75), changed("unmarked", "move-marker", prompt),
    ]
    data["actions"] = [
        *opening, sleep(.5), snap("loading"), wait("TES4 UI text check: menu=hudmainmenu labels=", 325),
        sleep(4), changed("reloaded", "loading", bars, 28),
        key("F1"), wait("TES4 UI text check: menu=statsmenu labels=[1-9]"),
        sleep(2), changed("identity", "reloaded", book, 24),
        key("F4"), wait("TES4 UI text check: menu=mapmenu labels=[1-9]"),
        sleep(2), changed("map", "identity", book), *marker,
        # The local selection centers the Sewers door. The first world
        # destination in the base game is Anvil Castle Gate. The viewport
        # stops at the west edge before the icon reaches the center.
        key("Page_Down"), sleep(.75), changed("door", "unmarked", [368, 352, 487, 396], 24),
        key("Right"), sleep(.75), changed("province", "door", book, 24),
        key("Page_Down"), sleep(.75), changed("destination", "province", book, 24),
        {"type": "mouse_move_absolute", "x": 414, "y": 369}, sleep(.5),
        press("Shift_L"), sleep(.4), {"type": "mouse_click"}, sleep(.4), release("Shift_L"),
        changed("travel", "destination", prompt, 30),
        # Escape puts Pause above the question. Returning keeps the
        # request pending until the player chooses No.
        key("Escape"), sleep(.75), changed("paused-travel", "travel", pause_heading, 43),
        key("Return"), sleep(.75), changed("resumed-travel", "paused-travel", pause_heading, 43),
        key("Down"), sleep(.4), key("Return"), sleep(.75), changed("declined", "resumed-travel", prompt, 30),
        key("Return"), sleep(.75), changed("travel-key", "declined", prompt, 30),
        key("Down"), sleep(.4), key("Return"), sleep(.75), changed("cancelled", "travel-key", prompt, 30),
        key("Tab"), sleep(.75), changed("world", "cancelled", bars, 24),
        key("j"), sleep(2), changed("journal", "world", book, 24),
        key("Tab"), sleep(.75), changed("closed", "journal", bars, 24),
        key("F5"), wait("'Quicksave' is saved", 110), *quit_game("continue"),
    ]
    data["expected_log"] = [
        "Selected game profile: oblivion", "Quitting peacefully", "'Quicksave' is saved",
        *(a["pattern"] for a in opening if a["type"] == "wait_log"),
        *(f"TES4 UI text check: menu={menu} labels=[1-9]" for menu in (
            "mainmenu", "messagemenu", "loadingmenu", "statsmenu", "mapmenu", "pausemenu")),
    ]
    return data


EXTERIOR = "content:oblivion.esm:005e3d"
MILESTONES = {
    "content:oblivion.esm:01e723": 100,  # Tutorial
    "content:oblivion.esm:01e724": 20,   # Deliver the Amulet
    "content:oblivion.esm:02466e": 88,   # Charactergen
}


def exterior_identity(state):
    player = state["player"]
    stages = {q["quest"]: q["stage"] for q in state["quests"] if q["quest"] in MILESTONES}
    if stages != MILESTONES or player["cell"] != EXTERIOR or player["actor_values"]["health.current"] <= 0:
        raise ValueError(f"Expected a living player outside the sewers after the tutorial, saw {player['cell']} {stages}")
    if not player["appearance"] or player["character_generation"]["tracking"]:
        raise ValueError("The player has no appearance or is still in character creation")
    identity = {k: player[k] for k in ("name", "race", "female", "class", "birthsign", "cell",
                                        "character_generation_flags")}
    face = json.dumps(player["appearance"], sort_keys=True).encode()
    return {"player": identity, "quests": stages, "appearance_sha256": hashlib.sha256(face).hexdigest()}


def native_run(folder: Path):
    events = sewer_audit.events(folder)
    starts = [e for e in events if e["event"] == "run-start"]
    ends = [e for e in events if e["event"] == "run-end"]
    if len(starts) != 1 or len(ends) != 1 or len({e["pid"] for e in events}) != 1:
        raise ValueError(f"Expected a single native session in {folder}")
    if any(ends[0][key] for key in ("error_count", "pending_count", "unsupported_count")):
        raise ValueError(f"Unresolved native work in {folder}")
    return events


def verify_exit(folder: Path):
    report = sewer_audit.report(folder)
    config = (folder / "config/openmw.cfg").read_text()
    events = native_run(folder)
    if ("skip-menu=0" not in config or "new-game=0" not in config or report["shutdown_requested"]
            or any("--load-savegame" in param for param in report["command"])
            or any(e["event"] == "load-complete" for e in events)):
        raise ValueError("The run must enter the world from New and exit through Quit without reloading")
    text = (folder / "process.log").read_text(errors="replace")
    observed = [int(n) for n in re.findall(r"Escape outer segment (\d+) ready", text)]
    if observed != list(range(1, 68)):
        raise ValueError(f"Missing or repeated sewer segments: {observed}")
    if text.count("M5 door activation: result=teleport ref=content:oblivion.esm:04bed7") != 1:
        raise ValueError("Expected exactly one sewer exit teleport")
    path, state = sewer_audit.save(folder)
    receipt = sewer_audit.check_saved_receipt(folder, events, path, state)
    return path, {"sha256": receipt["save_sha256"], "actions": len(report["actions"]), **exterior_identity(state)}


def play(manifest: Path, folder: Path, variables):
    trace = manifest.parent / (manifest.stem + "-actions.txt")
    with trace.open("w", buffering=1) as log:
        def started(index, action):
            label = action.get("pattern", action.get("name", action.get("value", "")))
            print(index, action["type"], str(label)[:160], file=log)

        result = oblivion_compat.run_scenario(manifest, folder, variables, on_action=started)
    if not result["passed"] or not result["actions_complete"] or result["shutdown_requested"]:
        raise ValueError(f"See {folder / 'scenario.json'} and {trace}")
    return result


def inspect_exterior_map(image):
    """Check the 720p local map opened at the sewer exit on Continue."""
    if image.size != (1280, 720):
        raise ValueError(f"Unexpected exterior map size {image.size}")
    pixels = image.convert("RGB").load()
    # The old terrain-only rendering passed a parchment and arrow check.
    # Look for brown outlines around the exit, excluding the player arrow
    # and door icon. The outer paper should be largely unexplored.
    outlines = outside = 0
    for y in range(235, 515):
        for x in range(180, 761):
            d2 = (x - 471) ** 2 + (y - 375) ** 2
            if d2 < 30 ** 2:
                continue
            r, g, b = pixels[x, y]
            if r - g > 10 and g - b > 5 and max(abs(g - pixels[x - 2, y][1]), abs(g - pixels[x, y - 2][1])) > 20:
                if d2 < 122 ** 2:
                    outlines += 1
                elif d2 > 175 ** 2:
                    outside += 1
    if outlines < 500 or outside > 500:
        raise ValueError(f"Unexpected sewer map outlines near the exit ({outlines}) or beyond it ({outside})")
    return {"outlines": outlines, "outside": outside}


def inspect_waypoint(image, expected):
    """Check the blue compass flag at the Shift-click position on the local map."""
    if image.size != (1280, 720):
        raise ValueError(f"Unexpected waypoint map size {image.size}")
    pixels = image.convert("RGB").load()
    blue = 0
    for y in range(291, 342):
        for x in range(511, 550):
            r, g, b = pixels[x, y]
            if b > max(r, g) + 35:
                blue += 1
    if (expected and blue < 50) or (not expected and blue > 10):
        raise ValueError(f"Unexpected blue waypoint coverage ({blue} pixels, expected flag={expected})")
    return blue


def inspect_map_selection(image, *, local):
    """Require both the selected icon and the paper and ink of its adjacent name."""
    if image.size != (1280, 720):
        raise ValueError(f"Unexpected map selection size {image.size}")
    x, y = (471, 375) if local else (413, 369)
    text = x - 73 if local else x + 17
    pixels = image.convert("RGB").load()
    # Before the icon was drawn over the paper, the centered 20x20
    # regions had just 61 and 105 dark pixels respectively.
    icon = sum(pixels[i, j][1] < 121 for i in range(x - 10, x + 10) for j in range(y - 10, y + 10))
    paper = ink = 0
    for i in range(text, text + 55):
        for j in range(y - 10, y + 10):
            r, g, b = pixels[i, j]
            paper += g > 222 and b > 200
            ink += g < 115 and r > g
    if icon < (175 if local else 135) or paper < 150 or ink < 120:
        raise ValueError(f"Missing map icon or label at {(x, y)} ({icon=}, {paper=}, {ink=})")
    return {"icon": icon, "paper": paper, "ink": ink}


def run_continue(out: Path, source: Path, identity: dict, observer: Path, variables):
    from PIL import Image

    name = identity["player"]["name"]
    saved = out / "user/saves/exterior/Quicksave.omwsave"
    saved.parent.mkdir(parents=True)
    shutil.copyfile(source, saved)
    folder = out / "continue"
    manifest = out / "continue.json"
    data = build_continue(name)
    if "library_path" in variables:
        data["environment"]["LD_LIBRARY_PATH"] = variables["library_path"]
    sewer_regression.write(manifest, data)
    result = play(manifest, folder, {**variables, "profile_dir": str(out), "observer": str(observer)})
    events = native_run(folder)
    loads = [e for e in events if e["event"] == "load-complete"]
    if len(loads) != 1 or loads[0]["save_sha256"] != identity["sha256"]:
        raise ValueError("Continue did not reload the exterior quicksave exactly once")
    live = folder / loads[0]["live"]
    if digest(live) != loads[0]["live_sha256"]:
        raise ValueError("Continue receipt does not match the native snapshot")
    differences = sewer_audit.compare_entry(load_save(source), json.loads(live.read_text()))
    restored = load_save(saved)
    receipt = sewer_audit.check_saved_receipt(folder, events, saved, restored)
    after = exterior_identity(restored)
    if any(identity[key] != value for key, value in after.items()):
        raise ValueError("Player identity, appearance, exterior cell or quest history changed on Continue")
    with Image.open(folder / "map.png") as image:
        local_map = inspect_exterior_map(image)
    for frame in ("map", "marked", "unmarked"):
        with Image.open(folder / f"{frame}.png") as image:
            local_map[f"{frame}_blue"] = inspect_waypoint(image, frame == "marked")
    selections = {}
    for frame in ("door", "destination"):
        with Image.open(folder / f"{frame}.png") as image:
            selections[frame] = inspect_map_selection(image, local=frame == "door")
    # The pointer and keyboard must ask the same question. When dismissed,
    # the pointer's label may disappear but the viewport must stay put.
    for first, second in (("travel", "resumed-travel"), ("travel", "travel-key"),
                          ("destination", "declined"), ("destination", "cancelled")):
        delta = oblivion_compat._frame_difference(folder / f"{first}.png", folder / f"{second}.png",
                                                 [90, 238, 819, 500])
        if delta > 8:
            raise ValueError(f"Unexpected difference between {first} and {second} ({delta:.1f})")
    return {"actions": len(result["actions"]), "sha256": receipt["save_sha256"], **after,
            "load_adjustments": differences, "local_map": local_map, "map_labels": selections}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--data", type=Path, default=os.environ.get("OBLIVION_DATA", DEFAULT_DATA))
    parser.add_argument("--openmw", type=Path, default=SOURCE / "build/openmw")
    parser.add_argument("--resources", type=Path, default=SOURCE / "build/resources")
    parser.add_argument("--library-path")
    parser.add_argument("--with-sound", action="store_true",
                        help="Exercise the title soundtrack, voiced dialogue and lip animation with null audio output")
    parser.add_argument("--prepare-only", action="store_true", help="Assemble and validate inputs without launching")
    args = parser.parse_args()
    out = args.output.resolve()
    args.openmw = args.openmw.resolve()
    args.data = args.data.resolve()
    args.resources = args.resources.resolve()
    master = args.data / "Oblivion.esm"
    if not args.prepare_only:
        for path in (args.openmw, args.resources, master):
            if not path.exists():
                parser.error(f"Missing {path}")
    out.mkdir(parents=True, exist_ok=False)
    manifest = build_course(args, out)
    if args.prepare_only:
        print(manifest)
        return 0
    variables = {"source": str(SOURCE), "openmw": str(args.openmw), "resources": str(args.resources),
                 "oblivion_data": str(args.data), "data": str(args.data)}
    if args.library_path:
        variables["library_path"] = args.library_path
    report = {"passed": False, "executable": digest(args.openmw), "master": digest(master),
              "manifest": digest(manifest), "with_sound": args.with_sound}
    try:
        folder = out / "course"
        print(f"Playing from New. See {manifest.parent / 'course-actions.txt'}", flush=True)
        play(manifest, folder, variables)
        path, report["new"] = verify_exit(folder)
        print("Continuing the exterior save from a fresh title", flush=True)
        report["continue"] = run_continue(out, path, report["new"], folder / "test-data", variables)
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        sewer_regression.write(out / "verification.json", report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
