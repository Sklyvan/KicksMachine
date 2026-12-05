"""Acceptance tests for P2-ANA-022 (tail modulation: AM and FM rates and depths).

AM fixtures are linear: ``kick * (1 + m sin(2 pi fm t))``, so "30 % depth" is an envelope between 0.7 and
1.3 of its mean. FM fixtures use ``synth.make_kick`` (``fm_depth_cents`` is the peak deviation in cents).
"""

from __future__ import annotations

import warnings

import numpy as np
import pytest

from kicklab.features import modulation
from kicklab.tests.synth import SR, KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)

ONSET, START_MS, END_MS = 480, 120, 490  # make_kick has 10 ms of lead; tail window as the existing tests


def am_kick(wave: str, f_end: float, rate: float, index: float) -> np.ndarray:
    """Kick whose whole waveform is amplitude-modulated: envelope ``1 + index * sin(2 pi rate t)``."""
    x = make_kick(KickSpec(wave=wave, f_end=f_end, hold_ms=500, length_ms=700))
    t = np.arange(len(x)) / SR
    return x * (1 + index * np.sin(2 * np.pi * rate * t))


def fm_kick(wave: str, f_end: float, rate: float, cents: float) -> np.ndarray:
    return make_kick(
        KickSpec(wave=wave, f_end=f_end, hold_ms=500, length_ms=700, fm_rate=rate, fm_depth_cents=cents)
    )


def _am(x: np.ndarray, f0: float) -> dict[str, float]:
    return modulation.am_features(x, SR, ONSET, START_MS, END_MS, f0)


def _fm(x: np.ndarray, f0: float) -> dict[str, float]:
    return modulation.fm_features(x, SR, ONSET, START_MS, END_MS, f0)


# --------------------------------------------------------------------------- AM


# The acceptance fixture is measurable on every tail pitch and wave below. The one exception, a saw tail at
# exactly 2x the AM rate, is physical (shared spectral line) and has its own test further down.
MEASURABLE = [
    (wave, f_tail)
    for wave in ("sine", "tanh", "saw")
    for f_tail in (50.0, 55.0, 60.0, 80.0, 100.0)
    if not (wave == "saw" and f_tail == 50.0)
]


@pytest.mark.parametrize(("wave", "f_tail"), MEASURABLE)
def test_25hz_am_at_30_percent_recovers_rate_within_1hz_and_depth_within_5_points(
    wave: str, f_tail: float
) -> None:
    """Fixture with 25 Hz AM at 30% depth recovers rate within 1 Hz and depth within 5 points."""
    out = _am(am_kick(wave, f_tail, 25.0, 0.30), f_tail)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


