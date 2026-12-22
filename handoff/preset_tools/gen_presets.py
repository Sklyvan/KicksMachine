"""Scratch generator for the six milestone presets (partial JSON; canonicalised by presettool).

usage: gen_presets.py OUT_DIR designs.py [README.md]

Descriptions and README rows are templates filled from the design's own parameters, then checked
against them (waveform and shaper words must name something enabled in the preset).
"""
import json
import re
import sys
from pathlib import Path

OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
README = Path(sys.argv[3]) if len(sys.argv) > 3 else None

LAYERS = ["tok", "tick", "punch", "tail", "rumble", "noise"]
ROWS = []

NUM = ["no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven",
       "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty"]
SHAPER_NOUN = {"hard": "hard clipper", "tanh": "tanh saturator", "overdrive": "overdrive", "cubic": "cubic soft clipper",
               "diode": "diode shaper", "sinefold": "sine folder"}
WAVES = ("sine", "triangle", "saw", "square")


def base(length):
    p = {
        "voice.length": length,
        "out.normalise": False,
        "busClip.enabled": True,
        "monoBelow.enabled": True,
    }
    for l in LAYERS:
        p[f"{l}.enabled"] = False
    return p


def layer(p, name, **kw):
    p[f"{name}.enabled"] = True
    for k, v in kw.items():
        p[f"{name}.{k}"] = v


def bell(p, idx, route, pos, type_, freq, gain=0.0, q=0.707):
    k = "eq%02d" % idx
    p[f"{k}.enabled"] = True
    p[f"{k}.route"] = route
    p[f"{k}.position"] = pos
    p[f"{k}.type"] = type_
    p[f"{k}.freq"] = freq
    p[f"{k}.gain"] = gain
    p[f"{k}.q"] = q


def shaper(p, g, route, pos, type_, drive, out=0.0, mix=1.0):
    k = "shp" + g
    p[f"{k}.enabled"] = True
    p[f"{k}.route"] = route
    p[f"{k}.position"] = pos
    p[f"{k}.type"] = type_
    p[f"{k}.drive"] = drive
    p[f"{k}.outGain"] = out
    p[f"{k}.mix"] = mix
    p[f"{k}.passes"] = 1


def macros(p, defs):
    """defs: [(name, knob, [(param, from, to)])]. The knob sets every mapped parameter."""
    out = []
    for i, (name, knob, targets) in enumerate(defs):
        p[f"macro{i + 1}"] = knob
        ts = []
        for param, a, b in targets:
            ts.append({"param": param, "from": a, "to": b, "curve": 0.0})
            p[param] = round(a + (b - a) * knob, 4)
        out.append({"name": name, "targets": ts})
    return out


def _eqs(p):
    return sorted({k[:4] for k in p if re.match(r"eq\d\d\.enabled$", k) and p[k]})


def _fmt(v):
    return ("%g" % v) if isinstance(v, float) else str(v)


def fill(text, p):
    """{wave:L} waveform of layer L; {shp:G} noun of shaper group G's type; {bells:R:POS} number of
    enabled peaking bells on route R at position POS (as a word); {hz:eqNN} {db:eqNN} a bell's
    frequency and gain; {p:key} any parameter value. A capital first letter capitalises the result."""

    def sub(m):
        r = sub1(m.group(1).lower(), m.group(2))
        return r[:1].upper() + r[1:] if m.group(1)[:1].isupper() else r

    def sub1(kind, arg):
        if kind == "wave":
            assert p[f"{arg}.enabled"], arg
            return p[f"{arg}.waveform"]
        if kind == "shp":
            k = "shp" + arg
            assert p[f"{k}.enabled"], k
            return SHAPER_NOUN[p[f"{k}.type"]]
        if kind == "bells":
            route, pos = arg.split(":")
            n = sum(1 for e in _eqs(p) if p[f"{e}.route"] == route and p[f"{e}.position"] == int(pos)
                    and p[f"{e}.type"] == "bell")
            return NUM[n]
        if kind == "hz":
            return _fmt(p[f"{arg}.freq"])
        if kind == "db":
            return _fmt(p[f"{arg}.gain"])
        if kind == "p":
            return _fmt(p[arg])
        raise KeyError(kind)

    return re.sub(r"\{(\w+):([\w:.]+)\}", sub, text)


def check_words(text, p, where):
    """Every waveform or shaper word in the text must name something enabled in the preset."""
    waves = {p[f"{l}.waveform"] for l in LAYERS if p.get(f"{l}.enabled") and f"{l}.waveform" in p}
    types = {p[f"shp{g}.type"] for g in "ABCD" if p.get(f"shp{g}.enabled")}
    low = text.lower().replace("towards a square", "")  # a shape, not a waveform
    for w in WAVES:
        if re.search(r"\b%s\b" % w, low) and w not in waves:
            raise SystemExit(f"{where}: says '{w}' but the waveforms are {sorted(waves)}")
    for t, words in {"hard": ["hard clipper"], "tanh": ["tanh"], "overdrive": ["overdrive", "overdriven"],
                     "diode": ["diode"], "cubic": ["cubic"]}.items():
        if any(re.search(r"\b%s\b" % x, low) for x in words) and t not in types:
            raise SystemExit(f"{where}: says '{words[0]}' but the shaper types are {sorted(types)}")


def write(name, style, family, bpm, description, tags, params, macro_defs, play_at=None, construction=None):
    m = macros(params, macro_defs)
    desc = fill(description, params)
    check_words(desc, params, f"{style} description")
    doc = {
        "format": "kicksmachine.preset",
        "schema_version": 2,
        "metadata": {
            "name": name,
            "style": style,
            "family": family,
            "verified": False,
            "author": "KicksMachine",
            "description": desc,
            "tags": tags,
        },
        "macros": m,
        "params": params,
    }
    (OUT / f"{style}_01.json").write_text(json.dumps(doc, indent=2) + "\n")
    if construction:
        row = fill(construction, params)
        check_words(row, params, f"{style} README row")
        ROWS.append(f"| `{style}_01.json` | {name.split(' ')[0]}, {_fmt(bpm)} BPM | {play_at} | {row} |")


exec(Path(sys.argv[2]).read_text())

if README and ROWS:
    lines = README.read_text(encoding="utf-8").split("\n")
    start = next(i for i, l in enumerate(lines) if l.startswith("|---|"))
    end = start + 1
    while end < len(lines) and lines[end].startswith("| `"):
        end += 1
    lines[start + 1:end] = ROWS
    README.write_text("\n".join(lines), encoding="utf-8", newline="\n")
