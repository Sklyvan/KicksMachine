#!/usr/bin/env python3
"""Generates the engine test corpus: tests/fixtures/presets/*.json (P1-ENG-005, D-259).

Parameter JSON only (format kicksmachine.preset, schema_version 2): no audio, no library names.
Each file sets the parameters that matter and leaves the rest at the registry defaults, which the
loader fills in. Note that the registry defaults switch the punch and tail layers on, so every
fixture states all six layer switches explicitly.

The fixtures are adversarial on purpose (the corpus is shared by the determinism, block-size and
render-invariant tests, so a clean look-alike of the design would prove nothing): extreme drive,
a DC-producing asymmetric shaper, a 120 dB limiter case, reverbs that outlive the kick, notes that
repitch far beyond the varispeed range, a silent kick that is normalised.

Usage:
    python tests/fixtures/presets/generate_presets.py          # rewrite the files
    python tests/fixtures/presets/generate_presets.py --check  # exit 1 when a file differs

tests/scripts/test_preset_fixtures.py runs the check, so a hand edit of a fixture fails CI.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LAYERS = ("tok", "tick", "punch", "tail", "rumble")


def layers(*on: str, noise: bool = False) -> dict:
    """Layer switches: the named layers on, every other one off (the defaults would leave punch and tail on)."""
    p = {f"{name}.enabled": name in on for name in LAYERS}
    p["noise.enabled"] = noise
    return p


def shaper(
    group: str, route: str, position: int, kind: str, drive: float, **extra
) -> dict:
    p = {
        f"{group}.enabled": True,
        f"{group}.route": route,
        f"{group}.position": position,
        f"{group}.type": kind,
        f"{group}.drive": drive,
    }
    p.update({f"{group}.{k}": v for k, v in extra.items()})
    return p


def bell(n: int, route: str, position: int, freq: float, gain: float, q: float) -> dict:
    k = f"eq{n:02d}"
    return {
        f"{k}.enabled": True,
        f"{k}.type": "bell",
        f"{k}.route": route,
        f"{k}.position": position,
        f"{k}.freq": freq,
        f"{k}.gain": gain,
        f"{k}.q": q,
    }


def effect(key: str, route: str, position: int, **extra) -> dict:
    p = {f"{key}.enabled": True, f"{key}.route": route, f"{key}.position": position}
    p.update({f"{key}.{k}": v for k, v in extra.items()})
    return p


def merge(*parts: dict) -> dict:
    out: dict = {}
    for part in parts:
        out.update(part)
    return out


def build() -> dict[str, tuple[str, dict]]:
    """name -> (description, params). voice.length stays at 0.25 to 0.6 s unless the hold sets the length."""
    f: dict[str, tuple[str, dict]] = {}

    # ---- one layer type each, the other layers off ----
    f["layer_tok_square"] = (
        "Tok layer alone, square wave (hard edges, strong harmonics).",
        merge(
            {"voice.length": 0.3},
            layers("tok"),
            {
                "tok.waveform": "square",
                "tok.keyTrack": 1.0,
                "tok.level": -6.0,
                "tok.pitchStart": 12.0,
                "tok.pitchTime": 40.0,
                "tok.ampHold": 40.0,
                "tok.ampDecay": 150.0,
            },
        ),
    )
    f["layer_tick_saw"] = (
        "Tick layer alone, saw click: 3 ms decay, a 48 semitone drop in 1.5 ms.",
        merge(
            {"voice.length": 0.25},
            layers("tick"),
            {
                "tick.waveform": "saw",
                "tick.keyTrack": 1.0,
                "tick.level": -3.0,
                "tick.pitchStart": 48.0,
                "tick.pitchTime": 1.5,
                "tick.ampDecay": 3.0,
            },
        ),
    )
    f["layer_punch_triangle_repitch"] = (
        "Punch layer alone, triangle, repitched, 60 semitone sweep in 8 ms.",
        merge(
            {"voice.length": 0.3},
            layers("punch"),
            {
                "punch.waveform": "triangle",
                "punch.repitch": True,
                "punch.pitchStart": 60.0,
                "punch.pitchTime": 8.0,
                "punch.pitchTension": 0.9,
                "punch.ampDecay": 200.0,
            },
        ),
    )
    f["layer_tail_sine_beats"] = (
        "Tail layer alone, held for 2 beats: the kick length comes from the hold, not voice.length.",
        merge(
            {"voice.length": 0.25},
            layers("tail"),
            {
                "tail.waveform": "sine",
                "tail.lengthMode": "beats",
                "tail.ampHoldBeats": 2.0,
                "tail.ampDecay": 150.0,
                "tail.ampAttack": 2.0,
            },
        ),
    )
    f["layer_rumble_fixed_c1"] = (
        "Rumble layer alone, fixed note C1 (32.7 Hz), no key tracking: the lowest content of the corpus.",
        merge(
            {"voice.length": 0.5},
            layers("rumble"),
            {
                "rumble.waveform": "sine",
                "rumble.keyTrack": 0.0,
                "rumble.fixedNote": 24,
                "rumble.octave": 0,
                "rumble.level": -6.0,
                "rumble.pitchStart": 0.0,
                "rumble.ampAttack": 20.0,
                "rumble.ampHold": 150.0,
                "rumble.ampDecay": 300.0,
            },
        ),
    )
    f["layer_noise_seeded"] = (
        "Noise layer alone, seed 65535, 20 Hz to 20 kHz: the only random source of the engine.",
        merge(
            {"voice.length": 0.3},
            layers(noise=True),
            {
                "noise.seed": 65535,
                "noise.lowCut": 20.0,
                "noise.highCut": 20000.0,
                "noise.level": -3.0,
                "noise.ampHold": 20.0,
                "noise.ampDecay": 250.0,
            },
        ),
    )

    # ---- layer sums and silence ----
    f["all_layers_default"] = (
        "Every layer on at its registry defaults.",
        merge(
            {"voice.length": 0.4},
            layers("tok", "tick", "punch", "tail", "rumble", noise=True),
        ),
    )
    f["silent_layers_off"] = (
        "Every layer off: a silent kick (no division by zero, no DC, no noise from nothing).",
        merge({"voice.length": 0.25}, layers()),
    )
    f["normalise_silent"] = (
        "Every layer off with out.normalise on: the loudness meter reads silence.",
        merge(
            {"voice.length": 0.25, "out.normalise": True, "out.targetLufs": -8.0},
            layers(),
        ),
    )
    f["normalise_boost"] = (
        "A quiet kick normalised up to -8 LUFS: the limiter works hard.",
        merge(
            {"voice.length": 0.3, "out.normalise": True, "out.targetLufs": -8.0},
            layers("punch"),
            {"punch.level": -36.0},
        ),
    )

    # ---- heavy drive ----
    f["heavy_drive_chain"] = (
        "Shaper groups on tok, punch, tail and bus (tanh +36, overdrive +24, wavefolder, hard +48) and a +36 dB bus clipper.",
        merge(
            {"voice.length": 0.3, "busClip.drive": 36.0},
            layers("tok", "punch", "tail"),
            shaper("shpA", "tok", 0, "tanh", 36.0),
            shaper("shpB", "punch", 0, "overdrive", 24.0),
            shaper("shpC", "tail", 0, "wavefolder", 18.0),
            shaper("shpD", "bus", 0, "hard", 48.0),
        ),
    )
    f["asym_diode_dc"] = (
        "Biased diode shaper at +30 dB on the punch layer, summed into a +12 dB hard clip on the bus and the bus clipper: an asymmetric stage that makes DC (BLOCKERS P3-DSP-027). The two meet only through the sum: the layout rule refuses a diode then a hard clip in one segment.",
        merge(
            {"voice.length": 0.4},
            layers("tok", "punch"),
            shaper("shpA", "punch", 0, "diode", 30.0, bias=0.7),
            shaper("shpB", "bus", 0, "hard", 12.0),
        ),
    )

    # ---- long tails ----
    f["reverb_fdn_long"] = (
        "Reverb A (FDN) on the bus, decay 10 s, 80 percent wet, 0.5 s kick: the tail outlives voice.length.",
        merge(
            {"voice.length": 0.5},
            layers("punch", "tail"),
            effect("revA", "bus", 7, type="fdn", decay=10.0, mix=0.8),
        ),
    )
    f["reverb_plate_wet"] = (
        "Reverb B (plate) on the tok layer, 100 percent wet, decay 8 s, tok alone.",
        merge(
            {"voice.length": 0.3},
            layers("tok"),
            effect("revB", "tok", 0, type="plate", decay=8.0, mix=1.0),
        ),
    )

    # ---- time structure ----
    f["retrig_hits_repitch"] = (
        "Eight punch retrigger hits a 32nd of a beat apart, every layer key tracked and repitched (far beyond the varispeed range at low notes).",
        merge(
            {"voice.length": 0.4},
            layers("tok", "tick", "punch", "tail", "rumble"),
            {
                "tok.repitch": True,
                "tick.repitch": True,
                "punch.repitch": True,
                "tail.repitch": True,
                "rumble.repitch": True,
                "tok.keyTrack": 1.0,
                "tick.keyTrack": 1.0,
                "punch.keyTrack": 1.0,
                "tail.keyTrack": 1.0,
                "rumble.keyTrack": 1.0,
                "retrig.enabled": True,
                "retrig.count": 8,
                "retrig.offsetBeats": 0.03125,
                "retrig.level": -6.0,
                "retrig.pitch": 5.0,
            },
        ),
    )
    f["decay_short_sine"] = (
        "Sine tok with a 10 ms hold and 100 ms decay in a 0.6 s kick, no tails: it genuinely dies before the end.",
        merge(
            {"voice.length": 0.6},
            layers("tok"),
            {
                "tok.waveform": "sine",
                "tok.keyTrack": 1.0,
                "tok.ampHold": 10.0,
                "tok.ampDecay": 100.0,
            },
        ),
    )
    f["decay_short_clipped"] = (
        "Short tok and punch (at most 120 ms) through a +30 dB tanh and a +30 dB bus clipper in a 0.6 s kick.",
        merge(
            {"voice.length": 0.6, "busClip.drive": 30.0},
            layers("tok", "punch"),
            {
                "tok.waveform": "sine",
                "tok.keyTrack": 1.0,
                "tok.ampHold": 10.0,
                "tok.ampDecay": 100.0,
                "punch.waveform": "saw",
                "punch.ampDecay": 90.0,
            },
            shaper("shpA", "tok", 0, "tanh", 30.0),
        ),
    )

    # ---- extremes ----
    eq = {"voice.length": 0.4, "busClip.enabled": False, "master.gain": 12.0}
    for n in range(1, 13):
        eq.update(bell(n, "bus", 5, 87.31, 30.0, 2.0))
    f["eq_stack_extreme"] = (
        "Twelve +30 dB bells (Q 2) at 87.31 Hz on the bus, bus clipper off, master +12 dB: the 120 dB report cap case.",
        merge(layers("punch", "tail"), eq),
    )
    f["effects_all_on"] = (
        "Flanger, ring modulator, disperser, phaser, resonator and both reverbs on at feedback-heavy settings.",
        merge(
            {"voice.length": 0.4},
            layers("tok", "punch", "tail"),
            effect("flanger", "tail", 3, feedback=0.9, delayMs=6.0, mix=0.7),
            effect("ring", "punch", 3, ratio=3.0, mix=0.6),
            effect("disperser", "tok", 3, stages=64, spread=4.0, mix=1.0),
            effect("phaser", "bus", 2, resonance=0.95, stages=12, mix=0.8),
            effect("resonator", "bus", 4, count=32, decay=2000.0, bright=0.9, mix=0.5),
            effect("revA", "tail", 7, type="fdn", decay=2.0, mix=0.3),
            effect("revB", "bus", 7, type="plate", decay=3.0, mix=0.3),
        ),
    )
    return f


# metadata.style per fixture (P1-PRE-001, D-287): the style ids and families of km::engine::styles(),
# read by scripts/validate_presets.py through tools/config/preset.schema.json. The style is metadata
# only here: every fixture has an explicit empty "macros" list, so the style template is never used and
# the rendered sound does not depend on it.
STYLES = {
    "layer_tok_square": ("raw", "rawstyle"),
    "layer_tick_saw": ("euphoric", "hardstyle"),
    "layer_punch_triangle_repitch": ("midintro", "hardstyle"),
    "layer_tail_sine_beats": ("tonal", "rawstyle"),
    "layer_rumble_fixed_c1": ("zaag", "rawstyle"),
    "layer_noise_seeded": ("industrial", "rawstyle"),
    "all_layers_default": ("raw", "rawstyle"),
    "silent_layers_off": ("gated", "rawstyle"),
    "normalise_silent": ("gated", "rawstyle"),
    "normalise_boost": ("earlyhard", "hardstyle"),
    "heavy_drive_chain": ("gabber", "hardcore"),
    "asym_diode_dc": ("industrial", "rawstyle"),
    "reverb_fdn_long": ("kloenk", "rawstyle"),
    "reverb_plate_wet": ("euphoric", "hardstyle"),
    "retrig_hits_repitch": ("uptempo", "uptempo"),
    "decay_short_sine": ("hardtechno", "adjacent"),
    "decay_short_clipped": ("frenchcore", "hardcore"),
    "eq_stack_extreme": ("zaag", "rawstyle"),
    "effects_all_on": ("color", "rawstyle"),
}


def render(name: str, description: str, params: dict) -> str:
    style, family = STYLES[name]
    doc = {
        "format": "kicksmachine.preset",
        "schema_version": 2,
        "metadata": {
            "name": name,
            "style": style,
            "family": family,
            "verified": False,
            "description": description,
        },
        "macros": [],
        "params": params,
    }
    return json.dumps(doc, indent=2) + "\n"


def main(argv: list[str]) -> int:
    check = "--check" in argv
    fixtures = build()
    bad = 0
    for name, (description, params) in fixtures.items():
        path = HERE / f"{name}.json"
        text = render(name, description, params)
        if check:
            current = (
                path.read_bytes().decode("utf-8").replace("\r\n", "\n")
                if path.exists()
                else None
            )
            if current != text:
                print(f"differs: {path.name}", file=sys.stderr)
                bad += 1
        else:
            path.write_bytes(text.encode("utf-8"))
    if check:
        extra = sorted(p.name for p in HERE.glob("*.json") if p.stem not in fixtures)
        for e in extra:
            print(f"not generated: {e}", file=sys.stderr)
        bad += len(extra)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