def test_am_alias_zone_is_documented_and_narrow() -> None:
    """Saw tail at exactly 2x the AM rate: the fundamental's upper sideband is the 2nd harmonic's lower one.

    Rate is still recovered; depth is biased high (37 instead of 30 percent, measured), and the bias is
    gone 2 Hz away from the coincidence. Sine and tanh tails (no even harmonics) are not affected.
    """
    out = _am(am_kick("saw", 50.0, 25.0, 0.30), 50.0)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert 30.0 < out["am_depth_pct"] < 40.0
    for f_tail in (47.0, 53.0):
        near = _am(am_kick("saw", f_tail, 25.0, 0.30), f_tail)
        assert near["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("rate", [6.0, 10.0, 15.0, 20.0, 25.0, 30.0])
def test_am_rate_sweep_on_a_50hz_sine_tail(rate: float) -> None:
    """Rates from 6 Hz to 0.6 x the tail pitch (30 Hz) keep rate within 1 Hz and depth within 5 points."""
    out = _am(am_kick("sine", 50.0, rate, 0.30), 50.0)
    assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("index", [0.10, 0.30, 0.60])
def test_depth_units_are_percent_of_amplitude(index: float) -> None:
    """30 % AM means the envelope runs between 0.7 and 1.3 of its mean: ``am_depth_pct`` is that index."""
    x = am_kick("sine", 80.0, 12.0, index)
    seg = np.abs(x[int(0.2 * SR) : int(0.2 * SR) + 600 * 20])
    peaks = seg.reshape(-1, 600).max(axis=1)  # one 80 Hz cycle per block: the sine's own peaks
    assert peaks.max() / peaks.min() == pytest.approx((1 + index) / (1 - index), rel=0.15)  # fixture check
    out = _am(x, 80.0)
    assert out["am_depth_pct"] == pytest.approx(100 * index, abs=3.0)
    assert out["am_depth_db"] == pytest.approx(20 * np.log10((1 + index) / (1 - index)), rel=0.1)


def test_am_on_a_decaying_tail() -> None:
    """A 30 dB decay over the window does not leak into the depth (trend fitted jointly)."""
    t = np.arange(int(0.7 * SR)) / SR
    x = np.sin(2 * np.pi * 60.0 * t) * 10 ** (-30 * t / 0.3 / 20) * (1 + 0.3 * np.sin(2 * np.pi * 25.0 * t))
    out = modulation.am_features(x, SR, 0, 20, 380, 60.0)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


def test_am_without_pitch_uses_the_rms_envelope() -> None:
    """No pitch: 20 ms RMS envelope. Slower rates still come out within 1 Hz."""
    x = am_kick("tanh", 80.0, 8.0, 0.30)
    out = _am(x, float("nan"))
    assert out["am_rate_hz"] == pytest.approx(8.0, abs=1.0)
    assert np.isfinite(out["am_depth_pct"]) and out["am_depth_pct"] > 15.0


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_no_am_gives_near_zero_depth(wave: str) -> None:
    out = _am(make_kick(KickSpec(wave=wave, f_end=60.0, hold_ms=500, length_ms=700)), 60.0)
    assert out["am_depth_pct"] < 3.0


def test_am_degenerate_inputs() -> None:
    nan = float("nan")
    assert np.isnan(modulation.am_features(np.zeros(SR), SR, 0, 10, 50, 60.0)["am_rate_hz"])  # < 80 ms
    for x in (np.zeros(SR), np.full(SR, 1e-12)):
        out = modulation.am_features(x, SR, 0, 100, 500, 60.0)
        assert set(out) == {"am_rate_hz", "am_depth_db", "am_depth_pct"}
    short = modulation.am_features(np.ones(2000), SR, 0, 0, 500, 60.0)  # window beyond the signal
    assert np.isnan(short["am_depth_pct"]) or np.isfinite(short["am_depth_pct"])
    assert np.isnan(modulation.am_features(np.ones(10), SR, 0, 0, 500, nan)["am_rate_hz"])


# --------------------------------------------------------------------------- FM


@pytest.mark.parametrize("cents", [50.0, 100.0, 200.0])
@pytest.mark.parametrize("rate", [5.0, 8.0, 12.0])
@pytest.mark.parametrize("f_tail", [50.0, 80.0])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_fm_fixture_recovers_deviation_within_10_percent(
    wave: str, f_tail: float, rate: float, cents: float
) -> None:
    """FM fixture recovers deviation within 10%."""
    out = _fm(fm_kick(wave, f_tail, rate, cents), f_tail)
    assert out["fm_depth_cents"] == pytest.approx(cents, rel=0.10)
    assert out["fm_rate_hz"] == pytest.approx(rate, abs=0.5)


def test_fm_deviation_is_peak_deviation_in_cents() -> None:
    """100 cents of FM peak deviation at 8 Hz on 80 Hz is +-4.8 Hz: the output is the peak, in cents."""
    out = _fm(fm_kick("sine", 80.0, 8.0, 100.0), 80.0)
    assert out["fm_depth_cents"] == pytest.approx(100.0, rel=0.05)


def test_no_fm_gives_small_deviation() -> None:
    for wave in ("sine", "tanh", "saw"):
        out = _fm(make_kick(KickSpec(wave=wave, f_end=80.0, hold_ms=500, length_ms=700)), 80.0)
        assert out["fm_depth_cents"] < 5.0


def test_fm_degenerate_inputs() -> None:
    nan = float("nan")
    assert np.isnan(modulation.fm_features(np.zeros(SR), SR, 0, 100, 500, nan)["fm_rate_hz"])
    assert np.isnan(modulation.fm_features(np.zeros(SR), SR, 0, 10, 50, 60.0)["fm_rate_hz"])  # < 80 ms
    out = modulation.fm_features(np.zeros(SR), SR, 0, 100, 500, 60.0)
    assert set(out) == {"fm_rate_hz", "fm_depth_cents"}


def test_dominant_modulation_jointly_fits_trend_and_sinusoid() -> None:
    """A 5 Hz sine with 1.85 cycles in the span on a steep ramp: rate and amplitude are recovered."""
    t = np.arange(0, 0.37, 0.001)
    y = 3.0 * np.sin(2 * np.pi * 5.0 * t + 0.4) + 40.0 * t - 5.0 * t**2
    rate, amp = modulation.dominant_modulation(t, y, 4.0, 30.0)
    assert rate == pytest.approx(5.0, abs=0.15)
    assert amp == pytest.approx(3.0, rel=0.05)
    assert all(np.isnan(v) for v in modulation.dominant_modulation(t[:8], y[:8], 4.0, 30.0))
    assert all(np.isnan(v) for v in modulation.dominant_modulation(t, y, 400.0, 30.0))
