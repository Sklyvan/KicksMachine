"""P2-ANA-014 to 016 beyond the acceptance fixture: sweep families, steady tones and the octave check.

The acceptance fixture is a stretched exponential, the same family the parametric warp model
fits, so passing it says little about other sweeps. These tests run every tracker alone at its
acceptance tolerance (20, 30 and 50 cents) on the sweeps the shared warp resolves: stretched
exponentials, a hyperbolic fall, an exponential fall in Hz and steady tones, at 44.1, 48 and
96 kHz, on a sine and on a clipped (tanh) wave.

Sweeps that end in a corner (linear in semitones, linear in Hz) and a sum of two exponentials
were the known gap (docs/BLOCKERS.md, B-P2-ANA-014), a limit of one parametric warp model shared by
all trackers, not a physical one. Their names are kept in ``UNRESOLVED``: they are asserted for
pYIN and SHS (P2-ANA-014, P2-ANA-015) and on what ``track_pitch`` accepts at the end of this module,
and still left out for PESTO alone (P2-ANA-016).

Synthetic fixtures only; no library audio. Definitions of a *confident* frame are those of
``test_acc_pitch``.
"""

from __future__ import annotations

import warnings
from collections.abc import Callable
from dataclasses import dataclass
from functools import cache

import numpy as np
import pytest

from kicklab.features import pitch as pt
from kicklab.tests.synth import KickSpec, amp_env
from kicklab.tests.test_acc_pitch import (
    ACCEPTANCE,
    SR,
    TOL_PESTO,
    TOL_PYIN,
    TOL_SHS,
    _cents,
    _clipped_tail,
    _onset_signal,
    _pesto,
)

warnings.filterwarnings("ignore", category=RuntimeWarning)

LIVE_MS = (30.0, 375.0)  # tracked frames up to half the release of the default envelope
TOL = {"pyin": TOL_PYIN, "shs": TOL_SHS, "pesto": TOL_PESTO}


@dataclass(frozen=True)
class Family:
    """A pitch curve (Hz at seconds after the onset) and where it has a corner (ms), if anywhere."""

    name: str
    curve: Callable[[np.ndarray], np.ndarray]
    corner_ms: float | None = None


def _stretched(tau_ms: float, curv: float = 1.0) -> Callable[[np.ndarray], np.ndarray]:
    return lambda t: 55.0 * (300.0 / 55.0) ** np.exp(-((np.maximum(t, 0) * 1000 / tau_ms) ** curv))


FAMILIES = {
    f.name: f
    for f in (
        Family("stretched_tau20", _stretched(20.0)),
        Family("stretched_tau40_curv2", _stretched(40.0, 2.0)),
        Family("log_100ms", lambda t: 300.0 * (55.0 / 300.0) ** np.clip(t / 0.1, 0, 1), 100.0),
        Family("log_150ms", lambda t: 300.0 * (55.0 / 300.0) ** np.clip(t / 0.15, 0, 1), 150.0),
        Family("linear_hz_150ms", lambda t: 300.0 + (55.0 - 300.0) * np.clip(t / 0.15, 0, 1), 150.0),
        Family("two_exponentials", lambda t: 55.0 + 150.0 * np.exp(-t / 0.015) + 95.0 * np.exp(-t / 0.08)),
        Family("hyperbolic", lambda t: 55.0 + 245.0 / (1.0 + t / 0.01)),
        Family("exponential_hz_tau30", lambda t: 55.0 + 245.0 * np.exp(-t / 0.03)),
        Family("steady_50", lambda t: 50.0 + 0.0 * t),
        Family("steady_70", lambda t: 70.0 + 0.0 * t),
    )
}
UNRESOLVED = ("log_100ms", "log_150ms", "linear_hz_150ms", "two_exponentials")  # docs/BLOCKERS.md
CASES = [
    (name, wave, sr)
    for name in FAMILIES
    if name not in UNRESOLVED
    for wave in ("sine", "tanh")
    for sr in (44100, 48000, 96000)
]


def _sweep(family: Family, wave: str, sr: int) -> np.ndarray:
    """0.6 s kick from its onset: the oscillator follows ``family`` exactly (phase integrated per sample)."""
    t = np.arange(int(0.6 * sr)) / sr
    phase = 2 * np.pi * np.cumsum(family.curve(t)) / sr
    osc = np.sin(phase) if wave == "sine" else np.tanh(4 * np.sin(phase)) / np.tanh(4)
    y = 0.8 * osc * amp_env(KickSpec(), t)
    k = int(0.003 * sr)
    y[:k] += 0.3 * np.random.default_rng(0).standard_normal(k) * np.hanning(k)  # a click on the onset
    return y


