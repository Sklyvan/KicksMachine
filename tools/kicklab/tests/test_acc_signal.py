"""Acceptance tests for P2-ANA-011, 012, 013, 021 and 024 (loudness, envelope, segmentation, timing, stereo).

Every fixture is synthetic. Tolerances are the acceptance numbers from ``feature_list.json``.
"""

from __future__ import annotations

import warnings

import numpy as np
import pytest
from scipy.signal import resample_poly

from kicklab.audio import resample
from kicklab.features import loudness, segment, stereo, timing
from kicklab.tests.synth import SR, KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)

DB_FLOOR = loudness.DB_FLOOR


def _sine(freq: float, amp: float, seconds: float, sr: int, phase: float = 0.0) -> np.ndarray:
    t = np.arange(round(seconds * sr)) / sr
    return amp * np.sin(2 * np.pi * freq * t + phase)


# --------------------------------------------------------------------------- P2-ANA-011 loudness

AMP_MINUS_23 = 10 ** ((-23.0 + 3.01) / 20)  # a full-scale sine reads -3.01 LUFS (BS.1770)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
def test_minus_23_lufs_sine_within_0_2_lu(sr: int) -> None:
    """Acceptance: pytest synthetic -23 LUFS-calibrated sine is measured within 0.2 LU."""
    x = _sine(1000.0, AMP_MINUS_23, 5.0, sr)[:, None]
    feats = loudness.loudness_features(x, sr)
    assert feats["lufs_integrated"] == pytest.approx(-23.0, abs=0.2)
    assert feats["lufs_short_term_max"] == pytest.approx(-23.0, abs=0.2)
    assert feats["lufs_momentary_max"] == pytest.approx(-23.0, abs=0.2)


@pytest.mark.parametrize("sr", [44100, 96000])
def test_minus_23_lufs_sine_through_the_loader_resample(sr: int) -> None:
    """The analysis path decodes, resamples to 48 kHz (audio.resample) and measures there."""
    x = _sine(1000.0, AMP_MINUS_23, 5.0, sr)[:, None].astype(np.float32)
    at_48k = resample(x, sr, 48000)
    feats = loudness.loudness_features(at_48k, 48000)
    assert feats["lufs_integrated"] == pytest.approx(-23.0, abs=0.2)
    assert feats["lufs_short_term_max"] == pytest.approx(-23.0, abs=0.2)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
def test_true_peak_of_intersample_signal_within_0_3_db(sr: int) -> None:
    """Acceptance: true peak of a +3 dBFS intersample test signal measured within 0.3 dB.

    A sine at fs/4 with a 45 degree phase has samples at +-0.707 and a continuous peak of 1.0.
    Scaled so the samples peak at 0 dBFS the true peak is +3.01 dBTP.
    """
    x = _sine(sr / 4, 1.0, 1.0, sr, np.pi / 4)
    x = (x / np.abs(x).max())[:, None]
    feats = loudness.loudness_features(x, sr)
    assert feats["sample_peak_dbfs"] == pytest.approx(0.0, abs=0.01)
    assert feats["true_peak_dbtp"] == pytest.approx(3.01, abs=0.3)


def test_true_peak_of_a_plain_sine_equals_its_amplitude() -> None:
    feats = loudness.loudness_features(_sine(1000.0, 0.5, 1.0, SR)[:, None], SR)
    assert feats["true_peak_dbtp"] == pytest.approx(-6.02, abs=0.1)
    assert feats["true_peak_dbtp"] >= feats["sample_peak_dbfs"]


def test_short_term_window_is_zero_padded_for_files_under_three_seconds() -> None:
    """A 1 s sine fills a third of the 3 s window: short-term is 10 log10(3) below integrated."""
    x = _sine(1000.0, AMP_MINUS_23, 1.0, SR)[:, None]
    feats = loudness.loudness_features(x, SR)
    assert feats["lufs_integrated"] == pytest.approx(-23.0, abs=0.2)
    assert feats["lufs_momentary_max"] == pytest.approx(-23.0, abs=0.2)
    assert feats["lufs_short_term_max"] == pytest.approx(-23.0 - 10 * np.log10(3), abs=0.2)


def test_integrated_loudness_is_gated_but_short_term_max_is_not() -> None:
    """Silence after a -23 LUFS burst is dropped by the BS.1770 gates; short-term keeps the burst."""
    x = np.concatenate([_sine(1000.0, AMP_MINUS_23, 3.0, SR), np.zeros(3 * SR)])[:, None]
    feats = loudness.loudness_features(x, SR)
    # ungated, 3 s of burst over 6 s would read -26.0; the blocks straddling the edge cost 0.26 LU
    assert feats["lufs_integrated"] == pytest.approx(-23.0, abs=0.4)
    assert feats["lufs_short_term_max"] == pytest.approx(-23.0, abs=0.2)


def test_stereo_identical_channels_is_3_db_louder_than_mono() -> None:
    mono = _sine(1000.0, AMP_MINUS_23, 3.0, SR)
    one = loudness.loudness_features(mono[:, None], SR)["lufs_integrated"]
    both = loudness.loudness_features(np.column_stack([mono, mono]), SR)["lufs_integrated"]
    flat = loudness.loudness_features(mono, SR)["lufs_integrated"]  # 1-D input is one channel
    assert both - one == pytest.approx(3.01, abs=0.05)
    assert flat == pytest.approx(one, abs=1e-9)


def test_loudness_silent_input_gives_the_floor_everywhere() -> None:
    feats = loudness.loudness_features(np.zeros((SR, 2)), SR)
    for key in ("lufs_integrated", "lufs_short_term_max", "lufs_momentary_max", "true_peak_dbtp"):
        assert feats[key] == DB_FLOOR
    assert feats["sample_peak_dbfs"] == DB_FLOOR
    assert feats["crest_db"] == 0.0


def test_loudness_empty_and_very_short_input_do_not_raise() -> None:
    empty = loudness.loudness_features(np.zeros((0, 1)), SR)
    assert all(np.isfinite(v) for v in empty.values())
    assert empty["lufs_integrated"] == DB_FLOOR
    tiny = loudness.loudness_features(0.5 * np.ones((10, 1)), SR)
    assert all(np.isfinite(v) for v in tiny.values())
    assert tiny["sample_peak_dbfs"] == pytest.approx(-6.02, abs=0.01)


def test_loudness_nan_input_is_treated_as_silence_not_propagated() -> None:
    x = _sine(1000.0, AMP_MINUS_23, 2.0, SR)
    zeroed = x.copy()
    zeroed[[100, 200]] = 0.0
    expected = loudness.loudness_features(zeroed[:, None], SR)
    x[100] = np.nan
    x[200] = np.inf
    dirty = loudness.loudness_features(x[:, None], SR)
    assert all(np.isfinite(v) for v in dirty.values())
    assert dirty == pytest.approx(expected)


# --------------------------------------------------------------------------- P2-ANA-012 envelope


def _decay(
    freq: float, tau_ms: float, onset: int = 480, seconds: float = 1.0, phase: float = 0.3
) -> np.ndarray:
    t = np.arange(round(seconds * SR)) / SR
    x = np.sin(2 * np.pi * freq * t + phase) * np.exp(-t * 1000.0 / tau_ms)
    return np.concatenate([np.zeros(onset), x])


def test_hop_schedule_is_1_ms_for_50_ms_then_5_ms() -> None:
    """Acceptance: hop schedule asserted in test."""
    x = 0.5 * np.ones(SR)
    times, env = loudness.rms_envelope(x, SR, onset=0, max_ms=400)
    fine, coarse = times[times < 50.0], times[times >= 50.0]
    np.testing.assert_allclose(fine, np.arange(0.0, 50.0, 1.0))
    np.testing.assert_allclose(coarse, np.arange(50.0, 400.0, 5.0))
    assert loudness.ENV_FINE_HOP_MS == 1.0 and loudness.ENV_FINE_SPAN_MS == 50.0
    assert loudness.ENV_COARSE_HOP_MS == 5.0
    assert len(times) == len(env) == 50 + 70


def test_envelope_is_aligned_to_the_onset() -> None:
    x = np.concatenate([np.zeros(4800), 0.5 * np.ones(SR)])  # onset at 100 ms
    times, env = loudness.rms_envelope(x, SR, onset=4800, max_ms=100)
    assert times[0] == 0.0
    assert env[5] == pytest.approx(20 * np.log10(0.5), abs=0.01)


