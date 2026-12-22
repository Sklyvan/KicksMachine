"""P2-ANA-014, D-360: which pitch model the warp uses, read from the chosen mode.

The warp keeps one fitted formula (``"fit"``) and switches to the measured frame-wise track
(``"track"``) only where the signal shows that the formula is wrong. Three things are asserted:

* a sweep the formula describes keeps the formula: clean, with a second tone layered on it, with
  a noise floor at -40 and -30 dBFS, with a loud noise burst in the tail, and a steady tone at any
  level;
* a sweep the formula gets wrong by more than the pYIN tolerance switches to the track, which
  is then within that tolerance;
* the rejected variant of D-360, "track always", cannot pass: on every "keeps the formula"
  fixture a track exists, so forcing the choice flips the mode.

All at 48 kHz, the rate the analysis runs at, but one corner case at 44.1 kHz. Not covered: an
inharmonic second tone can still tip the choice in a few percent of draws (``docs/BLOCKERS.md``).
Synthetic fixtures only; no library audio.
"""

from __future__ import annotations

import warnings
from functools import cache

import numpy as np
import pytest

from kicklab.features import pitch as pt
from kicklab.tests import test_acc_pitch_shapes as shapes
from kicklab.tests.synth import KickSpec
from kicklab.tests.test_acc_pitch import TOL_PYIN, _cents, _onset_signal
from kicklab.tests.test_acc_pitch_families import FAMILIES, LIVE_MS, _sweep

warnings.filterwarnings("ignore", category=RuntimeWarning)

SR = 48000
WAVES = ("sine", "tanh")
LAYER_HZ = 173.0  # not a harmonic of the 55 Hz tail
LAYER_DB = -20.0  # below the kick's own peak level
FORMULA_RIGHT = [
    (name, wave, layered)
    for name in ("stretched_tau20", "stretched_tau40_curv2")
    for wave in WAVES
    for layered in (False, True)
]
FORMULA_WRONG = [
    (name, wave)
    for name in ("log_100ms", "log_150ms", "linear_hz_150ms", "two_exponentials")
    for wave in WAVES
]


def _signal(name: str, wave: str, layered: bool = False) -> np.ndarray:
    x = _sweep(FAMILIES[name], wave, SR)
    if layered:
        t = np.arange(len(x)) / SR
        level = 0.8 * 10 ** (LAYER_DB / 20)
        x = x + level * np.sin(2 * np.pi * LAYER_HZ * t) * np.clip(t / 0.001, 0, 1) * (t < 0.45)
    return x


@cache
def _warp(name: str, wave: str, layered: bool = False) -> pt.Warp:
    """The warp as the analysis builds it (cached: tests that force the choice do not use this)."""
    x = _signal(name, wave, layered)
    return pt.estimate_warp(x, SR, int(len(x) / SR * 1000 / pt.HOP_MS))


def _forced_warp(
    name: str, wave: str, layered: bool, track: bool, monkeypatch: pytest.MonkeyPatch
) -> pt.Warp:
    monkeypatch.setattr(pt, "_track_is_better", lambda *args: track)
    x = _signal(name, wave, layered)
    return pt.estimate_warp(x, SR, int(len(x) / SR * 1000 / pt.HOP_MS))


def _worst_cents(warp: pt.Warp, name: str) -> float:
    t = np.arange(LIVE_MS[0], LIVE_MS[1], pt.HOP_MS)
    return float(np.abs(_cents(warp.model(t), FAMILIES[name].curve(t / 1000.0))).max())


@pytest.mark.parametrize(("name", "wave", "layered"), FORMULA_RIGHT)
def test_a_formula_that_is_right_is_kept(name: str, wave: str, layered: bool) -> None:
    warp = _warp(name, wave, layered)
    assert warp.mode == "fit"
    assert _worst_cents(warp, name) < TOL_PYIN


@pytest.mark.parametrize(("name", "wave", "layered"), FORMULA_RIGHT)
def test_track_always_would_change_the_mode_of_every_kept_formula(
    name: str, wave: str, layered: bool, monkeypatch: pytest.MonkeyPatch
) -> None:
    """Guard: there is a track to reject, so the test above fails for a "track always" build."""
    assert _forced_warp(name, wave, layered, True, monkeypatch).mode == "track"


@pytest.mark.parametrize(("name", "wave"), FORMULA_WRONG)
def test_a_formula_that_is_measurably_wrong_gives_way_to_the_track(
    name: str, wave: str, monkeypatch: pytest.MonkeyPatch
) -> None:
    chosen = _warp(name, wave)
    formula = _forced_warp(name, wave, False, False, monkeypatch)
    assert formula.mode == "fit" and _worst_cents(formula, name) > TOL_PYIN  # it is wrong
    assert chosen.mode == "track"
    assert _worst_cents(chosen, name) < TOL_PYIN


