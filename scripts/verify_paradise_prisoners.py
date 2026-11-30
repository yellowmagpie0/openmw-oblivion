"""Check the five Forbidden Grotto prisoners against the authored lava level."""

import argparse
from pathlib import Path

from verify_noon_inscription import form, load_save, require


def verify(path, log):
    state = load_save(path)
    refs = {r["key"]: r for r in state["references"]}
    prisoners = {i["context"]: i for i in state["script_instances"] if i["unit"].startswith(form(0x8979A) + "@")}
    require(set(prisoners) == {form(i) for i in (0x3EAAF, 0x3EAB0, 0x8ADBC, 0x998F0, 0x998F1)},
            "Missing a Forbidden Grotto prisoner")
    trace = log.read_text(errors="replace")
    require("command=isindangerouswater" not in trace, "Unimplemented hazardous water query")
    shader = form(0x852FE)
    for key, script in prisoners.items():
        ref = refs[key]
        require(ref["cell"] == form(0x3AF13), f"{key} is outside the grotto")
        immersed = ref["position"][2] < -512
        require(script["locals"][1]["value"] == int(immersed), f"{key}: wrong inLava state")
        require((f"obscript.shader.duration.{shader}" in ref["custom_state"]) == immersed,
                f"{key}: wrong saved fire shader")
        if immersed:
            require(f"pms reference={key} shader={shader}" in trace, f"{key}: missing fire effect")
            require(f"pickidle actor={key} idle={form(0x97A70)} group=onfire played=true" in trace,
                    f"{key}: missing authored OnFire animation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    verify(args.save, args.log)
    print("Verified dry and submerged prisoner states, fire shader and OnFire playback.")