@pytest.mark.parametrize("tau_ms", [10.0, 20.0, 50.0, 100.0])
@pytest.mark.parametrize("freq", [500.0, 1000.0, 5000.0])
def test_exponential_decay_time_constant_within_3_percent(freq: float, tau_ms: float) -> None:
    """Acceptance: known exponential decay fixture recovers the time constant within 3 %."""
    times, env = loudness.rms_envelope(_decay(freq, tau_ms), SR, onset=480, max_ms=1000)
    assert loudness.fit_decay_tau_ms(times, env) == pytest.approx(tau_ms, rel=0.03)


def test_decay_time_constant_1_khz_tau_20_ms_is_not_the_4_percent_probe() -> None:
    """The evaluator probe that read 4.2 % off: fitting from the peak window includes the clipped start."""
    times, env = loudness.rms_envelope(_decay(1000.0, 20.0), SR, onset=480, max_ms=1000)
    assert abs(loudness.fit_decay_tau_ms(times, env) / 20.0 - 1.0) < 0.01


@pytest.mark.parametrize("phase", [0.0, 0.7, 1.9, 3.0])
def test_decay_time_constant_does_not_depend_on_the_carrier_phase(phase: float) -> None:
    times, env = loudness.rms_envelope(_decay(1000.0, 20.0, phase=phase), SR, onset=480, max_ms=1000)
    assert loudness.fit_decay_tau_ms(times, env) == pytest.approx(20.0, rel=0.03)


@pytest.mark.parametrize("tau_ms", [20.0, 50.0, 100.0])
def test_low_carrier_is_resolved_by_the_coarse_windows(tau_ms: float) -> None:
    """A 100 Hz carrier (period 10 ms) is only resolved by the 10 ms windows after 50 ms.

    With the 2 ms windows of the first 50 ms the dB envelope ripples with the carrier (5 to 12 %
    off), so the fit starts at 50 ms. A 10 ms decay leaves nothing to fit after 50 ms: not measurable.
    """
    times, env = loudness.rms_envelope(_decay(100.0, tau_ms), SR, onset=480, max_ms=1000)
    assert loudness.fit_decay_tau_ms(times, env, t_min_ms=50.0) == pytest.approx(tau_ms, rel=0.03)


def test_decay_fit_returns_nan_when_nothing_decays_or_nothing_to_fit() -> None:
    times, env = loudness.rms_envelope(0.5 * np.ones(SR), SR, onset=0, max_ms=300)
    assert np.isnan(loudness.fit_decay_tau_ms(times, env))  # flat: no point 3 dB below the peak
    times, env = loudness.rms_envelope(_decay(100.0, 10.0), SR, onset=480, max_ms=1000)
    assert np.isnan(loudness.fit_decay_tau_ms(times, env, t_min_ms=50.0))  # 10 ms decay is gone by 50 ms
    assert np.isnan(loudness.fit_decay_tau_ms(np.zeros(0), np.zeros(0)))


def test_envelope_edge_cases_do_not_raise() -> None:
    t, e = loudness.rms_envelope(np.zeros(0), SR, onset=0)
    assert len(t) == len(e) == 0
    t, e = loudness.rms_envelope(np.zeros(SR), SR, onset=0, max_ms=100)
    assert np.all(e == DB_FLOOR) and len(t) > 0
    t, e = loudness.rms_envelope(0.1 * np.ones(30), SR, onset=0)  # shorter than 1 ms
    assert len(t) == len(e) and np.all(np.isfinite(e))
    t, e = loudness.rms_envelope(0.1 * np.ones(1000), SR, onset=5000)  # onset past the end
    assert len(t) == len(e) == 0


@pytest.mark.parametrize("index", [500, 3000, 20000])
@pytest.mark.parametrize("bad", [np.nan, np.inf, -np.inf])
def test_one_non_finite_sample_does_not_poison_the_envelope(bad: float, index: int) -> None:
    """A NaN or inf sample is a dropout (zero): only the windows that contain it change."""
    x = _decay(1000.0, 20.0)
    _, clean = loudness.rms_envelope(x, SR, onset=480, max_ms=1000)
    dirty = x.copy()
    dirty[index] = bad
    times, env = loudness.rms_envelope(dirty, SR, onset=480, max_ms=1000)
    assert np.isfinite(env).all()
    assert np.count_nonzero(np.abs(env - clean) > 1e-3) <= 2  # the window is twice the hop
    assert loudness.fit_decay_tau_ms(times, env) == pytest.approx(20.0, rel=0.03)
    assert not np.isfinite(dirty[index])  # the input is left as it was


def test_frame_rms_is_finite_with_a_non_finite_sample() -> None:
    x = _decay(1000.0, 20.0)
    clean = segment.frame_rms_db(x, 240, 480)
    dirty = x.copy()
    dirty[3000] = np.nan
    env = segment.frame_rms_db(dirty, 240, 480)
    assert np.isfinite(env).all()
    assert np.count_nonzero(np.abs(env - clean) > 1e-3) <= 2


# --------------------------------------------------------------------------- P2-ANA-013 segmentation


def punch_tail_kick(
    punch_ms: float = 120.0,
    tok_ms: float = 10.0,
    ramp: str = "log",
    drive: float = 4.0,
    mode: str = "slope",
    tau_punch: float = 40.0,
    tau_tail: float = 200.0,
    step_db: float = -12.0,
    lead_ms: float = 10.0,
    seed: int = 0,
) -> np.ndarray:
    """Kick with a known tok and punch/tail boundary, built from the described physics.

    * tok: a ``tok_ms`` burst of broadband noise with 0.5 ms raised-cosine edges (the click);
    * punch: a harmonic-rich body (``tanh(drive * sin)``) whose pitch falls from 220 Hz to 55 Hz,
      ending exactly at ``punch_ms``; amplitude decays with ``tau_punch``;
    * tail: the settled 55 Hz body from ``punch_ms`` on, decaying more slowly (``tau_tail``);
      ``mode="step"`` instead keeps the punch level flat and drops it by ``step_db`` at the boundary.
    """
    n = int(0.7 * SR)
    ms = np.arange(n) / SR * 1000.0
    u = np.clip(ms / punch_ms, 0.0, 1.0)
    freq = 220.0 * (55.0 / 220.0) ** u if ramp == "log" else 220.0 + (55.0 - 220.0) * u
    phase = 2 * np.pi * np.cumsum(freq) / SR
    body = np.tanh(drive * np.sin(phase)) / np.tanh(drive) if drive else np.sin(phase)
    if mode == "slope":
        at_boundary = np.exp(-punch_ms / tau_punch)
        amp = np.where(
            ms < punch_ms, np.exp(-ms / tau_punch), at_boundary * np.exp(-(ms - punch_ms) / tau_tail)
        )
    else:
        amp = np.where(ms < punch_ms, 1.0, 10 ** (step_db / 20) * np.exp(-(ms - punch_ms) / tau_tail))
    y = 0.8 * body * amp
    k, edge = int(tok_ms * SR / 1000), int(0.0005 * SR)
    gate = np.ones(k)
    gate[:edge] = np.sin(np.linspace(0, np.pi / 2, edge)) ** 2
    gate[-edge:] = np.cos(np.linspace(0, np.pi / 2, edge)) ** 2
    y[:k] += 0.5 * np.random.default_rng(seed).standard_normal(k) * gate
    return np.concatenate([np.zeros(int(lead_ms * SR / 1000)), y])


def test_synthetic_kick_recovers_10_ms_tok_and_120_ms_boundary_within_5_ms() -> None:
    """Acceptance: synthetic kick with known 10 ms tok and 120 ms punch boundary recovered within 5 ms."""
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, tok_ms=10.0), SR)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    assert seg.boundary_knee_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("ramp", ["log", "lin"])
@pytest.mark.parametrize("drive", [0.0, 4.0])
@pytest.mark.parametrize("punch_ms", [80.0, 100.0, 120.0, 140.0, 160.0])
def test_boundary_is_recovered_across_punch_lengths_and_bodies(
    punch_ms: float, drive: float, ramp: str
) -> None:
    seg = segment.segment(punch_tail_kick(punch_ms=punch_ms, drive=drive, ramp=ramp), SR)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("punch_ms", [120.0, 140.0, 160.0])
def test_boundary_is_recovered_when_the_punch_level_steps_down_into_the_tail(punch_ms: float) -> None:
    seg = segment.segment(punch_tail_kick(punch_ms=punch_ms, mode="step"), SR)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("tok_ms", [6.0, 10.0, 15.0, 20.0])
