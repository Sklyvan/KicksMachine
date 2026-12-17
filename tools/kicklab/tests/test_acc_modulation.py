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


# Every wave and tail pitch of the acceptance sweep is held to the acceptance numbers, including the saw
# at 50 Hz: there the fundamental's upper sideband and the second harmonic's lower sideband are one
# spectral line, which the per-harmonic model fit separates (D-221).
MEASURABLE = [
    (wave, f_tail) for wave in ("sine", "tanh", "saw") for f_tail in (50.0, 55.0, 60.0, 80.0, 100.0)
]


@pytest.mark.parametrize(("wave", "f_tail"), MEASURABLE)
def test_25hz_am_at_30_percent_recovers_rate_within_1hz_and_depth_within_5_points(
    wave: str, f_tail: float
) -> None:
    """Fixture with 25 Hz AM at 30% depth recovers rate within 1 Hz and depth within 5 points."""
    out = _am(am_kick(wave, f_tail, 25.0, 0.30), f_tail)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


def asym_kick(
    f_end: float, bias: float, rate: float, index: float, tau_ms: float = 20.0, phase: float = 0.0
) -> np.ndarray:
    """Sine kick through the asymmetric shaper ``tanh(2 (x + bias))`` (even and odd harmonics), then AM.

    ``tau_ms`` is the time constant of the pitch sweep (the fixture default is 20 ms) and ``phase`` the
    phase of the modulation at the first sample.
    """
    x = make_kick(KickSpec(wave="sine", f_end=f_end, hold_ms=500, length_ms=700, tau_ms=tau_ms))
    x = np.tanh(2 * (x + bias)) - np.tanh(2 * bias)
    t = np.arange(len(x)) / SR
    return x * (1 + index * np.sin(2 * np.pi * rate * t + phase))


def saw_kick(f_end: float, rate: float, index: float, tau_ms: float = 20.0, phase: float = 0.0) -> np.ndarray:
    """Saw kick with AM, with the pitch sweep time constant and the modulation phase as parameters."""
    x = make_kick(KickSpec(wave="saw", f_end=f_end, hold_ms=500, length_ms=700, tau_ms=tau_ms))
    t = np.arange(len(x)) / SR
    return x * (1 + index * np.sin(2 * np.pi * rate * t + phase))


SHARED_LINE_TAILS = (44.0, 46.0, 47.0, 48.0, 49.0, 49.5, 50.0, 50.5, 51.0, 52.0, 53.0, 54.0, 56.0)


@pytest.mark.parametrize("f_tail", SHARED_LINE_TAILS)
@pytest.mark.parametrize("wave", ["saw", "square", "tanh", "sine"])
def test_am_at_half_the_tail_pitch_is_within_5_points_for_every_wave(wave: str, f_tail: float) -> None:
    """25 Hz AM on tails around 50 Hz: sidebands of neighbouring harmonics share a line, depth still holds.

    The saw at exactly 50 Hz read 37 percent with the one-band envelope (7 points high).
    """
    out = _am(am_kick(wave, f_tail, 25.0, 0.30), f_tail)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("f_tail", SHARED_LINE_TAILS)
@pytest.mark.parametrize("bias", [0.15, 0.3, 0.5])
def test_am_on_an_asymmetric_shaper_tail_is_within_5_points(bias: float, f_tail: float) -> None:
    """``tanh(2 (x + b))`` tails at 49 to 51 Hz read 18.8 to 46.0 percent with the one-band envelope."""
    out = _am(asym_kick(f_tail, bias, 25.0, 0.30), f_tail)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize(
    ("rate", "f_tail"), [(20.0, 40.0), (20.0, 41.0), (30.0, 60.0), (30.0, 59.0), (40.0, 80.0)]
)
@pytest.mark.parametrize("index", [0.10, 0.30, 0.60])
def test_shared_line_fit_holds_at_other_rates_and_depths(rate: float, f_tail: float, index: float) -> None:
    """The half-pitch coincidence at other rates and at 10, 30 and 60 percent, saw and asymmetric tails."""
    for x in (am_kick("saw", f_tail, rate, index), asym_kick(f_tail, 0.5, rate, index)):
        out = _am(x, f_tail)
        assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(100 * index, abs=5.0)


@pytest.mark.parametrize("f_tail", [49.0, 50.0, 50.5, 52.0])
def test_shared_line_fit_with_a_tail_pitch_estimate_that_is_off(f_tail: float) -> None:
    """The pitch handed in is 2 percent off (a tracker error): the carrier is refined inside the fit."""
    for scale in (0.98, 1.02):
        out = _am(am_kick("saw", f_tail, 25.0, 0.30), f_tail * scale)
        assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("f_tail", [49.0, 50.0, 50.5])
