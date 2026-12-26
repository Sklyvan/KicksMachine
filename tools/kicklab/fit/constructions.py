"""Starting constructions: which sources, which distortion stages in which order, what is free.

Two facts of the engine shape these (D-560):

* Shapers that follow each other with only bells between them share one oversampling segment, and the
  layout rule (D-254) drops the later ones in silence. An effect between them ends the segment, also
  at mix 0, where it passes the signal bit for bit. ``SPLITTERS`` are used for that.
* At one position the engine runs shapers, then bells, then effects. So stage ``k`` sits at position
  ``k + 1`` with its bell and its splitter, and position 0 is before the first shaper.

Level lanes on the output gains come in after a first search without them (:func:`add_lanes`, D-579);
other lane targets, multiband, transient, formant, vocoder and the reverb's size, mod and damping are not
used: the engine does not render them yet. Notch and band-pass bells, shaper bias and shape sound since
D-644 to D-646 and are not used either; bias makes DC in the live voice.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

from kicklab.fit.space import Param

EFFECTS = ("flanger", "ring", "disperser", "phaser", "resonator", "revA", "revB")
SPLITTERS = ("ring", "flanger", "phaser", "disperser")
SHAPERS = ("shpA", "shpB", "shpC", "shpD")
LAYERS = ("tok", "tick", "punch", "tail", "rumble", "noise")
SHAPER_TYPES = (
    "hard",
    "tanh",
    "cubic",
    "sinefold",
    "overdrive",
    "diode",
    "waveshaper",
    "inflator",
    "halfsine",
    "wavefolder",
    "bitcrusher",
)
WAVEFORMS = ("sine", "triangle", "saw", "square")
NEUTRAL = frozenset(f"macro{i}" for i in range(1, 9))  # macros are not part of a fitted preset

# Suffix of a layer parameter: (low, high, log). Ranges are musical, inside the schema's.
_LAYER = {
    "level": (-40.0, 12.0, False),
    "pitchStart": (0.0, 72.0, False),
    "pitchTime": (2.0, 800.0, True),
    "pitchTension": (-1.0, 1.0, False),
    "ampAttack": (0.0, 100.0, False),
    "ampHold": (0.0, 1200.0, False),
    "ampDecay": (3.0, 3000.0, True),
    "ampTension": (-1.0, 1.0, False),
}
# A crunch beside a sub: its pattern changes a little with every sub cycle. (low, high, start, log)
_DRIFT = {"pitchStart": (0.0, 3.0, 0.3, False), "pitchTime": (50.0, 1500.0, 400.0, True)}
_EQ = {"freq": (30.0, 20000.0, True), "gain": (-24.0, 24.0, False), "q": (0.3, 12.0, True)}
# Effect parameters: (low, high, start, log)
_FX = {
    "flanger": {"k": (0.25, 16, 2, True), "feedback": (0, 0.9, 0.3, False), "mix": (0, 1, 0.3, False)},
    "phaser": {"freq": (60, 4000, 500, True), "resonance": (0, 0.9, 0.3, False), "mix": (0, 1, 0.4, False)},
    "ring": {"ratio": (0.125, 16, 2, True), "mix": (0, 1, 0.1, False)},
    "disperser": {"freq": (40, 3000, 200, True), "spread": (0.2, 8, 1, True), "mix": (0, 1, 0.6, False)},
    "resonator": {"decay": (10, 1500, 120, True), "bright": (0, 1, 0.5, False), "mix": (0, 1, 0.2, False)},
    "revA": {"decay": (0.1, 4, 0.5, True), "mix": (0, 1, 0.25, False)},
}


@dataclass
class Construction:
    """Fixed structure plus the parameters the search moves."""

    name: str
    fixed: dict[str, object]
    params: list[Param]
    lane_targets: tuple[str, ...] = ()  # shapers whose output gain gets a lane, the crunch's last one first
    octave: int = 0  # the lowest octave of the tail that the search tries
    ordered: tuple[tuple[str, ...], ...] = ()  # keys whose values are sorted: the times of a lane
    key_tracks: tuple[float, ...] = ()  # tried for the punch; all sound the same at the fitted note
    warm: bool = False  # starts from a finished preset: searched in small steps, see search.WARM_STAGES
    pinned: bool = False  # goes to the finals wherever the race puts it

    def values(self, moved: dict[str, float]) -> dict[str, object]:
        """All parameter values: fixed, then start values, then the moved ones."""
        out = {**self.fixed, **{p.key: moved.get(p.key, p.start) for p in self.params}}
        for keys in self.ordered:
            out.update(zip(keys, sorted(out[k] for k in keys), strict=True))
        return out


class _Builder:
    def __init__(self, name: str, seconds: float) -> None:
        self.name = name
        self.seconds = min(max(seconds, 0.05), 2.5)
        self.fixed: dict[str, object] = {f"{layer}.enabled": False for layer in LAYERS}
        self.fixed.update({"vel.timbreDepth": 0.0, "busClip.enabled": True})
        self.params: list[Param] = []
        self._shapers = list(SHAPERS)
        self._splitters = list(SPLITTERS)
        self._eq = 0
        self.free("tune.cents", -100, 100, 0, "body")
        self.free("voice.length", 0.25, 2.8, max(0.25, self.seconds), "body", log=True)

    def free(self, key: str, lo: float, hi: float, start: float, group: str, log: bool = False) -> None:
        self.params.append(Param(key, float(lo), float(hi), float(start), group, log))

    def layer(
        self, name: str, waveform: str, group: str = "body", drift: bool = False, **start: float
    ) -> None:
        """An oscillator layer; one with ``drift`` only moves slowly against the sub (D-561)."""
        self.fixed.update({f"{name}.enabled": True, f"{name}.waveform": waveform, f"{name}.lengthMode": "ms"})
        for suffix, (lo, hi, log) in _LAYER.items():
            if drift and suffix in _DRIFT:
                lo, hi, first, log = _DRIFT[suffix]
                self.free(f"{name}.{suffix}", lo, hi, first, group, log)
                continue
            if name == "tok" and suffix == "ampHold":
                hi = 40.0  # a click
            self.free(f"{name}.{suffix}", lo, hi, min(hi, max(lo, start[suffix])), group, log)
        if drift:
            self.free(f"{name}.fine", -40, 40, 0, group)
        self.free(f"{name}.startPhase", 0, 1, start.get("startPhase", 0.0), group)

    def bell(
        self, route: str, position: int, freq: float, gain: float, q: float = 1.0, kind: str = "bell"
    ) -> None:
        self._eq += 1
        key = f"eq{self._eq:02d}"
        self.fixed.update(
            {
                f"{key}.enabled": True,
                f"{key}.type": kind,
                f"{key}.route": route,
                f"{key}.position": position,
            }
        )
        self.free(f"{key}.freq", *_EQ["freq"][:2], freq, "dist", log=True)
        if kind not in ("lowCut", "highCut"):
            self.free(f"{key}.gain", *_EQ["gain"][:2], gain, "dist")
        self.free(f"{key}.q", *_EQ["q"][:2], q, "dist", log=True)

    def effect(self, name: str, route: str, position: int, silent: bool = False) -> None:
        self.fixed.update({f"{name}.enabled": True, f"{name}.route": route, f"{name}.position": position})
        if name in self._splitters:
            self._splitters.remove(name)
        if silent:
            self.fixed[f"{name}.mix"] = 0.0
            return
        if name == "disperser":
            self.fixed["disperser.stages"] = 16
        for suffix, (lo, hi, start, log) in _FX[name].items():
            self.free(f"{name}.{suffix}", lo, hi, start, "dist", log)

    def chain(
        self, route: str, types: list[str], drives: list[float], effects: dict[int, str] | None = None
    ) -> None:
        """A bell, then per stage a shaper, a bell and an effect (or a silent splitter)."""
        effects = effects or {}
        self.bell(route, 0, 450, 6)
        for k, (kind, drive) in enumerate(zip(types, drives, strict=True)):
            group = self._shapers.pop(0)
            self.fixed.update(
                {
                    f"{group}.enabled": True,
                    f"{group}.route": route,
                    f"{group}.position": k + 1,
                    f"{group}.type": kind,
                    f"{group}.mix": 1.0,
                }
            )
            self.free(f"{group}.drive", 0, 40, drive, "dist")
            last = k == len(types) - 1
            if k in effects:
                self.effect(effects[k], route, k + 1)
            elif not last:
                self.effect(self._splitters[0], route, k + 1, silent=True)
            if not last:
                self.bell(route, k + 1, 900 if k else 250, 3)

    def finish(self, bus: tuple[float, ...] = (60, 180, 500, 1500, 4000)) -> Construction:
        """The shared end: bells on the ``bus``, bus clipper, a click and a noise layer."""
        for freq in bus:
            self.bell("bus", 5, freq, 0)
        self.bell("bus", 6, 30, 0, 0.7, "lowCut")
        self.bell("bus", 6, 18000, 0, 0.7, "highCut")
        self.free("busClip.drive", 0, 24, 3, "dist")
        self.layer(
            "tok",
            "sine",
            "click",
            level=-14,
            pitchStart=48,
            pitchTime=8,
            pitchTension=0,
            ampAttack=0,
            ampHold=0,
            ampDecay=12,
            ampTension=0,
        )
        self.fixed.update({"noise.enabled": True, "noise.lengthMode": "ms"})
        self.free("noise.level", -60, 6, -26, "click")
        self.free("noise.ampAttack", 0, 30, 0, "click")
        self.free("noise.ampHold", 0, 600, 0, "click")
        self.free("noise.ampDecay", 1, 2000, 15, "click", log=True)
        self.free("noise.lowCut", 20, 8000, 1500, "click", log=True)
        self.free("noise.highCut", 1000, 20000, 14000, "click", log=True)
        return Construction(self.name, self.fixed, self.params)


def _tail(b: _Builder, waveform: str, attack: float = 0.0, drift: bool = False) -> None:
    ms = 1000 * b.seconds
    b.layer(
        "tail",
        waveform,
        drift=drift,
        level=0,
        pitchStart=30,
        pitchTime=70,
        pitchTension=0,
        ampAttack=attack,
        ampHold=min(1200, 0.5 * ms),
        ampDecay=max(20, 0.6 * ms),
        ampTension=0,
    )


def _punch(b: _Builder) -> None:
    b.layer(
        "punch",
        "sine",
        level=0,
        pitchStart=40,
        pitchTime=50,
        pitchTension=0,
        ampAttack=0,
        ampHold=20,
        ampDecay=120,
        ampTension=0,
    )


def shift_octave(c: Construction, octave: int) -> Construction:
    """The construction with every layer that follows the key moved by whole octaves (Uptempo: -1)."""
    keys = [f"{x}.octave" for x in ("punch", "tail", "rumble")]
    keys += ["tick.octave"] if c.fixed.get("tick.keyTrack") else []
    fixed = {**c.fixed, **{k: int(c.fixed.get(k, 0)) + octave for k in keys}}
    return replace(c, fixed=fixed, octave=c.octave + octave)


KEY_TRACKS = (1.0, 0.75, 0.5, 0.25, 0.0)  # the first wins a tie


def track_punch(c: Construction, note: int) -> Construction:
    """The construction with the key tracking of its punch open, turning around the fitted ``note``.

    A start preset whose punch does not follow the key in full keeps its own setting.
    """
    if not c.fixed.get("punch.enabled") or c.fixed.get("punch.keyTrack", 1.0) != 1.0:
        return c
    fixed = {**c.fixed, "punch.keyTrack": 1.0, "punch.fixedNote": note}
    return replace(c, fixed=fixed, key_tracks=KEY_TRACKS)


# The whole 36 dB range of an output gain, -24 to 12 dB. The gain itself starts at 0 dB, where the lane
# reaches 24 dB down; the search may raise it, up to the full 36 dB (D-589).
LANE_DEPTH = -1.0


def add_lanes(c: Construction, schema: dict[str, dict], seconds: float) -> Construction:
    """The construction with a five-point lane on each of its ``lane_targets``, all without effect at first.

    The lane covers the kick from its start to just before its end. Its first and last point are fixed in
    time, the others are sorted. Value 0 leaves the level as it is, 1 lowers it by ``LANE_DEPTH``, down to
    the lowest gain. The gain is free too, from 0 dB up: it adds to how far the lane can fall.
    """
    fixed, params, ordered = dict(c.fixed), list(c.params), []
    for n, shaper in enumerate(c.lane_targets, 1):
        lane = f"lane{n}"
        fixed.update(
            {
                f"{lane}.enabled": True,
                f"{lane}.target": schema[f"{shaper}.outGain"]["id"],
                f"{lane}.depth": LANE_DEPTH,
                f"{lane}.syncMode": "seconds",
                f"{lane}.lengthMs": round(min(2000.0, 950 * seconds), 1),
                f"{lane}.points": 5,
                f"{lane}.p1.time": 0.0,
                f"{lane}.p5.time": 1.0,
            }
        )
        params += [
            Param(f"{lane}.p{k}.time", 0.0, 1.0, t, "lane") for k, t in ((2, 0.15), (3, 0.3), (4, 0.6))
        ]
        params += [Param(f"{shaper}.outGain", 0.0, 12.0, 0.0, "lane")]
        params += [Param(f"{lane}.p{k}.value", 0.0, 1.0, 0.0, "lane") for k in range(1, 6)]
        params += [Param(f"{lane}.p{k}.tension", -1.0, 1.0, 0.0, "lane") for k in range(1, 5)]
        ordered.append(tuple(f"{lane}.p{k}.time" for k in (2, 3, 4)))
    return replace(c, fixed=fixed, params=params, ordered=(*c.ordered, *ordered))


def build_all(seconds: float = 0.4) -> list[Construction]:
    """Every starting construction, for a kick of about ``seconds``."""
    out = []

    def single(
        name: str, wave: str, types: list[str], drives: list[float], fx: dict[int, str] | None = None
    ) -> None:
        b = _Builder(name, seconds)
        _tail(b, wave)
        b.chain("tail", types, drives, fx)
        out.append(b.finish())

    single("sine_1", "sine", ["tanh"], [12])
    single("sine_2", "sine", ["overdrive", "hard"], [10, 8])
    single("sine_3", "sine", ["tanh", "tanh", "hard"], [10, 8, 8])
    single("triangle_2", "triangle", ["tanh", "hard"], [10, 8])
    single("saw_2", "saw", ["tanh", "hard"], [8, 8])
    single("square_2", "square", ["tanh", "hard"], [6, 8])
    single("fold_2", "sine", ["wavefolder", "tanh"], [8, 8])
    single("diode_2", "sine", ["diode", "tanh"], [10, 8])
    single("reverb_2", "sine", ["tanh", "hard"], [8, 10], {0: "revA"})
    single("phaser_3", "sine", ["tanh", "tanh", "hard"], [10, 8, 6], {0: "phaser"})
    single("flanger_3", "sine", ["tanh", "tanh", "hard"], [10, 8, 6], {0: "flanger"})
    single("disperser_3", "sine", ["tanh", "tanh", "hard"], [10, 8, 6], {0: "disperser"})
    single("resonator_2", "sine", ["tanh", "tanh"], [10, 8], {0: "resonator"})

    for name, wave, tail_types, bus_types in (
        ("layers_bus", "sine", ["tanh"], ["tanh", "hard"]),
        ("layers_saw", "saw", ["tanh"], ["tanh", "hard"]),
    ):
        b = _Builder(name, seconds)
        _punch(b)
        _tail(b, wave, attack=20, drift=True)
        b.chain("tail", tail_types, [8])
        b.chain("bus", bus_types, [6, 6])
        out.append(b.finish())

    # The build measured in private zaag references (D-559): a steady sub, a short dense punch and a
    # crunch that comes in after it, all of it hard into the bus clipper. On two references the best
    # crunch was a saw through two hard shapers, with a second one an octave up that drifts by itself.
    flat = {"pitchTension": 0, "ampTension": 0}
    ms = 1000 * min(max(seconds, 0.05), 2.5)
    sub = {"pitchStart": 4, "pitchTime": 20, "ampAttack": 0, "ampHold": ms, "ampDecay": 100}
    punch = {"pitchStart": 14, "pitchTime": 40, "ampAttack": 0, "ampHold": 60, "ampDecay": 30}
    crunch = {"pitchStart": 0, "pitchTime": 40, "ampAttack": 100, "ampHold": ms, "ampDecay": 100}
    for name, wave in (
        ("zaag_saw", "saw"),
        ("zaag_square", "square"),
    ):
        b = _Builder(name, seconds)
        b.layer("rumble", "sine", level=0, **sub, **flat)
        b.layer("punch", wave, level=0, **punch, **flat)
        b.layer("tail", wave, drift=True, level=0, **crunch, **flat)
        b.bell("punch", 0, 110, 0, 0.7, "lowCut")
        b.bell("tail", 0, 110, 0, 0.7, "lowCut")
        b.chain("punch", ["hard"], [14])
        b.chain("tail", ["hard", "hard"], [10, 10])
        b.bell("tail", 2, 700, 5)
        b.bell("tail", 2, 2500, 5)
        b.bell("punch", 1, 700, 5)
        zaag = b.finish()
        zaag.params = [replace(p, start=12.0) if p.key == "busClip.drive" else p for p in zaag.params]
        zaag.lane_targets = ("shpC", "shpA")
        out.append(zaag)

    # The build of Zaag 02 and 03: a low cut, three bells and a shelf after the punch's clipper and between
    # the two of the crunch, so only the sub is left when all three lanes are down (D-620).
    b = _Builder("zaag_two_crunches", seconds)
    b.layer("rumble", "sine", level=0, **sub, **flat)
    b.layer("punch", "square", level=0, **punch, **flat)
    b.layer("tail", "saw", drift=True, level=0, **crunch, **flat)
    b.layer("tick", "saw", drift=True, level=-6, **crunch, **flat)
    b.fixed.update({"tick.octave": 1, "tick.keyTrack": 1.0})  # a tick stays on one note by default
    b.chain("punch", ["hard"], [16])
    b.chain("tail", ["hard", "hard"], [36, 20])
    b.chain("tick", ["hard"], [20])
    for route, low, bells in (("punch", 300, (500, 1000, 2500)), ("tail", 600, (1000, 4000))):
        b.bell(route, 1, low, 0, 0.7, "lowCut")
        for freq in bells:
            b.bell(route, 1, freq, 3)
        b.bell(route, 1, 5000, 3, 0.7, "highShelf")
    b.bell("tail", 2, 700, 0)
    b.bell("tick", 1, 100, 0, 0.7, "lowCut")
    b.bell("tick", 1, 2000, 4)
    zaag = b.finish(bus=(240, 2000))
    zaag.params = [replace(p, start=14.0) if p.key == "busClip.drive" else p for p in zaag.params]
    zaag.lane_targets = ("shpC", "shpD", "shpA")
    zaag.pinned = True
    out.append(zaag)

    b = _Builder("layers_split", seconds)
    _punch(b)
    _tail(b, "sine", attack=20, drift=True)
    b.chain("punch", ["overdrive"], [10])
    b.chain("tail", ["tanh", "tanh", "hard"], [10, 8, 8])
    out.append(b.finish())
    return out


HEADROOM_TO = 11.0  # dB, where the output gain of a shaper with a lane starts


def add_headroom(c: Construction, schema: dict[str, dict]) -> Construction:
    """The construction with room below its lanes, where equalisers are free for it (D-620).

    An output gain ends at -24 dB, so a layer whose gain is near 0 dB cannot fall further than that. The gain
    is raised, and a shelf from 20 Hz up behind the shaper takes the same off again: the sound stays, and the
    lane can fall by as much more.
    """
    fixed, params = dict(c.fixed), {p.key: p for p in c.params}
    shapers = {schema[f"{s}.outGain"]["id"]: s for s in SHAPERS}
    unused = [f"eq{i:02d}" for i in range(1, 21) if not fixed.get(f"eq{i:02d}.enabled")]
    for lane in (f"lane{n}" for n in range(1, 9)):
        shaper = shapers.pop(fixed.get(f"{lane}.target"), None) if f"{lane}.depth" in params else None
        gain = params.get(f"{shaper}.outGain")
        if gain is None or not unused or gain.start >= HEADROOM_TO:
            continue
        added, eq = min(HEADROOM_TO - gain.start, 24.0), unused.pop(0)
        params[gain.key] = replace(gain, start=gain.start + added)
        fixed.update({f"{eq}.enabled": True, f"{eq}.type": "highShelf", f"{eq}.freq": 20.0, f"{eq}.q": 0.7})
        fixed.update({f"{eq}.{k}": fixed[f"{shaper}.{k}"] for k in ("route", "position")})
        fixed.pop(f"{eq}.gain", None)
        params[f"{eq}.gain"] = Param(f"{eq}.gain", -24.0, 24.0, -added, "level")
    return replace(c, fixed=fixed, params=list(params.values()))


def _range(lo: float, hi: float, value: float) -> tuple[float, float]:
    return min(lo, value), max(hi, value)


def from_preset(preset: dict, schema: dict[str, dict], name: str = "start_preset") -> Construction:
    """The structure of an existing preset, with the numbers of its enabled blocks set free.

    Also its output gains and level lanes. Ranges are widened to hold the preset's own values.
    """
    values = {key: spec["default"] for key, spec in schema.items()}
    if not isinstance(preset, dict) or not isinstance(preset.get("params"), dict):
        raise ValueError("the start preset has no parameters")
    values.update({k: v for k, v in preset["params"].items() if k in schema})
    values.update({k: 0.0 for k in NEUTRAL})
    params: list[Param] = []

    def free(key: str, lo: float, hi: float, group: str, log: bool = False) -> None:
        value = float(values[key])
        lo, hi = _range(lo, hi, value)
        params.append(Param(key, lo, hi, value, group, log and lo > 0))

    free("tune.cents", -100, 100, "body")
    free("voice.length", 0.25, 2.8, "body", log=True)
    for layer in LAYERS:
        if not values[f"{layer}.enabled"]:
            continue
        group = "body" if layer in ("punch", "tail", "rumble") else "click"
        for suffix, (lo, hi, log) in _LAYER.items():
            if f"{layer}.{suffix}" in schema and not (
                suffix == "ampHold" and values[f"{layer}.lengthMode"] != "ms"
            ):
                free(f"{layer}.{suffix}", lo, hi, "level" if suffix == "level" else group, log)
        if values.get(f"{layer}.lengthMode") == "beats":
            free(f"{layer}.ampHoldBeats", 0, 4, group)
        for suffix, lo, hi in (("startPhase", 0, 1), ("fine", -100, 100)):
            if f"{layer}.{suffix}" in schema:
                free(f"{layer}.{suffix}", lo, hi, group)
    if values["noise.enabled"]:
        free("noise.lowCut", 20, 8000, "click", log=True)
        free("noise.highCut", 1000, 20000, "click", log=True)
    for shaper in SHAPERS:
        if values[f"{shaper}.enabled"]:
            free(f"{shaper}.drive", 0, 40, "dist")
            free(f"{shaper}.outGain", -24, 12, "level")
    for i in range(1, 21):
        if values[f"eq{i:02d}.enabled"]:
            for suffix, (lo, hi, log) in _EQ.items():
                if suffix == "gain" and values[f"eq{i:02d}.type"] in ("lowCut", "highCut"):
                    continue
                free(f"eq{i:02d}.{suffix}", lo, hi, "dist", log)
    for effect, specs in _FX.items():
        if values[f"{effect}.enabled"]:
            for suffix, (lo, hi, _, log) in specs.items():
                free(f"{effect}.{suffix}", lo, hi, "dist", log)
    if values["busClip.enabled"]:
        free("busClip.drive", 0, 24, "dist")
    ordered = []
    levels = {schema[f"{x}.level"]["id"] for x in LAYERS if values[f"{x}.enabled"]}
    levels |= {schema[f"{s}.outGain"]["id"] for s in SHAPERS if values[f"{s}.enabled"]}
    for lane in (f"lane{n}" for n in range(1, 9)):
        if not values[f"{lane}.enabled"] or values[f"{lane}.target"] not in levels:
            continue
        depth, points = float(values[f"{lane}.depth"]), int(values[f"{lane}.points"])
        free(f"{lane}.depth", *((-1, 0) if depth < 0 else (0, 1)), "level")
        if values[f"{lane}.syncMode"] == "seconds":
            free(f"{lane}.lengthMs", 50, 2000, "level", log=True)
        else:
            free(f"{lane}.lengthBeats", 0.05, 4, "level", log=True)
        for k in range(1, points + 1):
            free(f"{lane}.p{k}.value", 0, 1, "level")
            if k < points:
                free(f"{lane}.p{k}.tension", -1, 1, "level")
        for k in range(2, points):
            # As the engine reads them: a point never comes before the one in front of it.
            values[f"{lane}.p{k}.time"] = max(values[f"{lane}.p{j}.time"] for j in range(1, k + 1))
            free(f"{lane}.p{k}.time", 0, 1, "level")
        ordered.append(tuple(f"{lane}.p{k}.time" for k in range(2, points)))
    moved = {p.key for p in params}
    fixed = {k: v for k, v in values.items() if k not in moved}
    return Construction(
        name,
        fixed,
        params,
        octave=min(0, int(values["tail.octave"])),
        ordered=tuple(ordered),
        warm=True,
        pinned=True,
    )