def test_tok_length_of_a_gated_noise_burst(tok_ms: float) -> None:
    """Acceptance: known 10 ms tok within 5 ms; other burst lengths are checked the same way."""
    seg = segment.segment(punch_tail_kick(tok_ms=tok_ms), SR)
    assert seg.tok_ms == pytest.approx(tok_ms, abs=5.0)
    assert seg.tok_contrast_db > 20


def test_boundary_never_precedes_the_tok_and_stays_inside_the_useful_length() -> None:
    for punch_ms in (40.0, 120.0):
        seg = segment.segment(punch_tail_kick(punch_ms=punch_ms), SR)
        assert seg.tok_ms <= seg.boundary_ms <= seg.useful_ms


# Fixture families added after the PR #19 evaluation: the boundary must not depend on how large the
# amplitude knee is. Every fixture below keeps the 5 ms acceptance tolerance.


@pytest.mark.parametrize(
    "step_db", [0.0, -1.0, -2.0, -3.0, -4.0, -6.0, -8.0, -10.0, -12.0, -14.0, -16.0, -18.0, -20.0, -24.0]
)
def test_boundary_does_not_depend_on_the_size_of_the_level_step(step_db: float) -> None:
    """A flat punch that steps down by 0 to 24 dB into the tail: the sweep end marks the boundary."""
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, mode="step", step_db=step_db), SR)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("tau_punch", [20.0, 25.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 100.0, 150.0])
def test_boundary_does_not_depend_on_the_punch_decay_rate(tau_punch: float) -> None:
    """Two-slope envelope whose knee goes from sharp (tau 20 ms) to faint (tau 150 against 200 ms)."""
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, tau_punch=tau_punch, tau_tail=200.0), SR)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("tau", [40.0, 100.0, 200.0, 400.0])
def test_boundary_when_punch_and_tail_decay_at_the_same_rate(tau: float) -> None:
    """No amplitude knee at all: only the end of the pitch sweep marks the boundary."""
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, tau_punch=tau, tau_tail=tau), SR)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize(
    "kwargs",
    [
        {"mode": "step", "step_db": 0.0},
        {"mode": "step", "step_db": -3.0},
        {"mode": "step", "step_db": -12.0},
        {"mode": "step", "step_db": -20.0},
        {"tau_punch": 200.0},
        {"tau_punch": 100.0, "ramp": "lin"},
        {"tau_punch": 100.0, "drive": 0.0},
        {"mode": "step", "step_db": 0.0, "ramp": "lin", "drive": 0.0},
    ],
    ids=[
        "step0",
        "step-3",
        "step-12",
        "step-20",
        "equal_tau",
        "lin_ramp_slow_punch",
        "sine_slow_punch",
        "step0_lin_sine",
    ],
)
@pytest.mark.parametrize("punch_ms", [80.0, 100.0, 120.0, 140.0, 160.0])
def test_boundary_families_across_punch_lengths(punch_ms: float, kwargs: dict) -> None:
    seg = segment.segment(punch_tail_kick(punch_ms=punch_ms, **kwargs), SR)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("index", [3000, 12000, 30000])
@pytest.mark.parametrize("bad", [np.nan, np.inf, -np.inf])
def test_one_non_finite_sample_does_not_move_tok_or_boundary(bad: float, index: int) -> None:
    """One NaN or inf sample (inside the punch, the early tail or the late tail) is a dropout, not a cue."""
    x = punch_tail_kick(punch_ms=120.0, tok_ms=10.0)
    x[index] = bad
    seg = segment.segment(x, SR)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    assert seg.gate_type == "natural_decay"
    assert seg.onset == pytest.approx(480, abs=48)


@pytest.mark.parametrize("dc", [0.01, -0.01, 0.05, 1e-4])
@pytest.mark.parametrize("kwargs", [{}, {"mode": "step", "step_db": 0.0}], ids=["slope", "step0"])
def test_a_dc_offset_does_not_move_onset_tok_or_boundary(kwargs: dict, dc: float) -> None:
    """A constant offset (measurable in the silent lead) changes nothing."""
    clean = segment.segment(punch_tail_kick(punch_ms=120.0, **kwargs), SR)
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, **kwargs) + dc, SR)
    assert seg.onset == clean.onset
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    assert seg.gate_type == clean.gate_type
    assert seg.useful_ms == pytest.approx(clean.useful_ms, abs=5.0)


@pytest.mark.parametrize("dc", [0.01, -0.01, 0.05])
@pytest.mark.parametrize(
    "kwargs",
    [{}, {"mode": "step", "step_db": 0.0}, {"mode": "step", "step_db": -20.0}, {"tau_punch": 200.0}],
    ids=["slope", "step0", "step-20", "equal_tau"],
)
def test_a_dc_offset_in_a_file_without_a_silent_lead_does_not_move_the_boundary(
    kwargs: dict, dc: float
) -> None:
    """No silence to measure the offset on: it is read as the whole-cycle mean of the end of the tail."""
    clean = segment.segment(punch_tail_kick(punch_ms=120.0, lead_ms=0.0, **kwargs), SR)
    seg = segment.segment(punch_tail_kick(punch_ms=120.0, lead_ms=0.0, **kwargs) + dc, SR)
    assert seg.onset == 0
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    assert seg.gate_type == clean.gate_type
    assert seg.useful_ms == pytest.approx(clean.useful_ms, abs=5.0)