def test_shared_line_fit_at_other_sample_rates(sr: int, f_tail: float) -> None:
    """Additive saw with 25 Hz AM at 30 percent at 44.1, 48 and 96 kHz (the fit low-pass scales with sr)."""
    t = np.arange(int(0.7 * sr)) / sr
    saw = sum(np.sin(2 * np.pi * f_tail * h * t) / h for h in range(1, 60))
    out = modulation.am_features(saw * (1 + 0.3 * np.sin(2 * np.pi * 25.0 * t)), sr, 0, 100, 500, f_tail)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("end_ms", [230, 300])
@pytest.mark.parametrize("f_tail", [47.0, 50.0, 53.0])
def test_shared_line_fit_on_a_short_tail_window(end_ms: int, f_tail: float) -> None:
    """Tail windows of 110 and 180 ms (2.75 and 4.5 cycles of 25 Hz), saw and asymmetric tails."""
    for x in (am_kick("saw", f_tail, 25.0, 0.30), asym_kick(f_tail, 0.5, 25.0, 0.30)):
        out = modulation.am_features(x, SR, ONSET, START_MS, end_ms, f_tail)
        assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize(("kind", "f_tail"), [("saw", 50.0), ("saw", 50.5), ("asym", 49.0), ("asym", 51.0)])
def test_shared_line_am_through_analyze_signal(kind: str, f_tail: float) -> None:
    """The whole per-file path (tracked tail pitch, its own tail window) holds the acceptance numbers."""
    from kicklab.analyze import analyze_signal

    x = am_kick("saw", f_tail, 25.0, 0.30) if kind == "saw" else asym_kick(f_tail, 0.5, 25.0, 0.30)
    x = x / np.max(np.abs(x)) * 0.9
    out = analyze_signal(x[:, None], SR, "kick", None, None, use_pesto=False)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("phase", [0.8, 2.0, 3.9, 5.5])
@pytest.mark.parametrize("f_tail", [49.0, 50.0, 50.5, 51.0])
def test_shared_line_fit_for_any_phase_of_the_modulation(f_tail: float, phase: float) -> None:
    """At the coincidence the shared line is ``C1 u + C2 conj(u)``: its level depends on the AM phase."""
    for x in (saw_kick(f_tail, 25.0, 0.30, phase=phase), asym_kick(f_tail, 0.5, 25.0, 0.30, phase=phase)):
        out = _am(x, f_tail)
        assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("tau_ms", [30.0, 40.0])
@pytest.mark.parametrize("f_tail", [49.0, 49.5, 50.0, 50.5, 51.0])
@pytest.mark.parametrize("kind", ["saw", "asym 0.3", "asym 0.5"])
def test_shared_line_fit_when_the_pitch_still_glides_into_the_tail_window(
    kind: str, f_tail: float, tau_ms: float
) -> None:
    """Slower pitch sweeps: the tail window starts 4 and 11 percent above the tail pitch (0.5 by default).

    The model of a periodic carrier holds only once the pitch has settled, so the fit moves on to the
    later part of the window. Both phases of the modulation, since the bias depends on it.
    """
    for phase in (0.0, 2.0):
        if kind == "saw":
            x = saw_kick(f_tail, 25.0, 0.30, tau_ms, phase)
        else:
            x = asym_kick(f_tail, float(kind.split()[1]), 25.0, 0.30, tau_ms, phase)
        out = _am(x, f_tail)
        assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize(
    ("rate", "f_tail", "index"), [(20.0, 40.0, 0.10), (30.0, 60.0, 0.60), (35.0, 69.5, 0.30)]
)
@pytest.mark.parametrize("tau_ms", [30.0, 40.0])
def test_gliding_tail_at_other_rates_and_depths(
    tau_ms: float, rate: float, f_tail: float, index: float
) -> None:
    """The half-pitch coincidence with a slower pitch sweep at 20, 30 and 35 Hz and 10, 60 and 30 percent."""
    for x in (saw_kick(f_tail, rate, index, tau_ms, 2.0), asym_kick(f_tail, 0.5, rate, index, tau_ms, 2.0)):
        out = _am(x, f_tail)
        assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(100 * index, abs=5.0)