@cache
def _tracked(name: str, wave: str, sr: int) -> dict[str, object]:
    """Frame times, true pitch, the shared warp and every tracker alone on that warp."""
    x = _sweep(FAMILIES[name], wave, sr)
    n = int(len(x) / sr * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    warp = pt.estimate_warp(x, sr, n)
    out: dict[str, object] = {"t": t, "true": FAMILIES[name].curve(t / 1000), "warp": warp, "x": x, "n": n}
    out["pyin"] = pt.track_pyin(x, sr, n, warp)
    out["shs"] = pt.track_shs(x, sr, n, warp)
    return out


def _confident(tracker: str, f0: np.ndarray, conf: np.ndarray, t: np.ndarray) -> np.ndarray:
    floor = {"pyin": pt.PYIN_CONFIDENT, "shs": 0.5, "pesto": pt.PESTO_CONF}[tracker]
    return np.isfinite(f0) & (conf >= floor) & (t >= LIVE_MS[0]) & (t < LIVE_MS[1])


@pytest.mark.parametrize("tracker", ["pyin", "shs", "pesto"])
@pytest.mark.parametrize(("name", "wave", "sr"), CASES, ids=lambda v: str(v))
def test_each_tracker_alone_meets_its_tolerance_on_resolved_sweep_families(
    name: str, wave: str, sr: int, tracker: str
) -> None:
    """Acceptance tolerances of 014, 015 and 016 on sweep shapes other than the acceptance fixture."""
    got = _tracked(name, wave, sr)
    t, true = got["t"], got["true"]
    if tracker == "pesto":
        pytest.importorskip("pesto")
        if not pt.pesto_available():
            pytest.skip("PESTO model did not load")
        f0, conf = pt.track_pesto(got["x"], sr, got["n"], got["warp"])
    else:
        f0, conf = got[tracker]
    confident = _confident(tracker, f0, conf, t)
    assert confident.sum() >= 55, f"only {confident.sum()} confident frames"  # not vacuous
    err = np.abs(_cents(f0, true))[confident]
    assert err.max() < TOL[tracker], f"max {err.max():.1f} cents at {t[confident][np.argmax(err)]:.0f} ms"


# --------------------------------------------------------------------------- steady tones (015)


@pytest.mark.parametrize("mix", [0.2, 0.24, 0.25, 0.26, 0.3])
@pytest.mark.parametrize("f0", [45.0, 50.0, 55.0])
def test_warp_model_does_not_drift_on_a_steady_clipped_tail(f0: float, mix: float) -> None:
    """The model stays on one line of a steady tone (it read 56.1 Hz at 60 ms and 100.8 Hz at 400 ms
    for a constant 50 Hz at octave mix 0.25 before D-217)."""
    x = _clipped_tail(f0, octave_mix=mix)
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    warp = pt.estimate_warp(x, SR, n)
    ratio = warp.model(np.array([60.0, 100.0, 200.0, 300.0, 400.0])) / f0
    line = np.round(np.median(ratio))
    assert line in (1.0, 2.0)
    assert np.abs(1200 * np.log2(ratio / line)).max() < 5.0


@pytest.mark.parametrize("mix", [0.22, 0.24, 0.25, 0.26, 0.28, 0.3])
@pytest.mark.parametrize("f0", [45.0, 50.0, 55.0])
def test_shs_recovers_the_clipped_tail_across_octave_layer_levels(f0: float, mix: float) -> None:
    """P2-ANA-015 at octave-layer levels next to the acceptance one (0.2): within 30 cents."""
    x = _clipped_tail(f0, octave_mix=mix)
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    tail = (t >= 60) & (t <= 400)
    f_shs, conf = pt.track_shs(x, SR, n)
    voiced = np.isfinite(f_shs) & tail
    assert voiced.sum() >= 0.9 * tail.sum()
    assert np.abs(_cents(f_shs, f0))[voiced].max() < TOL_SHS
    assert conf.min() >= 0.0 and conf.max() <= 1.0


# --------------------------------------------------------------------------- octave check (015)

BIN_HZ = pt.SHS_SR / pt.SHS_NFFT


def _lines(freqs_db: dict[float, float], width_hz: float = 4.0) -> np.ndarray:
    """Power spectrum on the SHS grid with Gaussian lines at the given levels (dB)."""
    f = np.arange(int(pt.SHS_FMAX_HARM / BIN_HZ) + 2) * BIN_HZ
    power = np.zeros(len(f))
    for hz, db in freqs_db.items():
        power += 10 ** (db / 10) * np.exp(-0.5 * ((f - hz) / width_hz) ** 2)
    return power


def test_octave_check_moves_a_subharmonic_pick_up_an_octave() -> None:
    """A pick whose odd harmonics hold nothing is half the pitch."""
    power = _lines({100.0: 0.0, 200.0: -6.0, 300.0: -10.0})
    assert pt._octave_check(power, 50.0, BIN_HZ) == 100.0
    assert pt._octave_check(power, 100.0, BIN_HZ) == 100.0


@pytest.mark.parametrize(
    ("odd_db", "expected"), [(-10.0, 50.0), (-17.8, 50.0), (-25.0, 50.0), (-40.0, 100.0)]
)
def test_octave_check_keeps_a_weak_fundamental_down_to_30_db(odd_db: float, expected: float) -> None:
    """-17.8 dB is the fundamental of the clipped tail at octave mix 0.24; below -30 dB it is gone."""
    power = _lines({50.0: odd_db, 100.0: 0.0, 150.0: odd_db, 200.0: -6.0})
    assert pt._octave_check(power, 50.0, BIN_HZ) == expected


def test_octave_check_does_not_take_the_skirt_of_a_line_for_a_harmonic() -> None:
    """A wide line at 100 Hz puts power, but no peak, at 50 and 150 Hz."""
    power = _lines({100.0: 0.0}, width_hz=20.0)
    at_50 = power[round(50.0 / BIN_HZ)] / power.max()
    assert at_50 > 10 ** (-pt.SHS_OCTAVE_DB / 10)  # plain power would have kept 50 Hz
    assert pt._octave_check(power, 50.0, BIN_HZ) == 100.0


def test_octave_check_at_the_top_of_the_range_returns_the_pick() -> None:
    assert pt._octave_check(_lines({pt.FMAX: 0.0}), 0.75 * pt.FMAX, BIN_HZ) == 0.75 * pt.FMAX


def test_shs_needs_the_octave_check_on_a_sine_sweep(monkeypatch: pytest.MonkeyPatch) -> None:
    """Without the check SHS reads an octave low where the level of a sine sweep starts to fall."""
    got = _tracked("hyperbolic", "sine", 48000)
    t, true = got["t"], got["true"]
    live = (t >= LIVE_MS[0]) & (t < LIVE_MS[1])
    f0, _ = got["shs"]
    assert np.abs(_cents(f0, true))[live & np.isfinite(f0)].max() < TOL_SHS
    monkeypatch.setattr(pt, "_octave_check", lambda power, f0, bin_hz: f0)
    f_no, _ = pt.track_shs(got["x"], 48000, got["n"], got["warp"])
    assert np.abs(_cents(f_no, true))[live & np.isfinite(f_no)].max() > 1000.0


def test_estimate_warp_is_deterministic() -> None:
    x, n, t, _ = _onset_signal(ACCEPTANCE)
    a, b = pt.estimate_warp(x, SR, n), pt.estimate_warp(x.copy(), SR, n)
    np.testing.assert_array_equal(a.model(t), b.model(t))
    assert a.f_ref == b.f_ref


# --------------------------------------------------------------------------- corner sweeps (014, 015)

PROMOTED = [
    (name, wave, sr) for name in UNRESOLVED for wave in ("sine", "tanh") for sr in (44100, 48000, 96000)
]


@pytest.mark.parametrize("tracker", ["pyin", "shs"])
@pytest.mark.parametrize(("name", "wave", "sr"), PROMOTED, ids=lambda v: str(v))
def test_pyin_and_shs_meet_their_tolerance_on_the_corner_sweeps(
    name: str, wave: str, sr: int, tracker: str
) -> None:
    """P2-ANA-014 (20 cents) and P2-ANA-015 (30 cents) on the sweeps a parametric warp cannot describe."""
    got = _tracked(name, wave, sr)
    t, true = got["t"], got["true"]
    f0, conf = got[tracker]
    confident = _confident(tracker, f0, conf, t)
    assert confident.sum() >= 55, f"only {confident.sum()} confident frames"  # not vacuous
    err = np.abs(_cents(f0, true))[confident]
    assert err.max() < TOL[tracker], f"max {err.max():.1f} cents at {t[confident][np.argmax(err)]:.0f} ms"


ACCEPT_CASES = [(*case, True) for case in PROMOTED] + [
    (*case, False) for case in PROMOTED if case[2] == 48000
]


@pytest.mark.parametrize(("name", "wave", "sr", "use_pesto"), ACCEPT_CASES, ids=lambda v: str(v))
def test_track_pitch_accepts_no_frame_more_than_50_cents_off_on_the_corner_sweeps(
    name: str, wave: str, sr: int, use_pesto: bool
) -> None:
    """The consensus must not accept frames on which the trackers are wrong together."""
    if use_pesto:
        _pesto()
    x = _sweep(FAMILIES[name], wave, sr)
    res = pt.track_pitch(x, sr, 0, len(x), 5.0, 100.0, use_pesto=use_pesto)
    true = pt.hz_to_midi(FAMILIES[name].curve(res.t_ms / 1000))
    accepted = np.isfinite(res.midi) & (res.t_ms >= LIVE_MS[0]) & (res.t_ms < LIVE_MS[1])
    assert accepted.sum() >= 30, f"only {accepted.sum()} accepted frames"  # not vacuous
    off = 100.0 * np.abs(res.midi - true)[accepted]
    assert off.max() <= pt.AGREE_CENTS, (
        f"{(off > pt.AGREE_CENTS).sum()} of {accepted.sum()} accepted frames off, worst {off.max():.0f} cents"
    )
