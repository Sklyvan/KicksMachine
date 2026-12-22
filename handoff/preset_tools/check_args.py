"""Scratch: effective argument of every shaper group and of the bus clipper, at the saved state and
with every macro at either end of its travel (one at a time, then all together). Gate: every
argument at most 16 (+24 dB) and describeGraph 0 issues, 0 warnings in every state.

Shaper groups: the graph's level walk (describeGraph bounds, as the engine judges them): judged
input max(1, layer gain x bounds of the blocks before it) times the group's drive. Every corner of
the macro cube is walked (cheap).
Bus clipper: measured, as the review did: live render with the bus clipper off, its peak (the bus
input) times busClip.drive, over the notes of the play range.

usage: check_args.py PRESETTOOL RENDER_CLI preset.json ...   (toolchain on PATH)
"""
import itertools
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import soundfile as sf

LIMIT = 16.0
BPM = {"euphoric": 150, "raw": 160, "zaag": 160, "gabber": 175, "frenchcore": 200, "uptempo": 200}
NOTES = {"uptempo": ["38", "41", "42", "44", "46"]}
DEFAULT_NOTES = ["29", "30", "32", "34", "36"]
LAYERS = ["tok", "tick", "punch", "tail", "rumble", "noise"]
TMP = Path(tempfile.gettempdir()) / "km_check_args"
TMP.mkdir(exist_ok=True)


def at_state(doc, knobs):
    d = json.loads(json.dumps(doc))
    p = d["params"]
    for i, k in enumerate(knobs):
        if k is None:
            continue
        p[f"macro{i + 1}"] = k
        for t in d["macros"][i]["targets"]:
            p[t["param"]] = t["from"] + (t["to"] - t["from"]) * k
    return d


def db(x):
    return 10.0 ** (float(x) / 20.0)


def shaper_args(tool, d, tag):
    f = TMP / f"{tag}.json"
    f.write_text(json.dumps(d))
    out = subprocess.run([tool, str(f)], capture_output=True, text=True).stdout
    m = re.search(r"issues=(\d+) warnings=(\d+)", out)
    issues, warnings = int(m.group(1)), int(m.group(2))
    p = d["params"]
    args = {}
    for line in out.splitlines():
        lm = re.match(r"\s+(\w+):(.*)$", line)
        if not lm or lm.group(1) not in LAYERS:
            continue
        lay = lm.group(1)
        level = db(p[f"{lay}.level"])
        for kind, idx, bound in re.findall(r"([a-z]+)(\d+)\(([-\d.e+]+)", lm.group(2)):
            if kind == "shp":
                g = "ABCD"[int(idx) - 1]
                judged = max(1.0, level)
                args[f"shp{g}"] = judged * db(p[f"shp{g}.drive"])
                mix = p[f"shp{g}.mix"]
                level = db(p[f"shp{g}.outGain"]) * (mix + (1.0 - mix) * judged)
            else:
                level *= float(bound)
    return issues, warnings, args


def bus_arg(cli, d, tag, style):
    d = json.loads(json.dumps(d))
    drive = d["params"]["busClip.drive"]
    d["params"]["busClip.enabled"] = False
    f = TMP / f"{tag}_bus.json"
    f.write_text(json.dumps(d))
    worst, wnote = 0.0, None
    for note in NOTES.get(style, DEFAULT_NOTES):
        o = TMP / f"{tag}_{note}.wav"
        subprocess.run([cli, "--preset", str(f), "--note", note, "--bpm", str(BPM[style]), "--quality", "live",
                        "--out", str(o)], check=True, capture_output=True)
        x, _ = sf.read(o, dtype="float32", always_2d=True)
        pk = float(np.max(np.abs(x)))
        if pk > worst:
            worst, wnote = pk, note
    return worst * db(drive), worst, drive, wnote


def main():
    tool, cli = str(Path(sys.argv[1]).resolve()), str(Path(sys.argv[2]).resolve())
    ok_all = True
    for path in sys.argv[3:]:
        doc = json.loads(Path(path).read_text())
        style = doc["metadata"]["style"]
        n = len(doc["macros"])
        names = [m["name"] for m in doc["macros"]]
        saved = [None] * n
        # Gate states: saved, then each macro alone at either end of its travel.
        gate = [("saved", saved)]
        for i in range(n):
            for k in (0.0, 1.0):
                s = [None] * n
                s[i] = k
                gate.append((f"{names[i]}={k:g}", s))
        rows, bad, worst = [], [], {}
        for label, knobs in gate:
            d = at_state(doc, knobs)
            iss, warn, args = shaper_args(tool, d, f"{style}_g")
            if iss or warn:
                bad.append(f"{label}: issues {iss} warnings {warn}")
            a, pk, drv, note = bus_arg(cli, d, f"{style}_b", style)
            args = dict(args)
            args["bus"] = a
            rows.append((label, args, pk, drv, note))
            for g, v in args.items():
                if v > worst.get(g, (-1.0, ""))[0]:
                    worst[g] = (v, label)
        # Information only: every macro at once (graph: every corner of the cube; bus: all 0, all 1).
        corner_worst, corner_warn = {}, 0
        for c in itertools.product([0.0, 1.0], repeat=n):
            iss, warn, args = shaper_args(tool, at_state(doc, list(c)), f"{style}_g")
            corner_warn += 1 if (iss or warn) else 0
            for g, v in args.items():
                corner_worst[g] = max(corner_worst.get(g, 0.0), v)
        all1 = bus_arg(cli, at_state(doc, [1.0] * n), f"{style}_b", style)[0]
        all0 = bus_arg(cli, at_state(doc, [0.0] * n), f"{style}_b", style)[0]
        ok = not bad and all(v <= LIMIT for v, _ in worst.values())
        ok_all &= ok
        print(f"=== {style} {'OK' if ok else 'FAIL'}   (limit {LIMIT:g})")
        groups = sorted(worst)
        print("  %-14s " % "state" + " ".join("%8s" % g for g in groups) + "   bus peak x drive (note)")
        for label, args, pk, drv, note in rows:
            print("  %-14s " % label + " ".join("%8.2f%s" % (args.get(g, float("nan")), "!" if args.get(g, 0) > LIMIT else " ")
                                              for g in groups) + f"  {pk:.3f} x {drv:+.2f} dB ({note})")
        print("  %-14s " % "worst" + " ".join("%8.2f " % worst[g][0] for g in groups))
        print(f"  info: every macro at once: shaper worst " +
              ", ".join(f"{g} {v:.2f}" for g, v in sorted(corner_worst.items())) +
              f"; graph warnings in {corner_warn} of {2 ** n} corners; bus all=1 {all1:.2f}, all=0 {all0:.2f}")
        for b in bad:
            print("  GRAPH", b)
    print("ALL OK" if ok_all else "SOME FAIL")
    return 0 if ok_all else 1


if __name__ == "__main__":
    sys.exit(main())