@pytest.mark.parametrize(("rate", "f_tail"), [(30.0, 58.0), (25.0, 51.0)])
def test_deep_am_on_a_gliding_tail_is_read_from_the_settled_part(rate: float, f_tail: float) -> None:
    """60 percent AM on a tail that starts 11 percent sharp: the whole window fits, but only weakly.

    The fit of the whole window is accepted (its modulation explains twice what the model leaves) at
    55.7 and 55.5 percent; the later part, where the pitch has settled, fits clearly and reads 60.
    Held to 3 points, tighter than the acceptance tolerance, so the choice of the part is pinned.
    """
    out = _am(asym_kick(f_tail, 0.5, rate, 0.60, 40.0), f_tail)
    assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(60.0, abs=3.0)


@pytest.mark.parametrize(("kind", "f_tail"), [("saw", 50.0), ("asym", 49.5), ("asym", 50.0)])
def test_gliding_shared_line_am_through_analyze_signal(kind: str, f_tail: float) -> None:
    """A 40 ms pitch sweep through the per-file path: its tail window starts while the pitch still falls."""
    from kicklab.analyze import analyze_signal

    x = (
        saw_kick(f_tail, 25.0, 0.30, 40.0, 2.0)
        if kind == "saw"
        else asym_kick(f_tail, 0.5, 25.0, 0.30, 40.0, 2.0)
    )
    x = x / np.max(np.abs(x)) * 0.9
    out = analyze_signal(x[:, None], SR, "kick", None, None, use_pesto=False)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("phase", [1.0, 2.0, 5.0])
def test_shared_line_fit_on_a_decaying_noisy_saw_tail(phase: float) -> None:
    """Saw at 50 Hz, 25 Hz AM at 30 percent, 30 dB of decay over the window and noise 40 dB down.

    The one-band envelope reads 31.7, 36.7 and 37.4 percent at these phases of the modulation.
    """
    t = np.arange(int(0.7 * SR)) / SR
    saw = sum(np.sin(2 * np.pi * 50.0 * h * t + 0.3 * h) / h for h in range(1, 40))
    x = saw * 10 ** (-30 * t / 0.3 / 20) * (1 + 0.3 * np.sin(2 * np.pi * 25.0 * t + phase))
    x = x + 0.01 * np.random.default_rng(3).standard_normal(len(x)) * 10 ** (-30 * t / 0.3 / 20)
    out = modulation.am_features(x, SR, 0, 20, 380, 50.0)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize(("f_tail", "rate"), [(50.0, 22.0), (60.0, 26.0), (70.0, 30.0), (80.0, 44.0)])
@pytest.mark.parametrize("index", [0.10, 0.30, 0.60])
def test_tail_with_a_weak_fundamental_does_not_read_the_mirror_rate(
    f_tail: float, rate: float, index: float
) -> None:
    """Second harmonic 10 dB above the fundamental: the fundamental's envelope shows ``f0 - rate``.

    The sideband of the second harmonic at ``2 f0 - rate`` is stronger than the fundamental's own at
    ``f0 + rate``, so the one-band envelope read 28 Hz at 55 percent for 22 Hz at 30 percent on 50 Hz.
    """
    t = np.arange(int(0.7 * SR)) / SR
    levels = (0.3, 1.0, 0.5, 0.25)
    tail = sum(a * np.sin(2 * np.pi * f_tail * (h + 1) * t + 0.7 * h) for h, a in enumerate(levels))
    x = tail * (1 + index * np.sin(2 * np.pi * rate * t + 1.0))
    out = modulation.am_features(x, SR, 0, 100, 500, f_tail)
    assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(100 * index, abs=5.0)


@pytest.mark.parametrize("phase", [0.0, 2.0])
def test_shared_line_fit_with_a_second_modulation_or_an_inharmonic_partial(phase: float) -> None:
    """Content the model does not describe, but smaller than the modulation, does not stop the fit.

    A second modulation (9 Hz at 15 percent) and a partial 20 dB down at 2.37 times the tail pitch:
    the one-band envelope read 36.8 and 37.2 percent at phase 0.
    """
    saw = make_kick(KickSpec(wave="saw", f_end=50.0, hold_ms=500, length_ms=700))
    t = np.arange(len(saw)) / SR
    wobble = 1 + 0.3 * np.sin(2 * np.pi * 25.0 * t + phase)
    two_rates = saw * (wobble + 0.15 * np.sin(2 * np.pi * 9.0 * t))
    with_partial = (saw + 0.08 * np.sin(2 * np.pi * 118.5 * t)) * wobble
    for x in (two_rates, with_partial):
        out = _am(x, 50.0)
        assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
        assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize(
    ("f_tail", "rate", "off", "length_ms"),
    [(40.0, 18.0, -0.04, 125), (40.0, 18.0, 0.04, 125), (50.0, 22.0, -0.04, 110), (45.0, 20.0, -0.05, 115)],
)
def test_short_steeply_decaying_tail_with_a_weak_fundamental(
    f_tail: float, rate: float, off: float, length_ms: int
) -> None:
    """200 dB per second of decay over 2.2 to 2.4 cycles of the modulation, pitch estimate 4 to 5 percent off.

    The trend of the envelope of a weak fundamental is not the trend of the tail, so the fit keeps a
    residual trend of its own; the one-band envelope read 19 to 26 Hz at 71 to 98 percent.
    """
    t = np.arange(int(0.7 * SR)) / SR
    levels = (0.1, 1.0, 0.5, 0.25, 0.2, 0.1)
    tail = sum(a * np.sin(2 * np.pi * f_tail * (h + 1) * t + 0.7 * h) for h, a in enumerate(levels))
    x = tail * 10 ** (-200.0 * t / 20) * (1 + 0.3 * np.sin(2 * np.pi * rate * t + 1.0))
    out = modulation.am_features(x, SR, 0, 100, 100 + length_ms, f_tail * (1 + off))
    assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("rate", [30.0, 110.0])
