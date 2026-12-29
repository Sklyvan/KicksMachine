"""Listening experiment (P5-PRE-002, D-705): rolls that change several things clearly at once.

Not the product: no engine code, nothing bundled. The options below are set by hand, not fitted.

    python experiments/wide_rolls/roll.py OUT_DIR [SEED ...]
"""

import copy
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STARTS = {  # start preset: (note, BPM) it was accepted on; gabber_01: as it was heard
    "zaag_02": (32, 150),
    "zaag_03": (29, 150),
    "uptempo_04": (29, 200),
    "uptempo_09": (30, 180),
    "gabber_01": (30, 175),
}
MASK = (1 << 64) - 1

# Punch: start in semitones, fall in ms, hold in ms, decay in ms.
PUNCHES = {
    "knock": (16, 70, 12, 45),
    "classic": (36, 200, 30, 80),
    "laser": (56, 480, 90, 90),
    "thud": (8, 40, 80, 60),
}
# Level lanes: (share of the kick, dB below the layer's level). A lane
# holds five points; "pulse" needs two lanes, which add up.
RHYTHMS = {
    "hollow": ((0, 2), (0.16, 24), (0.34, 24), (0.45, 0), (1, 1)),
    "early": ((0, 0), (0.35, 0), (0.55, 10), (0.8, 18), (1, 24)),
    "swell": ((0, 22), (0.2, 20), (0.5, 9), (0.8, 0), (1, 0)),
    "two": ((0, 0), (0.24, 24), (0.48, 24), (0.54, 0), (1, 16)),
    "pulse": ((0, 0), (0.17, 14), (0.25, 0), (0.42, 14), (0.5, 0)),
    "steady": ((0, 6), (0.1, 0), (1, 0)),
}
PULSE_REST = ((0, 0), (0.5, 0), (0.67, 14), (0.75, 0), (1, 14))
CLIPS = {"hard": 0, "tanh": 0, "sinefold": -14, "wavefolder": -14}  # type: drive, dB


class Draws:
    """SplitMix64 started from the seed and the name of the draw, so a new draw moves no other."""

    def __init__(self, start: str, seed: int) -> None:
        self.start = start
        self.seed = seed
        self.log: dict[str, object] = {}

    def pick(self, name: str, options: list):
        h = 0xCBF29CE484222325
        for c in f"{self.start}/{name}".encode():
            h = ((h ^ c) * 0x100000001B3) & MASK
        z = (h + self.seed * 0x9E3779B97F4A7C15 + 0x9E3779B97F4A7C15) & MASK
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK
        got = options[((z ^ (z >> 31)) >> 32) * len(options) >> 32]
        self.log[name] = got
        return got


class Kick:
    def __init__(self, start: str, schema: dict) -> None:
        self.doc = copy.deepcopy(json.loads((ROOT / f"plugin/presets/{start}.json").read_text("utf-8")))
        self.v = self.doc["params"]
        self.spec = schema

    def set(self, key: str, x) -> None:
        """A parameter; where a macro moves it, the macro's ends move along and its position stays."""
        if isinstance(x, (int, float)) and not isinstance(x, bool):
            lo, hi = self.spec[key]["min"], self.spec[key]["max"]
            x = min(max(x, lo), hi)
            for i, m in enumerate(self.doc["macros"]):
                for t in m["targets"]:
                    if t["param"] == key:
                        d = x - self.v[key]
                        t["from"], t["to"] = (round(min(max(t[e] + d, lo), hi), 6) for e in ("from", "to"))
                        x = t["from"] + (t["to"] - t["from"]) * self.v[f"macro{i + 1}"]
            x = round(x, 6)
        self.v[key] = x

    def lane(self, i: int, target: int, key: str, rhythm: str) -> None:
        """Level lane i with a rhythm over the whole kick."""
        span = self.spec[key]["max"] - self.spec[key]["min"]
        depth = self.v[f"lane{i}.depth"] if self.v[f"lane{i}.enabled"] else -1
        points = PULSE_REST if rhythm == "rest" else RHYTHMS[rhythm]
        self.v.update(
            {
                f"lane{i}.enabled": True,
                f"lane{i}.target": target,
                f"lane{i}.depth": depth,
            }
        )
        self.v.update({f"lane{i}.syncMode": "seconds", f"lane{i}.points": len(points)})
        self.v[f"lane{i}.lengthMs"] = round(self.v["voice.length"] * 1000 - 20, 1)
        for p, (time, db) in enumerate(points, 1):
            self.v[f"lane{i}.p{p}.time"] = time
            self.v[f"lane{i}.p{p}.value"] = round(min(db / (span * -depth), 1), 4)
            self.v[f"lane{i}.p{p}.tension"] = 0
        if rhythm == "pulse":
            self.lane(i + 4, target, key, "rest")

    def move_bells(self, route: str, factor: float) -> None:
        """The colour of one layer: its bells move together."""
        for i in range(1, 21):
            e = f"eq{i:02d}"
            if self.v[f"{e}.enabled"] and self.v[f"{e}.route"] == route and self.v[f"{e}.type"] == "bell":
                self.set(f"{e}.freq", self.v[f"{e}.freq"] * factor)