def test_sanitise_reads_the_offset_of_a_file_without_silence_only_when_it_is_stable() -> None:
    """Whole-cycle mean of the end: an offset is found, a decaying tone or noise without one is left alone."""
    tight = punch_tail_kick(lead_ms=0.0)
    for dc in (0.01, -0.05, 0.1):
        removed = (tight + dc) - segment.sanitise(tight + dc, SR)
        assert np.ptp(removed) < 1e-12  # one constant for the whole file
        assert removed[0] == pytest.approx(dc, abs=2e-3)
    rng = np.random.default_rng(0)
    for x in (
        tight,
        make_kick(KickSpec(lead_ms=0.0, hold_ms=600, length_ms=400, wave="saw"))[1:],
        make_kick(KickSpec(lead_ms=0.0, hold_ms=100, release_ms=600, length_ms=500, wave="square"))[1:],
        0.3 * rng.standard_normal(SR // 2),
        0.3 * np.sin(np.arange(200) * 0.2) + 0.1,  # 4 ms: too short to tell
    ):
        assert np.array_equal(segment.sanitise(x, SR), x)


def test_sanitise_does_not_take_a_clipped_plateau_for_an_offset() -> None:
    """A file that starts or ends on the flat top of a clipped wave has no silent stretch there."""
    t = np.arange(int(0.4 * SR)) / SR
    square = 0.8 * np.sign(np.cos(2 * np.pi * 40.0 * t)) * np.exp(-t / 0.2)  # starts on a 6 ms plateau
    assert np.array_equal(segment.sanitise(square, SR), square)
    held = np.concatenate(
        [0.5 * np.sin(2 * np.pi * 50.0 * t), np.full(int(0.05 * SR), 0.5)]
    )  # ends at the top
    assert np.array_equal(segment.sanitise(held, SR), held)


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize(
    "kwargs",
    [{}, {"mode": "step", "step_db": 0.0}, {"mode": "step", "step_db": -20.0}, {"tau_punch": 200.0}],
    ids=["slope", "step0", "step-20", "equal_tau"],
)
def test_boundary_families_at_other_sample_rates(kwargs: dict, sr: int) -> None:
    x = resample(punch_tail_kick(punch_ms=120.0, **kwargs), SR, sr).ravel().astype(np.float64)
    seg = segment.segment(x, sr)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("seed", [1, 2, 3])
@pytest.mark.parametrize("lead_ms", [0.0, 1.0, 50.0])
def test_boundary_families_do_not_depend_on_the_noise_seed_or_the_lead(lead_ms: float, seed: int) -> None:
    for kwargs in ({}, {"mode": "step", "step_db": -3.0}, {"tau_punch": 200.0}):
        seg = segment.segment(punch_tail_kick(punch_ms=120.0, lead_ms=lead_ms, seed=seed, **kwargs), SR)
        assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


def _steady_two_slope(knee_ms: float, tau_punch: float = 40.0, tau_tail: float = 200.0) -> np.ndarray:
    """Steady 55 Hz body (no pitch sweep) with a two-slope envelope: only the envelope knee is a cue."""
    ms = np.arange(int(0.7 * SR)) / SR * 1000.0
    at_knee = np.exp(-knee_ms / tau_punch)
    amp = np.where(ms < knee_ms, np.exp(-ms / tau_punch), at_knee * np.exp(-(ms - knee_ms) / tau_tail))
    body = np.tanh(4.0 * np.sin(2 * np.pi * 55.0 * ms / 1000.0)) / np.tanh(4.0)
    return np.concatenate([np.zeros(480), 0.8 * body * amp])


@pytest.mark.parametrize("knee_ms", [100.0, 120.0, 140.0])
def test_envelope_knee_alone_still_marks_the_boundary_without_a_pitch_sweep(knee_ms: float) -> None:
    """The sweep cue must not be required: a steady tone with a clear knee is cut at the knee."""
    seg = segment.segment(_steady_two_slope(knee_ms), SR)
    assert seg.boundary_ms == pytest.approx(knee_ms, abs=5.0)
    assert seg.boundary_knee_ms == pytest.approx(knee_ms, abs=5.0)


def _steady_level_drop(
    drop_ms: float = 120.0,
    step_db: float = -12.0,
    freq: float = 55.0,
    drive: float = 4.0,
    phase: float = 0.0,
    tau_punch: float | None = None,
    tau_tail: float = 200.0,
) -> np.ndarray:
    """Steady tone (no pitch sweep) whose level drops by ``step_db`` at ``drop_ms``: a gated punch layer.

    The punch is flat (or decays with ``tau_punch``), the tail decays with ``tau_tail``. Without a
    sweep the level drop is the only cue of the boundary.
    """
    ms = np.arange(int(0.7 * SR)) / SR * 1000.0
    angle = 2 * np.pi * freq * ms / 1000.0 + phase
    body = np.tanh(drive * np.sin(angle)) / np.tanh(drive) if drive else np.sin(angle)
    punch = np.ones_like(ms) if tau_punch is None else np.exp(-ms / tau_punch)
    at_drop = 1.0 if tau_punch is None else np.exp(-drop_ms / tau_punch)
    tail = at_drop * 10 ** (step_db / 20) * np.exp(-(ms - drop_ms) / tau_tail)
    return np.concatenate([np.zeros(480), 0.8 * body * np.where(ms < drop_ms, punch, tail)])


@pytest.mark.parametrize("step_db", [-2.0, -3.0, -4.0, -6.0, -8.0, -12.0, -16.0, -20.0, -24.0])
def test_level_drop_alone_marks_the_boundary_without_a_pitch_sweep(step_db: float) -> None:
    """Was a known miss (D-180, plateau, step, decay): the drop of a gated punch layer is the boundary."""
    seg = segment.segment(_steady_level_drop(120.0, step_db), SR)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    assert seg.boundary_knee_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("drop_ms", [80.0, 100.0, 140.0, 160.0, 200.0])
@pytest.mark.parametrize("step_db", [-3.0, -6.0, -20.0])
def test_level_drop_boundary_across_punch_lengths(step_db: float, drop_ms: float) -> None:
    seg = segment.segment(_steady_level_drop(drop_ms, step_db), SR)
    assert seg.boundary_ms == pytest.approx(drop_ms, abs=5.0)


@pytest.mark.parametrize("phase", [0.0, 1.0, 2.0])
@pytest.mark.parametrize("drive", [0.0, 4.0])
@pytest.mark.parametrize("freq", [45.0, 55.0, 70.0])
def test_level_drop_boundary_across_tones_and_phases(freq: float, drive: float, phase: float) -> None:
    """The envelope ripple of a low tone (window shorter than a cycle) must not move the drop."""
    for step_db in (-3.0, -12.0):
        seg = segment.segment(_steady_level_drop(120.0, step_db, freq=freq, drive=drive, phase=phase), SR)
        assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("tau_punch", [60.0, 100.0, 300.0])
@pytest.mark.parametrize("step_db", [-3.0, -6.0, -12.0])
def test_level_drop_after_a_decaying_punch(step_db: float, tau_punch: float) -> None:
    seg = segment.segment(_steady_level_drop(120.0, step_db, tau_punch=tau_punch), SR)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


def _drop_of(x: np.ndarray) -> tuple[float, float, float]:
    """The level drop that :func:`segment.segment` reads on ``x``."""
    seg = segment.segment(x, SR)
    lim = min(segment.BOUNDARY_MAX_MS, seg.useful_ms)
    t, env, share = segment.drop_envelope(x, SR, seg.onset)
    sel = (t >= max(segment.KNEE_STEP_MIN_MS, seg.tok_ms + segment.KNEE_STEP_WIN_MS / 2)) & (t <= lim)
    return segment.level_drop(t[sel], env[sel], share, segment.KNEE_MAX_REL * lim)


@pytest.mark.parametrize(
    "x",
    [
        _steady_two_slope(120.0),
        _steady_two_slope(120.0, tau_punch=100.0, tau_tail=100.0),
        make_kick(KickSpec(wave="tanh", hold_ms=300, release_ms=150)),
        make_kick(KickSpec(wave="sine", hold_ms=150, release_ms=2, length_ms=400)),
        make_kick(KickSpec(wave="saw", f_start=40.0, f_end=40.0, hold_ms=0, release_ms=500)),
        make_kick(KickSpec(wave="saw", f_start=300.0, f_end=55.0, tau_ms=10.0, hold_ms=0, release_ms=500)),
        make_kick(KickSpec(wave="sine", f_start=300.0, f_end=45.0, tau_ms=20.0, hold_ms=0, release_ms=500)),
        make_kick(KickSpec(wave="tanh", am_rate=25.0, am_depth_db=6.0, hold_ms=350, length_ms=700)),
        make_kick(KickSpec(wave="tanh", am_rate=12.0, am_depth_db=12.0, hold_ms=350, length_ms=700)),
        make_kick(KickSpec(wave="tanh", retrigger_ms=93.75, retrigger_level=1.0, hold_ms=350, length_ms=700)),
        punch_tail_kick(tok_ms=20.0),
        punch_tail_kick(tau_punch=20.0),
        punch_tail_kick(mode="step", step_db=0.0),
    ],
    ids=[
        "two_slope",
        "plain_decay",
        "hold_release",
        "hard_cut",
        "saw_40hz_ripple",
        "saw_fast_sweep",
        "sine_sweep_to_45hz",
        "am_25hz_6db",
        "am_12hz_12db",
        "retrigger",
        "tok_20ms",
        "sharp_knee",
        "flat_then_decay",
    ],
)
def test_level_drop_is_not_reported_for_envelopes_without_one(x: np.ndarray) -> None:
    """Two slopes, a decay, a hold with a release, envelope ripple, AM and a tok are not level drops."""
    _, drop_db, resid_db = _drop_of(x)
    assert not segment.is_clear_drop(drop_db, resid_db)


@pytest.mark.parametrize("step_db", [-1.0, -3.0, -12.0, -24.0])
def test_level_drop_reads_the_size_and_time_of_the_drop(step_db: float) -> None:
    """The mix model is exact for a step of any size: no late bias on a large drop."""
    when, drop_db, resid_db = _drop_of(_steady_level_drop(120.0, step_db))
    assert when == pytest.approx(120.0, abs=3.0)
    assert drop_db == pytest.approx(-step_db, abs=0.25)
    assert segment.is_clear_drop(drop_db, resid_db)


def test_level_drop_edge_cases_do_not_raise() -> None:
    for x in (np.zeros(SR // 2), 0.3 * np.sin(np.arange(200) * 0.2), np.array([0.5]), np.zeros(0)):
        t, env, share = segment.drop_envelope(x, SR, 0)
        when, drop_db, resid_db = segment.level_drop(t, env, share, 100.0)
        assert np.isfinite(when) and np.isfinite(resid_db)
        assert not segment.is_clear_drop(drop_db, resid_db)
    t, env, share = segment.drop_envelope(_steady_level_drop(120.0, -12.0), SR, 480)
    assert segment.level_drop(t[:20], env[:20], share, 100.0)[1] == 0.0  # no break leaves 8 frames a side
    assert segment.level_drop(t, env, share, 0.0)[1] == 0.0  # no break early enough


def test_sweep_end_reports_no_clear_sweep_for_a_steady_tone() -> None:
    """A steady decaying tone has no sweep end: the phase track is a straight line (clarity 0)."""
    x = _natural(55.0, 200.0)
    found = segment.sweep_end(x, SR, 480, 15.0, 500.0)
    assert not found.clear
    assert found.clarity_rad < segment.SWEEP_CLEAR_RAD / 10


@pytest.mark.parametrize("gate", [(300.0, 150.0), (150.0, 2.0), (0.0, 500.0)], ids=["fade", "cut", "decay"])
@pytest.mark.parametrize("click", [True, False])
@pytest.mark.parametrize("f_end", [45.0, 55.0, 70.0])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_a_steady_tone_never_has_a_sweep_end(
    wave: str, f_end: float, click: bool, gate: tuple[float, float]
) -> None:
    """No sweep at all, whatever the wave, the gate and the click: the cue must stay silent.

    The filtered views of the body bend the phase of a steady tone by up to 0.015 rad after the
    onset, which once read as a sweep end; a clean raw track now settles the question.
    """
    spec = KickSpec(wave=wave, f_start=f_end, f_end=f_end, hold_ms=gate[0], release_ms=gate[1], click=click)
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    found = segment.sweep_end(
        x, SR, seg.onset, seg.tok_ms + segment.SWEEP_MARGIN_MS, min(500.0, seg.useful_ms)
    )
    assert not found.clear


@pytest.mark.parametrize("level", [1e-3, 3e-3])
@pytest.mark.parametrize("seed", [0, 1, 2])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_a_noisy_steady_tone_has_no_sweep_end_either(wave: str, seed: int, level: float) -> None:
    """With noise the raw track is unusable and the filtered ones decide: still no sweep end."""
    spec = KickSpec(wave=wave, f_start=55.0, f_end=55.0, hold_ms=0.0, release_ms=500.0, seed=seed)
    x = make_kick(spec)
    x = x + level * np.random.default_rng(seed).standard_normal(len(x))
    seg = segment.segment(x, SR)
    found = segment.sweep_end(
        x, SR, seg.onset, seg.tok_ms + segment.SWEEP_MARGIN_MS, min(500.0, seg.useful_ms)
    )
    assert not found.clear


@pytest.mark.parametrize("level", [1e-3, 3e-3])
@pytest.mark.parametrize("seed", [0, 1, 2])
@pytest.mark.parametrize(
    "kwargs",
    [{}, {"mode": "step", "step_db": 0.0}, {"mode": "step", "step_db": -20.0}, {"tau_punch": 200.0}],
    ids=["slope", "step0", "step-20", "equal_tau"],
)
def test_boundary_families_with_gaussian_noise_at_minus_60_and_minus_50_dbfs(
    kwargs: dict, seed: int, level: float
) -> None:
    """Noise adds crossings to the raw track; the low-passed track still shows the sweep end."""
    x = punch_tail_kick(punch_ms=120.0, **kwargs)
    x = x + level * np.random.default_rng(seed).standard_normal(len(x))
    seg = segment.segment(x, SR)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("punch_ms", [80.0, 120.0, 160.0])
@pytest.mark.parametrize("ramp", ["log", "lin"])
def test_sweep_end_finds_the_end_of_the_pitch_ramp_within_2_ms(ramp: str, punch_ms: float) -> None:
    """The phase kink itself (no amplitude cue: flat level, 0 dB step) lands within 2 ms."""
    x = punch_tail_kick(punch_ms=punch_ms, mode="step", step_db=0.0, ramp=ramp)
    found = segment.sweep_end(x, SR, 480, 15.0, 500.0)
    assert found.time_ms == pytest.approx(punch_ms, abs=2.0)
    assert found.clear
    assert found.fit_rms_rad <= segment.SWEEP_CLEAR_RAD  # the raw track is clean


def test_a_sweep_that_is_still_running_at_the_end_of_the_range_is_not_a_sweep_end() -> None:
    """No kink inside the searched range: a smooth curve explains the phase as well as a kink does."""
    x = punch_tail_kick(punch_ms=400.0, mode="step", step_db=0.0)
    assert not segment.sweep_end(x, SR, 480, 15.0, 200.0).clear


@pytest.mark.parametrize("punch_ms", [40.0, 60.0, 200.0, 250.0])
@pytest.mark.parametrize(
    "kwargs", [{}, {"mode": "step", "step_db": 0.0}, {"mode": "step"}], ids=["slope", "step0", "step-12"]
)
def test_boundary_of_short_and_long_punches(kwargs: dict, punch_ms: float) -> None:
    seg = segment.segment(punch_tail_kick(punch_ms=punch_ms, **kwargs), SR)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


def test_boundary_of_a_punch_that_has_decayed_55_db_at_its_end() -> None:
    """Was a known miss (D-180): the knee sits 55 dB down, the sweep end is still plain in the phase."""
    seg = segment.segment(punch_tail_kick(punch_ms=160.0, tau_punch=25.0), SR)
    assert seg.boundary_ms == pytest.approx(160.0, abs=5.0)


def test_sweep_end_edge_cases_do_not_raise() -> None:
    for x in (np.zeros(SR // 2), 0.3 * np.sin(np.arange(200) * 0.2), np.array([0.5]), np.zeros(0)):
        found = segment.sweep_end(x, SR, 0, 15.0, 500.0)
        assert np.isnan(found.time_ms) and found.clarity_rad == 0.0 and not found.clear


def test_sanitise_removes_non_finite_samples_and_a_lead_offset_only() -> None:
    x = punch_tail_kick()
    assert np.array_equal(segment.sanitise(x, SR), x)  # a clean file is returned unchanged
    bad = x + 0.01
    bad[100] = np.nan
    bad[20000] = np.inf
    clean = segment.sanitise(bad, SR)
    assert np.isfinite(clean).all() and len(clean) == len(x)
    assert np.abs(clean[:480]).max() < 1e-9
    assert np.abs(np.delete(clean - x, [100, 20000])).max() < 1e-9
    tight = punch_tail_kick(lead_ms=0.0)  # no silent stretch: nothing to measure the offset on
    assert np.array_equal(segment.sanitise(tight, SR), tight)


# The families again where the level step lands just before a zero crossing of the body (the punch
# lengths below) and at the three sample rates. A polyphase resampler rings at a large step and adds
# a pair of crossings there, and noise makes the raw crossings unusable: in both cases the answer
# comes from the limited, low-passed track, which must not smear the loud punch across the step.

PHASE_SCAN_MS = [96.0, 100.0, 104.0, 108.0, 138.0, 142.0, 150.0, 174.0, 188.0, 192.0]


def _at_rate(x: np.ndarray, sr: int) -> np.ndarray:
    """``x`` (48 kHz) at ``sr`` through a polyphase resampler, which rings at a level step."""
    return x if sr == SR else resample_poly(x, sr, SR)


def _with_noise(x: np.ndarray, level: float = 1e-3) -> np.ndarray:
    """``x`` plus broadband Gaussian noise (default -60 dBFS RMS) over the whole file, lead included."""
    return x + level * np.random.default_rng(7).standard_normal(len(x))


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize("step_db", [-20.0, -24.0])
@pytest.mark.parametrize("punch_ms", PHASE_SCAN_MS)
def test_large_level_step_at_any_phase_of_the_body_after_resampling(
    punch_ms: float, step_db: float, sr: int
) -> None:
    seg = segment.segment(_at_rate(punch_tail_kick(punch_ms=punch_ms, mode="step", step_db=step_db), sr), sr)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("step_db", [-12.0, -20.0, -24.0])
@pytest.mark.parametrize("punch_ms", PHASE_SCAN_MS)
def test_large_level_step_at_any_phase_with_noise_at_minus_60_dbfs(punch_ms: float, step_db: float) -> None:
    seg = segment.segment(_with_noise(punch_tail_kick(punch_ms=punch_ms, mode="step", step_db=step_db)), SR)
    assert seg.boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize("punch_ms", PHASE_SCAN_MS)
def test_20_db_level_step_with_noise_at_other_sample_rates(punch_ms: float, sr: int) -> None:
    x = _with_noise(_at_rate(punch_tail_kick(punch_ms=punch_ms, mode="step", step_db=-20.0), sr))
    assert segment.segment(x, sr).boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize(
    "kwargs", [{"tau_punch": 100.0}, {"tau_punch": 200.0}], ids=["slow_punch", "equal_tau_200"]
)
@pytest.mark.parametrize("punch_ms", [80.0, 92.0, 102.0, 120.0, 132.0, 160.0, 198.0])
def test_faint_or_absent_knee_with_noise_at_minus_60_dbfs(punch_ms: float, kwargs: dict, sr: int) -> None:
    x = _with_noise(_at_rate(punch_tail_kick(punch_ms=punch_ms, **kwargs), sr))
    assert segment.segment(x, sr).boundary_ms == pytest.approx(punch_ms, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("punch_ms", [80.0, 102.0, 120.0, 132.0, 156.0, 174.0, 198.0])
def test_sharp_knee_with_noise_at_minus_60_dbfs(punch_ms: float, sr: int) -> None:
    """The default two-slope kick: by 156 ms the punch is 34 dB down and the phase track is noisy.

    At 44.1 kHz and 156 ms the fine scan of the noisy track has two minima a cycle apart and the
    later one is the lower: the answer is not sharp, so it must not count and the knee decides.
    """
    x = _with_noise(_at_rate(punch_tail_kick(punch_ms=punch_ms), sr))
    assert segment.segment(x, sr).boundary_ms == pytest.approx(punch_ms, abs=5.0)


def test_sweep_end_reports_how_sharp_its_answer_is() -> None:
    """A clean kink is pinned to under a millisecond; a steady tone fits a break anywhere."""
    kink = segment.sweep_end(punch_tail_kick(mode="step", step_db=0.0), SR, 480, 16.0, 500.0)
    assert kink.clear and kink.width_ms <= 1.0
    steady = segment.sweep_end(_natural(55.0, 200.0), SR, 480, 16.0, 500.0)
    assert not steady.clear and steady.width_ms > segment.SWEEP_MAX_WIDTH_MS
    x = _with_noise(_at_rate(punch_tail_kick(punch_ms=156.0), 44100))
    onset = segment.find_onset(x)
    noisy = segment.sweep_end(x, 44100, onset, 16.0, 500.0)
    assert not noisy.clear and noisy.width_ms > segment.SWEEP_MAX_WIDTH_MS  # two minima a cycle apart


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("punch_ms", [80.0, 92.0, 102.0, 110.0, 120.0])
def test_no_knee_and_a_tone_that_sinks_into_the_noise_floor(punch_ms: float, sr: int) -> None:
    """Punch and tail decay with tau 40 ms: the tone is under the -60 dBFS noise from about 270 ms on.

    The crossings after that are noise, so the range of the sweep search must end where the
    limiter is no longer held by the tone. Punches longer than about 122 ms are a known miss of
    this family (not asserted): fewer than 150 ms of tone are left after the boundary, the phase
    track is too noisy for a clear answer and the envelope has no knee to fall back on.
    """
    x = _with_noise(_at_rate(punch_tail_kick(punch_ms=punch_ms, tau_punch=40.0, tau_tail=40.0), sr))
    assert segment.segment(x, sr).boundary_ms == pytest.approx(punch_ms, abs=5.0)


def test_hard_limit_keeps_the_crossings_and_drops_the_level() -> None:
    """The limited track of a body does not change when the level steps, decays or is scaled."""
    body = punch_tail_kick(mode="step", step_db=0.0, lead_ms=0.0)[int(0.02 * SR) :]  # after the tok
    ms = np.arange(len(body)) / SR * 1000.0
    reference = segment.hard_limit(body)
    assert set(np.unique(np.round(reference, 12))) >= {-1.0, 1.0} and np.abs(reference).max() <= 1.0
    for gain in (0.01, np.where(ms < 100.0, 1.0, 0.06)):
        assert np.allclose(segment.hard_limit(gain * body), reference, atol=1e-9)
    assert np.allclose(segment.hard_limit(np.exp(-ms / 40.0) * body), reference, atol=2e-3)
    assert np.array_equal(segment.hard_limit(np.zeros(8)), np.zeros(8))  # silence is not a tone
    assert len(segment.hard_limit(np.zeros(0))) == 0


def test_hard_limit_places_a_crossing_to_a_fraction_of_a_sample() -> None:
    """Area sampling: the mean of the limited samples around a crossing gives its sub-sample time."""
    for frac in (0.0, 0.1, 0.3, 0.5, 0.7, 0.9):  # 0.0: sample 7 is exactly zero
        ramp = np.arange(-8, 8) + 1.0 - frac  # crosses zero ``frac`` of the way from sample 7 to sample 8
        for sign in (1.0, -1.0):
            limited = segment.hard_limit(sign * ramp)
            assert 7.5 - 0.5 * sign * limited.sum() == pytest.approx(7.0 + frac, abs=1e-9)
    gap = segment.hard_limit(np.array([-0.5, -0.2, 0.0, 0.0, 0.0, 0.3, 0.6]))  # silence between two halves
    assert np.array_equal(gap, [-1.0, -1.0, 0.0, 0.0, 0.0, 1.0, 1.0])


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("gone_ms", [150.0, 250.0, 400.0])
def test_capture_ends_where_a_tone_gives_way_to_noise(gone_ms: float, sr: int) -> None:
    """Tone until ``gone_ms`` then noise only, both at any level: the range ends within 15 ms of it."""
    ms = np.arange(int(0.6 * sr)) / sr * 1000.0
    tone = 0.02 * np.sin(2 * np.pi * 55.0 * ms / 1000.0) * (ms < gone_ms)
    x = tone + 1e-3 * np.random.default_rng(3).standard_normal(len(ms))
    track = segment.limited_track(x, sr)
    assert segment.capture_end_ms(track, sr, 15.0, 500.0) == pytest.approx(gone_ms, abs=15.0)
    held = segment.limited_track(np.sin(2 * np.pi * 55.0 * ms / 1000.0), sr)
    assert segment.capture_end_ms(held, sr, 15.0, 500.0) == 500.0  # a tone to the end: the whole range
    for seed in range(8):  # noise alone never holds the limiter, edges of the track included
        noise = segment.limited_track(np.random.default_rng(seed).standard_normal(len(ms)), sr)
        assert np.abs(noise).max() < 0.7
        assert segment.capture_end_ms(noise, sr, 15.0, 500.0) == 15.0
    assert len(segment.limited_track(np.zeros(0), sr)) == 0


@pytest.mark.parametrize("glitch_ms", [300.0, 350.0, 400.0, 450.0])
@pytest.mark.parametrize(
    "kwargs",
    [{"tau_punch": 100.0}, {"tau_punch": 200.0}, {"mode": "step", "step_db": 0.0}],
    ids=["slow_punch", "equal_tau", "step0"],
)
def test_one_pair_of_spurious_crossings_far_from_the_sweep_end_does_not_hide_it(
    kwargs: dict, glitch_ms: float
) -> None:
    """One sample of the other sign in the quiet tail adds two crossings to the raw track.

    The coarse scan can then land on the glitch, where the track looks like a clean steady tone.
    Clean near the answer is not clean over the whole range, so the limited track decides.
    """
    x = punch_tail_kick(**kwargs)
    start = 480 + int(glitch_ms * SR / 1000)
    k = start + int(np.argmax(np.abs(x[start : start + int(0.02 * SR)])))  # the top of a half cycle
    x[k] = -x[k]
    found = segment.sweep_end(x, SR, 480, 16.0, 500.0)
    assert found.clear
    assert found.time_ms == pytest.approx(120.0, abs=2.0)
    assert segment.segment(x, SR).boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize(
    "step_db", [0.0, -1.0, -2.0, -3.0, -4.0, -6.0, -8.0, -10.0, -14.0, -16.0, -18.0, -20.0, -24.0]
)
def test_level_step_sizes_at_other_sample_rates(step_db: float, sr: int) -> None:
    seg = segment.segment(_at_rate(punch_tail_kick(mode="step", step_db=step_db), sr), sr)
    assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize(
    "kwargs",
    [{"tau_punch": tau} for tau in (20.0, 30.0, 60.0, 80.0, 100.0, 150.0)]
    + [{"tau_punch": tau, "tau_tail": tau} for tau in (40.0, 100.0, 400.0)],
    ids=lambda kw: "_".join(f"{k}{v:g}" for k, v in kw.items()),
)
def test_punch_decay_rates_at_other_sample_rates(kwargs: dict, sr: int) -> None:
    seg = segment.segment(_at_rate(punch_tail_kick(**kwargs), sr), sr)
    assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize(
    "kwargs",
    [{}, {"mode": "step", "step_db": 0.0}, {"mode": "step", "step_db": -20.0}, {"tau_punch": 200.0}],
    ids=["slope", "step0", "step-20", "equal_tau"],
)
def test_non_finite_sample_and_dc_offset_at_other_sample_rates(kwargs: dict, sr: int) -> None:
    x = _at_rate(punch_tail_kick(**kwargs), sr)
    for index_ms, dc in ((62.5, 0.0), (250.0, 0.0), (625.0, 0.0), (250.0, 0.01), (250.0, -0.05)):
        y = x + dc
        y[int(index_ms * sr / 1000)] = np.nan
        seg = segment.segment(y, sr)
        assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
        assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)
    for dc in (0.01, -0.01):
        seg = segment.segment(x + dc, sr)
        assert seg.tok_ms == pytest.approx(10.0, abs=5.0)
        assert seg.boundary_ms == pytest.approx(120.0, abs=5.0)


def _natural(freq: float, tau_ms: float, seconds: float = 0.8) -> np.ndarray:
    t = np.arange(round(seconds * SR)) / SR
    return np.concatenate([np.zeros(480), np.sin(2 * np.pi * freq * t) * np.exp(-t * 1000.0 / tau_ms)])


@pytest.mark.parametrize(
    "x",
    [
        make_kick(KickSpec(wave="sine", hold_ms=300, release_ms=4, length_ms=500)),
        make_kick(KickSpec(wave="tanh", hold_ms=150, release_ms=2, length_ms=400, f_end=60)),
    ],
    ids=["sine_hold300_release4", "tanh_hold150_release2"],
)
def test_hard_cut_gate_is_classified_as_hard_cut(x: np.ndarray) -> None:
    """Acceptance: hard-cut gate classified as hard cut (two fixtures)."""
    seg = segment.segment(x, SR)
    assert seg.gate_type == "hard_cut"
    assert seg.release_slope_db_ms >= segment.HARD_CUT_DB_PER_MS


@pytest.mark.parametrize(
    "x",
    [
        _natural(55.0, 100.0),  # 87 dB per second
        np.concatenate(
            [np.zeros(480), make_kick(KickSpec(wave="sine", hold_ms=0, release_ms=500, length_ms=600))]
        ),
    ],
    ids=["exp_decay_55hz", "pitch_fall_then_linear_db_release"],
)
def test_natural_decay_is_classified_as_natural(x: np.ndarray) -> None:
    """Acceptance: natural decay classified as natural (two fixtures)."""
    seg = segment.segment(x, SR)
    assert seg.gate_type == "natural_decay"
    assert seg.release_slope_db_ms < segment.HARD_CUT_DB_PER_MS


def test_segmentation_edge_cases_do_not_raise() -> None:
    silent = segment.segment(np.zeros(SR // 2), SR)
    assert silent.onset == 0 and np.isfinite(silent.boundary_ms)
    short = segment.segment(0.3 * np.sin(np.arange(200) * 0.2), SR)  # 4 ms
    assert np.isfinite(short.tok_ms) and short.boundary_ms >= 0
    one = segment.segment(np.array([0.5]), SR)
    assert one.onset == 0


# --------------------------------------------------------------------------- P2-ANA-021 timing

BPM = 160.0
SIXTEENTH_MS = 60000.0 / BPM / 4  # 93.75 ms


def _features(x: np.ndarray, bpm: float | None = BPM) -> dict[str, float]:
    seg = segment.segment(x, SR)
    return timing.secondary_onset_features(x, SR, seg.onset, seg.useful_ms, bpm=bpm)


def two_hit(hit: np.ndarray, offset_ms: float, level_db: float, total_ms: float = 600.0) -> np.ndarray:
    """``hit`` followed by a copy of itself ``offset_ms`` later at ``level_db`` relative to the first."""
    y = np.zeros(int(total_ms * SR / 1000))
    y[: len(hit)] += hit
    k = round(offset_ms * SR / 1000)
    y[k : k + len(hit)] += 10 ** (level_db / 20) * hit[: len(y) - k]
    return np.concatenate([np.zeros(480), y])


@pytest.mark.parametrize("level_db", [-6.0, -3.0, 0.0])
@pytest.mark.parametrize("wave", ["sine", "tanh"])
def test_two_hit_fixture_1_16_at_160_bpm_offset_within_2_ms_and_level_within_1_db(
    wave: str, level_db: float
) -> None:
    """Acceptance: two-hit fixture, 1/16 at 160 BPM: offset within 2 ms and relative level within 1 dB."""
    hit = make_kick(KickSpec(wave=wave, hold_ms=60, release_ms=40, length_ms=120, lead_ms=0))
    out = _features(two_hit(hit, SIXTEENTH_MS, level_db))
    assert out["retrig_count"] == 1
    assert out["retrig_first_ms"] == pytest.approx(SIXTEENTH_MS, abs=2.0)
    assert out["retrig_level_db"] == pytest.approx(level_db, abs=1.0)
    assert out["retrig_first_beats"] == pytest.approx(0.25, abs=0.01)


@pytest.mark.parametrize("level_db", [-6.0, -3.0, 0.0])
def test_second_hit_on_top_of_a_sustained_first_hit(level_db: float) -> None:
    """The first hit still sounds (300 ms hold) when the second arrives: its tail is not part of the level."""
    first = make_kick(KickSpec(wave="tanh", hold_ms=300, release_ms=100, length_ms=500, lead_ms=0))
    short = make_kick(KickSpec(wave="tanh", hold_ms=300, release_ms=100, length_ms=500, lead_ms=0))
    short = (
        short[: int(0.08 * SR)] * np.hanning(2 * int(0.08 * SR))[int(0.08 * SR) :]
    )  # 80 ms copy, faded out
    y = np.zeros(int(0.6 * SR))
    y[: len(first)] += first
    k = round(SIXTEENTH_MS * SR / 1000)
    y[k : k + len(short)] += 10 ** (level_db / 20) * short
    out = _features(np.concatenate([np.zeros(480), y]))
    assert out["retrig_count"] == 1
    assert out["retrig_first_ms"] == pytest.approx(SIXTEENTH_MS, abs=2.0)
    assert out["retrig_level_db"] == pytest.approx(level_db, abs=1.0)


@pytest.mark.parametrize("wave", ["sine", "tanh"])
@pytest.mark.parametrize("f_end", [50.0, 80.0])
@pytest.mark.parametrize("tau_ms", [10.0, 20.0, 40.0])
@pytest.mark.parametrize("level", [0.5, 0.7, 1.0])  # -6, -3, 0 dB
def test_synth_retrigger_offset_within_2_ms(wave: str, f_end: float, tau_ms: float, level: float) -> None:
    """The synth's own retrigger burst (different shape, sustained first hit): offset within 2 ms."""
    x = make_kick(
        KickSpec(
            wave=wave,
            tau_ms=tau_ms,
            f_end=f_end,
            hold_ms=400,
            retrigger_ms=SIXTEENTH_MS,
            retrigger_level=level,
        )
    )
    out = _features(x)
    assert out["retrig_count"] == 1
    assert out["retrig_first_ms"] == pytest.approx(SIXTEENTH_MS, abs=2.0)


@pytest.mark.parametrize("offset_ms", [94.0, 150.0, 188.0])
def test_other_offsets_are_within_2_ms(offset_ms: float) -> None:
    x = make_kick(KickSpec(wave="tanh", hold_ms=400, retrigger_ms=offset_ms, retrigger_level=0.7))
    out = _features(x)
    assert out["retrig_count"] == 1
    assert out["retrig_first_ms"] == pytest.approx(offset_ms, abs=2.0)


def test_beat_ratio_is_null_when_bpm_is_unknown() -> None:
    """Acceptance: beat ratio is null when BPM unknown (the code returns NaN, never a number)."""
    hit = make_kick(KickSpec(wave="tanh", hold_ms=60, release_ms=40, length_ms=120, lead_ms=0))
    x = two_hit(hit, SIXTEENTH_MS, -3.0)
    for bpm in (None, 0.0):
        out = _features(x, bpm=bpm)
        assert out["retrig_count"] == 1
        assert np.isnan(out["retrig_first_beats"])
        assert np.isnan(out["tail_beats"])
        assert np.isfinite(out["retrig_first_ms"])  # the time itself is still reported
    known = _features(x, bpm=BPM)
    seg = segment.segment(x, SR)
    assert known["tail_beats"] == pytest.approx(seg.useful_ms * BPM / 60000.0)
    assert known["retrig_first_beats"] == pytest.approx(0.25, abs=0.01)


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_single_hit_has_no_retrigger_and_null_fields(wave: str) -> None:
    out = _features(make_kick(KickSpec(wave=wave, hold_ms=400)), bpm=None)
    assert out["retrig_count"] == 0
    assert out["retrig_rate_hz"] == 0.0
    assert np.isnan(out["retrig_first_ms"]) and np.isnan(out["retrig_level_db"])


def test_timing_edge_cases_do_not_raise() -> None:
    for x in (np.zeros(SR // 2), 0.3 * np.sin(np.arange(300) * 0.2), np.array([0.5]), np.zeros(0)):
        out = timing.secondary_onset_features(x, SR, 0, 100.0, bpm=None)
        assert out["retrig_count"] == 0


# --------------------------------------------------------------------------- P2-ANA-024 stereo

BAND_KEYS = [f"stereo_sm_{lo}_{hi}_db" for lo, hi in stereo.BANDS_HZ]


def _brickwall(noise: np.ndarray, lo_hz: float | None = None, hi_hz: float | None = None) -> np.ndarray:
    """Keep only ``lo_hz <= f < hi_hz`` of ``noise`` (FFT mask along the first axis)."""
    spec = np.fft.rfft(noise, axis=0)
    freqs = np.fft.rfftfreq(len(noise), 1 / SR)
    keep = np.ones(len(freqs), dtype=bool)
    if lo_hz is not None:
        keep &= freqs >= lo_hz
    if hi_hz is not None:
        keep &= freqs < hi_hz
    spec[~keep] = 0.0
    return np.fft.irfft(spec, n=len(noise), axis=0)


def _noise_pair(split_hz: float | None, n: int = SR, seed: int = 0) -> np.ndarray:
    """Noise whose side signal only exists above ``split_hz`` (``None``: identical channels)."""
    rng = np.random.default_rng(seed)
    mid = rng.standard_normal(n)
    if split_hz is None:
        return np.column_stack([mid, mid])
    side = _brickwall(rng.standard_normal(n), lo_hz=split_hz)
    return np.column_stack([mid + side, mid - side])


def test_fixture_mono_below_150_hz_and_wide_above_yields_crossover_within_20_hz() -> None:
    """Acceptance: fixture mono below 150 Hz and wide above yields crossover within 20 Hz."""
    out = stereo.stereo_features(_noise_pair(150.0), SR, 0, SR)
    assert out["stereo_is_mono"] == 0.0
    assert out["stereo_crossover_hz"] == pytest.approx(150.0, abs=20.0)
    assert out["stereo_sm_20_60_db"] < -40 and out["stereo_sm_60_120_db"] < -40
    assert out["stereo_sm_1000_2000_db"] == pytest.approx(0.0, abs=1.5)


@pytest.mark.parametrize("split_hz", [100.0, 150.0, 200.0, 300.0, 500.0])
def test_crossover_follows_the_split_frequency(split_hz: float) -> None:
    out = stereo.stereo_features(_noise_pair(split_hz), SR, 0, SR)
    assert out["stereo_crossover_hz"] == pytest.approx(split_hz, abs=0.14 * split_hz)


def test_crossover_with_opposite_sign_above_the_split() -> None:
    """Variant: above 150 Hz the channels have opposite sign (L = hi, R = -hi), below they are identical."""
    rng = np.random.default_rng(1)
    n = SR
    white = rng.standard_normal(n)
    hi = _brickwall(white, lo_hz=150.0)
    lo = white - hi
    data = np.column_stack([lo + hi, lo - hi])
    out = stereo.stereo_features(data, SR, 0, n)
    assert out["stereo_crossover_hz"] == pytest.approx(150.0, abs=20.0)


def test_mono_file_gives_floor_side_mid_in_all_bands() -> None:
    """Acceptance: mono file gives side/mid at -inf (or floor) in all bands (the floor is finite: -120 dB)."""
    out = stereo.stereo_features(_noise_pair(None), SR, 0, SR)
    assert stereo.FLOOR_DB == -120.0
    for key in (*BAND_KEYS, "stereo_sm_db"):
        assert out[key] == stereo.FLOOR_DB
    assert out["stereo_is_mono"] == 1.0
    assert out["stereo_crossover_hz"] == stereo.MONO_CROSSOVER_HZ == 20000.0


def test_every_stereo_feature_is_finite_for_a_mono_file() -> None:
    """Mono files must stay in the statistics: no NaN in any column."""
    for data in (_noise_pair(None), _noise_pair(None)[:, :1], _noise_pair(None)[:, 0]):
        out = stereo.stereo_features(data, SR, 0, SR)
        assert all(np.isfinite(v) for v in out.values())
        assert out["stereo_is_mono"] == 1.0


def test_median_over_a_mixed_library_includes_the_mono_files() -> None:
    wide = stereo.stereo_features(_noise_pair(300.0), SR, 0, SR)["stereo_sm_db"]
    mono = stereo.stereo_features(_noise_pair(None), SR, 0, SR)["stereo_sm_db"]
    values = np.array([wide, mono, mono])
    assert np.median(values) == stereo.FLOOR_DB
    assert np.nanmedian(values) == stereo.FLOOR_DB  # nothing is NaN, so nothing is dropped


def test_near_mono_with_tiny_side_is_measured_not_floored() -> None:
    rng = np.random.default_rng(2)
    mid, side = rng.standard_normal(SR), rng.standard_normal(SR)
    for side_db in (-80.0, -40.0):
        g = 10 ** (side_db / 20)
        out = stereo.stereo_features(np.column_stack([mid + g * side, mid - g * side]), SR, 0, SR)
        assert out["stereo_sm_db"] == pytest.approx(side_db, abs=1.0)
        assert out["stereo_sm_500_1000_db"] == pytest.approx(side_db, abs=1.0)
        assert out["stereo_is_mono"] == (1.0 if side_db < stereo.MONO_DB else 0.0)
    assert out["stereo_sm_db"] > stereo.FLOOR_DB


def test_fully_wide_signal_crosses_over_at_the_lowest_active_band() -> None:
    rng = np.random.default_rng(3)
    data = rng.standard_normal((SR, 2))  # independent channels: side/mid is 0 dB everywhere
    out = stereo.stereo_features(data, SR, 0, SR)
    assert out["stereo_sm_db"] == pytest.approx(0.0, abs=0.5)
    assert out["stereo_crossover_hz"] == pytest.approx(stereo.THIRD_OCTAVE_START, rel=0.01)


def test_stereo_never_wide_reports_the_top_of_the_range() -> None:
    out = stereo.stereo_features(
        _noise_pair(None) + 0.05 * np.random.default_rng(4).standard_normal((SR, 2)), SR, 0, SR
    )
    assert out["stereo_is_mono"] == 0.0  # side/mid about -26 dB: stereo, but never above -20 dB
    assert out["stereo_crossover_hz"] == stereo.MONO_CROSSOVER_HZ


def test_silent_and_empty_and_short_stereo_input() -> None:
    silent = stereo.stereo_features(np.zeros((SR, 2)), SR, 0, SR)
    assert silent["stereo_is_mono"] == 1.0 and silent["stereo_sm_db"] == stereo.FLOOR_DB
    empty = stereo.stereo_features(np.zeros((0, 2)), SR, 0, 0)
    assert empty["stereo_is_mono"] == 1.0
    window_past_end = stereo.stereo_features(_noise_pair(300.0), SR, SR + 10, SR + 200)
    assert window_past_end["stereo_is_mono"] == 1.0
    short = stereo.stereo_features(_noise_pair(300.0)[:2000], SR, 0, 2000)  # 42 ms, under one FFT frame
    assert short["stereo_is_mono"] == 0.0 and np.isfinite(short["stereo_sm_db"])
    one_sample = stereo.stereo_features(np.array([[0.5, -0.5]]), SR, 0, 1)
    assert np.isfinite(one_sample["stereo_sm_db"])


def test_nan_stereo_input_is_treated_as_silence() -> None:
    data = _noise_pair(300.0)
    clean = stereo.stereo_features(data, SR, 0, SR)
    data[10, 0] = np.nan
    data[20, 1] = np.inf
    dirty = stereo.stereo_features(data, SR, 0, SR)
    assert all(np.isfinite(v) or np.isnan(v) for v in dirty.values())
    assert dirty["stereo_sm_db"] == pytest.approx(clean["stereo_sm_db"], abs=0.1)


def test_band_without_any_energy_has_no_ratio() -> None:
    """A stereo file low-passed at 6 kHz: the 8 to 16 kHz band holds nothing to compare (NaN, not 0 dB)."""
    data = _brickwall(_noise_pair(300.0), hi_hz=6000.0)
    out = stereo.stereo_features(data, SR, 0, SR)
    assert np.isnan(out["stereo_sm_8000_16000_db"])
    assert np.isfinite(out["stereo_sm_db"]) and np.isfinite(out["stereo_sm_2000_4000_db"])