def test_am_on_a_tail_above_the_range_of_the_fit(rate: float) -> None:
    """A 300 Hz tail: no sideband of another harmonic reaches the rates searched, the envelope is kept."""
    t = np.arange(int(0.7 * SR)) / SR
    x = np.sign(np.sin(2 * np.pi * 300.0 * t)) * (1 + 0.3 * np.sin(2 * np.pi * rate * t))
    a, b = ONSET + START_MS * SR // 1000, ONSET + END_MS * SR // 1000
    trend = (0.0, np.zeros(3), a / SR, (b - a) / SR)
    assert modulation._harmonic_am_fit(x, SR, a, b, 300.0, rate, 0.3, trend) is None
    out = _am(x, 300.0)
    assert out["am_rate_hz"] == pytest.approx(rate, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("f_tail", [49.0, 50.0, 51.0])
@pytest.mark.parametrize("wave", ["saw", "square", "tanh", "sine"])
def test_no_am_near_the_shared_line_gives_near_zero_depth(wave: str, f_tail: float) -> None:
    """An unmodulated tail never reads as modulated, whichever estimator the rate selects."""
    out = _am(make_kick(KickSpec(wave=wave, f_end=f_tail, hold_ms=500, length_ms=700)), f_tail)
    assert out["am_depth_pct"] < 3.0


def test_fm_on_a_50hz_saw_tail_is_not_read_as_deep_am() -> None:
    """FM of 50 cents on a 50 Hz saw tail (rates 12 and 20 Hz) stays under 5 percent AM depth."""
    for rate in (12.0, 20.0):
        out = _am(fm_kick("saw", 50.0, rate, 50.0), 50.0)
        assert out["am_depth_pct"] < 5.0


def test_harmonic_am_fit_rejects_inputs_it_cannot_model() -> None:
    """Too short a span, NaN samples and a carrier above the band return None (the envelope value stays)."""
    x = am_kick("saw", 50.0, 25.0, 0.30)
    a, b = ONSET + START_MS * SR // 1000, ONSET + END_MS * SR // 1000
    trend = (0.0, np.zeros(3), a / SR, (b - a) / SR)
    good = modulation._harmonic_am_fit(x, SR, a, b, 50.0, 25.0, 0.3, trend)
    assert good is not None
    assert good[0] == pytest.approx(25.0, abs=0.2)
    assert 100 * good[1] == pytest.approx(30.0, abs=2.0)
    assert modulation._harmonic_am_fit(x, SR, a, a + SR // 20, 50.0, 25.0, 0.3, trend) is None  # 50 ms
    bad = x.copy()
    bad[a + 100] = np.nan
    assert modulation._harmonic_am_fit(bad, SR, a, b, 50.0, 25.0, 0.3, trend) is None
    assert modulation._harmonic_am_fit(x, SR, a, b, 0.2 * SR, 25.0, 0.3, trend) is None
    noise = np.random.default_rng(0).standard_normal(len(x))
    assert modulation._harmonic_am_fit(noise, SR, a, b, 50.0, 25.0, 0.3, trend) is None  # poor fit
    # an unmodulated tail in noise 20 dB down: the modulation the fit finds is below what it leaves
    plain = make_kick(KickSpec(wave="saw", f_end=50.0, hold_ms=500, length_ms=700))
    hiss = np.random.default_rng(1).standard_normal(len(plain)) * 0.1 * np.std(plain[a:b])
    assert modulation._harmonic_am_fit(plain + hiss, SR, a, b, 50.0, 25.0, 0.3, trend) is None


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
