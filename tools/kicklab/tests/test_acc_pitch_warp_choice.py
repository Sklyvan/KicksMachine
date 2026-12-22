"""P2-ANA-014, D-360: which pitch model the warp uses, read from the chosen mode.

The warp keeps one fitted formula (``"fit"``) and switches to the measured frame-wise track
(``"track"``) only where the signal shows that the formula is wrong. Three things are asserted:

* a sweep the formula describes keeps the formula, clean and with a second tone layered on it;
* a sweep the formula gets wrong by more than the pYIN tolerance switches to the track, which
  is then within that tolerance;
* the rejected variant of D-360, "track always", cannot pass: on every "keeps the formula"
  fixture a track exists, so forcing the choice flips the mode.

All at 48 kHz, the rate the analysis runs at. Noisy sweeps are not asserted: noise in the quiet
release can make the track win although the formula is right (``docs/BLOCKERS.md``).
Synthetic fixtures only; no library audio.
"""

from __future__ import annotations

import warnings
from functools import cache

import numpy as np
import pytest

from kicklab.features import pitch as pt
from kicklab.tests.test_acc_pitch import TOL_PYIN, _cents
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