def layered(k: Kick, d: Draws) -> None:
    """Zaag 02 and 03 and the Uptempo kicks: saw crunch (tail), second crunch (tok), sub, punch."""
    v = k.v
    length = d.pick("length", [0.25, 0.3, 0.35, 0.4])
    cut = (length - v["voice.length"]) * 1000
    v["voice.length"] = length
    for layer in ("tail", "tok", "rumble"):
        k.set(f"{layer}.ampHold", v[f"{layer}.ampHold"] + cut)
    start, fall, hold, decay = PUNCHES[d.pick("punch", list(PUNCHES))]
    for key, x in (
        ("pitchStart", start),
        ("pitchTime", fall),
        ("ampHold", hold),
        ("ampDecay", decay),
    ):
        k.set(f"punch.{key}", x)
    k.set("shpB.outGain", d.pick("punch level", [-14, -4, 6]))
    k.lane(3, 2058, "shpB.outGain", "steady")
    clip = d.pick("crunch clip", list(CLIPS))
    v["shpC.type"] = clip
    k.set("shpC.drive", v["shpC.drive"] + CLIPS[clip])
    k.set("shpA.drive", v["shpA.drive"] + d.pick("first drive", [0, -10, -20]))
    k.lane(1, 2108, "shpC.outGain", d.pick("crunch rhythm", list(RHYTHMS)))
    k.move_bells("tail", d.pick("crunch colour", [0.55, 0.75, 1.35, 1.8]))
    v["tok.enabled"] = d.pick("second crunch", [True, False])
    if v["tok.enabled"]:
        k.lane(2, 2158, "shpD.outGain", d.pick("second rhythm", list(RHYTHMS)))
        k.move_bells("tok", d.pick("second colour", [0.6, 1, 1.7]))
    else:
        v["lane2.enabled"] = False


def gabber(k: Kick, d: Draws) -> None:
    v = k.v
    k.set("tail.pitchStart", d.pick("drop", [14, 26, 44, 56]))
    k.set("tail.pitchTime", d.pick("fall", [70, 150, 220, 300]))
    hold, decay = d.pick("length", [(220, 120), (330, 60), (300, 260)])
    k.set("tail.ampHold", hold)
    k.set("tail.ampDecay", decay)
    v["voice.length"] = round((hold + decay) / 1000 + 0.05, 3)
    v["shpA.type"] = clip = d.pick("clip", ["overdrive", "hard", "tanh"])
    k.set("shpA.drive", d.pick("drive", [10, 18, 28]) + CLIPS.get(clip, 0) / 2)
    k.set("eq01.freq", d.pick("low pass", [350, 900, 2500, 7000]))
    rhythm = d.pick("rhythm", ["none", "none", "early", "two", "pulse"])
    if rhythm != "none":
        k.lane(1, 2008, "shpA.outGain", rhythm)
    if d.pick("click", [True, False]):
        v.update(
            {
                "tok.enabled": True,
                "tok.waveform": "triangle",
                "tok.pitchStart": 36,
                "tok.pitchTime": 12,
            }
        )
        v.update({"tok.ampHold": 4, "tok.ampDecay": 14, "tok.level": 0})


def roll(start: str, seed: int, schema: dict) -> tuple[dict, dict]:
    k, d = Kick(start, schema), Draws(start, seed)
    (gabber if start == "gabber_01" else layered)(k, d)
    k.doc["metadata"]["name"] = f"{k.doc['metadata']['name']} wide roll {seed}"
    k.doc["metadata"]["description"] = "Listening experiment, not a shipped preset."
    return k.doc, d.log


def read_schema(cli: str, tmp: Path) -> dict:
    import subprocess

    subprocess.run([cli, "--param-schema", str(tmp)], check=True, capture_output=True)
    return {p["key"]: p for p in json.loads(tmp.read_text("utf-8"))["params"]}


if __name__ == "__main__":
    import tempfile

    sys.path.insert(0, str(ROOT / "tools"))
    from kicklab.fit.engine import find_render_cli

    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as t:
        schema = read_schema(str(find_render_cli()), Path(t) / "schema.json")
    for name in STARTS:
        for seed in [int(s) for s in sys.argv[2:]] or [1, 2, 3, 4]:
            doc, log = roll(name, seed, schema)
            (out / f"{name}_roll_{seed}.json").write_text(
                json.dumps(doc, indent=2) + "\n", "utf-8", newline="\n"
            )
            print(name, seed, log)