@pytest.mark.parametrize(("name", "mode"), [("stretched_tau20", "fit"), ("log_150ms", "track")])
def test_pitch_warp_mode_reports_the_chosen_model(name: str, mode: str) -> None:
    x = _signal(name, "sine")
    result = pt.track_pitch(x, SR, 0, len(x), 5.0, 120.0, use_pesto=False)
    assert result.features["pitch_warp_mode"] == pt.WARP_MODES[mode]


@pytest.mark.parametrize("samples", [0, 1, 100])
def test_too_little_signal_gives_the_flat_warp(samples: int) -> None:
    assert pt.estimate_warp(np.zeros(samples), SR, 1).mode == "flat"


# --------------------------------------------------------------------------- noise and steady tones

NOISE_DB = (-40.0, -30.0)  # RMS, full scale; the kicks peak at 0.8


def _noisy(x: np.ndarray, db: float, seed: int) -> np.ndarray:
    return x + 10 ** (db / 20) * np.random.default_rng(seed).standard_normal(len(x))


def _mode(x: np.ndarray, sr: int = SR) -> str:
    return pt.estimate_warp(x, sr, int(len(x) / sr * 1000 / pt.HOP_MS)).mode


@pytest.mark.parametrize("seed", range(5))
@pytest.mark.parametrize("db", NOISE_DB)
@pytest.mark.parametrize("tau", [20.0, 30.0, 60.0])
def test_noise_does_not_replace_the_formula_on_the_acceptance_fixture(
    tau: float, db: float, seed: int
) -> None:
    x = _onset_signal(KickSpec(wave="sine", f_start=300.0, f_end=55.0, tau_ms=tau))[0]
    assert _mode(_noisy(x, db, seed)) == "fit"


@pytest.mark.parametrize("seed", range(3))
@pytest.mark.parametrize("db", NOISE_DB)
@pytest.mark.parametrize("wave", WAVES)
@pytest.mark.parametrize("name", ["stretched_tau20", "stretched_tau40_curv2"])
def test_noise_does_not_replace_the_formula_on_the_stretched_families(
    name: str, wave: str, db: float, seed: int
) -> None:
    assert _mode(_noisy(_signal(name, wave), db, seed)) == "fit"


def _envelope(t: np.ndarray) -> np.ndarray:
    return np.clip(t / 0.001, 0, 1) * np.where(t < 0.45, 1.0, 10 ** (-60 * (t - 0.45) / 0.15 / 20))


@pytest.mark.parametrize("enveloped", [False, True])
@pytest.mark.parametrize("f0", [45.0, 55.0, 70.0])
def test_a_steady_tone_keeps_the_formula(f0: float, enveloped: bool) -> None:
    """The first frames of a steady tone read up to 16 cents off the formula that is exactly right."""
    t = np.arange(int(0.6 * SR)) / SR
    x = 0.8 * np.sin(2 * np.pi * f0 * t)
    assert _mode(x * _envelope(t) if enveloped else x) == "fit"


@pytest.mark.parametrize("scale", [1e-4, 1e-2, 1e3])  # -80 to +60 dB
def test_the_choice_does_not_depend_on_the_level(scale: float) -> None:
    assert _mode(scale * _signal("stretched_tau20", "sine")) == "fit"
    assert _mode(scale * _signal("log_150ms", "sine")) == "track"


@pytest.mark.parametrize(("seed", "at_s"), [(3, 0.15), (0, 0.15), (101, 0.2), (101, 0.25)])
def test_a_loud_noise_burst_in_the_tail_does_not_bend_the_pitch(seed: int, at_s: float) -> None:
    t = np.arange(int(0.6 * SR)) / SR
    curve = 55.0 * (300.0 / 55.0) ** np.exp(-t / 0.02)
    x = 0.8 * np.tanh(3 * np.sin(2 * np.pi * np.cumsum(curve) / SR)) * _envelope(t)
    a = int(at_s * SR)
    b = a + int(0.02 * SR)
    x[a:b] += 0.8 * np.random.default_rng(seed).standard_normal(b - a)
    result = pt.track_pitch(x, SR, 0, len(x), 5.0, 100.0, use_pesto=False)
    assert result.features["pitch_warp_mode"] == pt.WARP_MODES["fit"]
    accepted = np.isfinite(result.midi) & (result.t_ms < 400)
    true = pt.hz_to_midi(55.0 * (300.0 / 55.0) ** np.exp(-result.t_ms / 1000.0 / 0.02))
    assert accepted.sum() > 50 and 100 * np.abs(result.midi - true)[accepted].max() < pt.AGREE_CENTS


@pytest.mark.parametrize(
    ("shape", "body", "sr"), [("rising_tail", "sine", 48000), ("random_15", "asym", 44100)]
)
def test_a_formula_wrong_only_around_a_corner_gives_way_to_the_track(shape: str, body: str, sr: int) -> None:
    """The curves part by 36 cents or more over a few frames only; these bound the rule from above."""
    assert _mode(shapes._signal(shape, body, sr), sr) == "track"
