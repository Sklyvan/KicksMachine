"""P1-ENG-005 (D-259): the committed engine corpus is generated, valid and adversarial.

tests/fixtures/presets/*.json are written by tests/fixtures/presets/generate_presets.py. This test
runs the generator in check mode (a hand edit fails), validates every key, type, range and choice
against the frozen parameter schema (tests/golden/param_schema_v2.json, read only), and pins the
properties the engine tests rely on. Parameter JSON only: no audio, no paths, no em dash.
"""

from __future__ import annotations

import importlib.util
import json
import re
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
FIXTURES = REPO / "tests" / "fixtures" / "presets"
SCHEMA = json.loads(
    (REPO / "tests" / "golden" / "param_schema_v2.json").read_text(encoding="utf-8")
)
SPECS = {p["key"]: p for p in SCHEMA["params"]}
EXPECTED_COUNT = 19  # the contract lists 19 names (its prose says 18, a miscount)
ENUMS = {  # choice names of the parameters the fixtures use (registry order)
    "waveform": ["sine", "triangle", "saw", "square", "wavetable", "slice"],
    "lengthMode": ["ms", "beats"],
    "route": ["tok", "tick", "punch", "tail", "rumble", "noise", "bus"],
    "type_shaper": [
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
    ],
    "type_eq": [
        "bell",
        "lowCut",
        "highCut",
        "lowShelf",
        "highShelf",
        "notch",
        "bandPass",
    ],
    "type_rev": ["fdn", "plate"],
    "polarity": ["positive", "negative"],
}


def _generator():
    spec = importlib.util.spec_from_file_location(
        "generate_presets", FIXTURES / "generate_presets.py"
    )
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def _files():
    return sorted(FIXTURES.glob("*.json"))


def _load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def test_the_generator_reproduces_every_committed_file():
    gen = _generator()
    assert gen.main(["--check"]) == 0


def test_fixture_count_and_names():
    names = [p.stem for p in _files()]
    assert len(names) == EXPECTED_COUNT
    for required in [
        "layer_tok_square",
        "layer_tick_saw",
        "layer_punch_triangle_repitch",
        "layer_tail_sine_beats",
        "layer_rumble_fixed_c1",
        "layer_noise_seeded",
        "all_layers_default",
        "silent_layers_off",
        "normalise_silent",
        "normalise_boost",
        "heavy_drive_chain",
        "asym_diode_dc",
        "reverb_fdn_long",
        "reverb_plate_wet",
        "retrig_hits_repitch",
        "decay_short_sine",
        "decay_short_clipped",
        "eq_stack_extreme",
        "effects_all_on",
    ]:
        assert required in names


@pytest.mark.parametrize("path", _files(), ids=lambda p: p.stem)
def test_fixture_is_valid_parameter_json(path):
    doc = _load(path)
    assert doc["format"] == "kicksmachine.preset"
    assert doc["schema_version"] == SCHEMA["schema_version"]
    assert doc["metadata"]["name"] == path.stem
    assert doc["macros"] == []
    assert set(doc) <= {"format", "schema_version", "metadata", "macros", "params"}
    for key, value in doc["params"].items():
        spec = SPECS.get(key)
        assert spec is not None, f"unknown parameter {key}"
        if spec["type"] == "bool":
            assert isinstance(value, bool), key
        elif spec["type"] == "choice":
            assert isinstance(value, str), key
            group = key.split(".")[-1]
            if group == "type":
                prefix = key.split(".")[0]
                group = (
                    "type_shaper"
                    if prefix.startswith("shp")
                    else "type_eq"
                    if prefix.startswith("eq")
                    else "type_rev"
                )
            assert value in ENUMS[group], (key, value)
        else:
            assert isinstance(value, (int, float)) and not isinstance(value, bool), key
            assert spec["min"] <= value <= spec["max"], (key, value)
            if spec["type"] == "int":
                assert float(value) == int(value), key


@pytest.mark.parametrize("path", _files(), ids=lambda p: p.stem)
def test_fixture_states_every_layer_switch_and_a_legal_length(path):
    params = _load(path)["params"]
    # The registry default turns punch and tail on: a fixture that forgot them would not be "one layer only".
    for layer in ("tok", "tick", "punch", "tail", "rumble", "noise"):
        assert f"{layer}.enabled" in params, layer
    assert 0.25 <= params["voice.length"] <= 0.6


def test_corpus_is_adversarial_not_a_clean_copy_of_the_design():
    docs = {p.stem: _load(p)["params"] for p in _files()}
    assert (
        docs["silent_layers_off"]["tok.enabled"] is False
        and docs["silent_layers_off"]["punch.enabled"] is False
    )
    assert docs["normalise_silent"]["out.normalise"] is True
    assert docs["layer_noise_seeded"]["noise.seed"] == 65535
    assert (
        docs["layer_rumble_fixed_c1"]["rumble.fixedNote"] == 24
        and docs["layer_rumble_fixed_c1"]["rumble.keyTrack"] == 0
    )
    assert (
        docs["layer_tail_sine_beats"]["tail.lengthMode"] == "beats"
        and docs["layer_tail_sine_beats"]["tail.ampHoldBeats"] == 2
    )
    assert (
        docs["retrig_hits_repitch"]["retrig.count"] == 8
        and docs["retrig_hits_repitch"]["retrig.offsetBeats"] == 0.03125
    )
    assert (
        docs["reverb_fdn_long"]["revA.decay"] == 10
        and docs["reverb_fdn_long"]["revA.mix"] == 0.8
    )
    assert (
        docs["reverb_plate_wet"]["revB.mix"] == 1.0
        and docs["reverb_plate_wet"]["revB.decay"] == 8
    )
    eq = docs["eq_stack_extreme"]
    assert [eq[f"eq{n:02d}.gain"] for n in range(1, 13)] == [30.0] * 12
    assert eq["busClip.enabled"] is False and eq["master.gain"] == 12.0
    heavy = docs["heavy_drive_chain"]
    assert (
        heavy["shpA.drive"] == 36
        and heavy["shpB.drive"] == 24
        and heavy["shpD.drive"] == 48
        and heavy["busClip.drive"] == 36
    )
    assert (
        docs["asym_diode_dc"]["shpA.type"] == "diode"
        and docs["asym_diode_dc"]["shpA.bias"] != 0
    )
    for name in ("decay_short_sine", "decay_short_clipped"):
        assert (
            docs[name]["voice.length"] == 0.6
            and docs[name]["tok.ampDecay"] + docs[name]["tok.ampHold"] <= 120
        )
    for fx in ("flanger", "ring", "disperser", "phaser", "resonator", "revA", "revB"):
        assert docs["effects_all_on"][f"{fx}.enabled"] is True


def test_fixtures_hold_no_audio_paths_or_em_dash():
    audio = re.compile(
        r"\.(wav|flac|aif|aiff|mp3|ogg)\b|[A-Za-z]:\\|/Users/|/home/", re.IGNORECASE
    )
    for path in _files() + [FIXTURES / "generate_presets.py"]:
        text = path.read_text(encoding="utf-8")
        assert "\u2014" not in text, path.name
        assert not audio.search(text), path.name
