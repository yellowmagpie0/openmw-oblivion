#!/usr/bin/env python3
"""Compare runtime UI audit logs with the installed Oblivion menu inventory.

Give one or more process logs (or directories containing .log files). The
report retains the source and line of the first visible layout per canvas.
It checks rendering coverage, not interaction or visual fidelity.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
DATA = Path.home() / ".local/share/Steam/steamapps/common/Oblivion/Data"
CHECK = re.compile(rb"TES4 UI text check: menu=(\w+) labels=(\d+) images=(\d+) canvas=([1-9]\d*x[1-9]\d*)\b")
ISSUE = re.compile(rb"TES4 UI (?:text overflow|text overlap|missing image): .*")


def inventory(document: bytes) -> set[str]:
    # The master contains several roots and engine-specific XML expressions.
    active = re.sub(rb"<!--.*?-->", b"", document, flags=re.S)
    names = {name.decode("ascii").lower() for name in
             re.findall(rb'<menu\s+name\s*=\s*"([^"]+)"', active, flags=re.I)}
    if not names:
        raise ValueError("The installed menu inventory is empty")
    # The aiming reticle is an independently rendered rect in the master.
    if re.search(rb'<rect\s+name\s*=\s*"HUDReticle"', active, re.I):
        names.add("hudreticle")
    return names


def read_master(data: Path, bsatool: Path) -> bytes:
    with tempfile.TemporaryDirectory() as temp:
        subprocess.run([bsatool, "extract", data / "Oblivion - Misc.bsa",
                        r"menus\master_menu_file.txt", temp], check=True, stdout=subprocess.DEVNULL)
        return (Path(temp) / "master_menu_file.txt").read_bytes()


def scan(log: Path) -> dict:
    layouts = {}
    problems = []
    digest = hashlib.sha256()
    with log.open("rb") as stream:
        for number, line in enumerate(stream, 1):
            digest.update(line)
            if b"TES4 UI " not in line:
                continue
            if issue := ISSUE.search(line):
                problems.append({"line": number, "message": issue[0].decode(errors="replace").strip()})
            if match := CHECK.search(line):
                menu, labels, images, canvas = match.groups()
                if int(labels) or int(images):
                    layouts.setdefault(canvas.decode(), {}).setdefault(
                        menu.decode().lower(), {"line": number, "labels": int(labels), "images": int(images)})
    return {"sha256": digest.hexdigest(), "layouts": layouts, "problems": problems}


def coverage(master: bytes, inputs: list[Path], canvases: list[str]) -> dict:
    names = inventory(master)
    paths = set()
    for path in inputs:
        files = path.rglob("*.log") if path.is_dir() else [path]
        paths.update(file.resolve(strict=True) for file in files if not file.is_dir())
    runs = {}
    seen = {}
    issues = 0
    for log in sorted(paths):
        result = scan(log)
        if not result["layouts"] and not result["problems"]:
            continue
        runs[str(log)] = result
        issues += len(result["problems"])
        for canvas, entries in result["layouts"].items():
            seen.setdefault(canvas, set()).update(entries)
    combined = set().union(*seen.values())
    missing = {"all": sorted(names - combined)}
    for canvas in canvases:
        missing[canvas] = sorted(names - seen.get(canvas, set()))
    return {
        "master_sha256": hashlib.sha256(master).hexdigest(),
        "inventory": sorted(names),
        "observed": len(names & combined),
        "by_canvas": {key: len(names & values) for key, values in sorted(seen.items())},
        "additional": sorted(combined - names),
        "missing": missing,
        "diagnostics": issues,
        "passed": not issues and not any(missing.values()),
        "logs": runs,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    parser.add_argument("--data", type=Path, default=DATA)
    parser.add_argument("--bsatool", type=Path, default=ROOT / "build/bsatool")
    parser.add_argument("--canvas", action="append", default=[], metavar="WIDTHxHEIGHT",
                        help="Require the entire inventory on this logical canvas. Repeat for more sizes.")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if any(not re.fullmatch(r"[1-9]\d*x[1-9]\d*", size) for size in args.canvas):
        parser.error("Expected a positive canvas size such as 1280x720")
    report = coverage(read_master(args.data, args.bsatool), args.logs, args.canvas)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("x") as stream:
        json.dump(report, stream, indent=2, sort_keys=True)
        stream.write("\n")
    print(f"{report['observed']}/{len(report['inventory'])} visible layouts, "
          f"{report['diagnostics']} diagnostics in {len(report['logs'])} logs")
    for key, missing in report["missing"].items():
        if missing:
            print(key, "missing", ", ".join(missing))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
