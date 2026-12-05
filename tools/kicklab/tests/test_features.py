"""Feature extractors recover known values from synthetic kicks (no real audio)."""

from __future__ import annotations

import warnings

import numpy as np
import pytest

from kicklab.features import keycheck, loudness, modulation, segment, spectral, stereo, timing
from kicklab.features.pitch import consensus, extend_sweep, fit_envelope, hz_to_midi, track_pitch
from kicklab.tests.synth import SR, KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)


def _pitch(spec: KickSpec, use_pesto: bool = True) -> tuple[segment.Segments, dict[str, float]]:
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    res = track_pitch(
        x,
        SR,
        seg.onset,
        seg.onset + int(seg.useful_ms * SR / 1000),
        seg.tok_ms,
        seg.boundary_ms,
        use_pesto=use_pesto,
    )
    return seg, res.features


# --------------------------------------------------------------------------- loudness


def test_loudness_of_full_scale_sine_matches_bs1770() -> None:
    t = np.arange(4 * SR) / SR
    x = np.sin(2 * np.pi * 997 * t)[:, None]
    feats = loudness.loudness_features(x, SR)
    assert feats["lufs_integrated"] == pytest.approx(-3.01, abs=0.1)
    assert feats["lufs_short_term_max"] == pytest.approx(-3.01, abs=0.1)
    assert feats["sample_peak_dbfs"] == pytest.approx(0.0, abs=0.01)


def test_true_peak_exceeds_sample_peak_for_intersample_peaks() -> None:
    t = np.arange(SR) / SR
    x = np.sin(2 * np.pi * (SR / 4) * t + np.pi / 4)[:, None]  # samples land at +-0.707
    feats = loudness.loudness_features(x, SR)
    assert feats["sample_peak_dbfs"] == pytest.approx(-3.01, abs=0.05)
    assert feats["true_peak_dbtp"] > -0.5


def test_rms_envelope_grid_and_level() -> None:
    x = 0.5 * np.ones(SR)
    times, env = loudness.rms_envelope(x, SR, onset=0, max_ms=300)
    assert np.allclose(np.diff(times[:50]), 1.0) and np.allclose(np.diff(times[50:]), 5.0)
    assert np.allclose(env[5:-5], 20 * np.log10(0.5), atol=0.01)


# --------------------------------------------------------------------------- segmentation


def test_segmentation_finds_onset_hold_release_and_gate() -> None:
    spec = KickSpec(wave="tanh", hold_ms=300, release_ms=150, length_ms=600, lead_ms=20)
    seg = segment.segment(make_kick(spec), SR)
    assert seg.onset == pytest.approx(20 * SR / 1000, abs=10)
    assert seg.hold_ms == pytest.approx(300, abs=20)
    assert seg.release_ms == pytest.approx(40 / 60 * 150, abs=20)  # -6 dB to -46 dB of a 60 dB ramp
    assert seg.useful_ms == pytest.approx(450, abs=20)
    assert seg.gate_type == "gated_fade"


def test_hard_cut_and_natural_decay_are_told_apart() -> None:
    cut = segment.segment(make_kick(KickSpec(wave="sine", hold_ms=300, release_ms=4, length_ms=500)), SR)
    assert cut.gate_type == "hard_cut"
    t = np.arange(int(0.8 * SR)) / SR
    decay = np.sin(2 * np.pi * 55 * t) * 10 ** (-80 * t / 20)  # 80 dB per second, no hold
    nat = segment.segment(np.concatenate([np.zeros(480), decay]), SR)
    assert nat.gate_type == "natural_decay"


def test_tok_length_follows_click_duration() -> None:
    base = make_kick(KickSpec(wave="sine", click=False, hold_ms=300))
    with_click = base.copy()
    rng = np.random.default_rng(0)
    n = int(0.008 * SR)
    with_click[480 : 480 + n] += 0.5 * rng.standard_normal(n) * np.linspace(1, 0.1, n)
    tok = segment.segment(with_click, SR).tok_ms
    assert 5 <= tok <= 12
    assert segment.segment(with_click, SR).tok_contrast_db > 20


def test_boundary_grows_with_pitch_time_constant() -> None:
    short = segment.segment(make_kick(KickSpec(wave="tanh", tau_ms=15)), SR).boundary_flux_ms
    long = segment.segment(make_kick(KickSpec(wave="tanh", tau_ms=80)), SR).boundary_flux_ms
    assert long > short


# --------------------------------------------------------------------------- pitch


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_pitch_envelope_recovered(wave: str) -> None:
    spec = KickSpec(wave=wave, f_start=300, f_end=50, tau_ms=60, hold_ms=350, release_ms=200, length_ms=700)
    _, f = _pitch(spec)
    assert f["pitch_fit_ok"] == 1.0
    assert 1200 * abs(np.log2(f["pitch_end_hz"] / 50)) < 25
    assert 1200 * abs(np.log2(f["pitch_tail_hz"] / 50)) < 25
    assert abs(f["pitch_start_midi"] - hz_to_midi(300)) < 0.85  # extrapolated through the sweep
    assert f["pitch_tau_ms"] == pytest.approx(60, rel=0.05)
    assert f["pitch_fit_rmse_cents"] < 10
    assert f["pitch_agree_rate_tail"] > 0.8  # mid-sweep frames right after the boundary may disagree


def test_pitch_curvature_recovered() -> None:
    spec = KickSpec(wave="sine", f_start=500, f_end=55, tau_ms=30, curvature=0.7, hold_ms=350, length_ms=700)
    _, f = _pitch(spec)
    assert f["pitch_curvature"] == pytest.approx(0.7, abs=0.15)


def test_two_tracker_fallback_still_tracks_tail() -> None:
    spec = KickSpec(wave="tanh", f_end=65, hold_ms=350, length_ms=600)
    _, f = _pitch(spec, use_pesto=False)
    assert f["pitch_trackers"] == 2.0
    assert 1200 * abs(np.log2(f["pitch_tail_hz"] / 65)) < 25


def test_consensus_reports_precise_tracker() -> None:
    a, b, c = np.array([100.0]), np.array([101.0]), np.array([102.0])
    midi, _, _ = consensus([a, b, c], strict_two=False, precise=0)
    assert midi[0] == pytest.approx(float(hz_to_midi(100.0)))


def test_consensus_rejects_disagreement() -> None:
    a = np.array([100.0, 100.0, 100.0, np.nan])
    b = np.array([101.0, 106.0, np.nan, 100.0])  # +17 cents, +101 cents, unvoiced, voiced alone
    c = np.array([99.5, 100.0, 100.5, np.nan])
    midi, n_voiced, all3 = consensus([a, b, c], strict_two=False)
    assert np.isfinite(midi[0]) and all3[0]
    assert np.isnan(midi[1])  # one tracker 100 cents away
    assert np.isfinite(midi[2]) and not all3[2]  # two voiced and agreeing
    assert np.isnan(midi[3])  # a single voiced tracker is not enough
    assert list(n_voiced) == [3, 3, 2, 1]


def test_strict_two_way_rule() -> None:
    a, b = np.array([100.0, 100.0]), np.array([101.0, 102.0])  # 17 and 34 cents
    midi, _, _ = consensus([a, b], strict_two=True)
    assert np.isfinite(midi[0]) and np.isnan(midi[1])


def test_envelope_fit_on_exact_model() -> None:
    t = np.arange(10, 400, 5.0)
    m = 31 + 30 * np.exp(-((t / 50) ** 1.2))
    f = fit_envelope(t, m)
    assert f["pitch_start_midi"] == pytest.approx(61, abs=0.3)
    assert f["pitch_end_midi"] == pytest.approx(31, abs=0.05)
    assert f["pitch_tau_ms"] == pytest.approx(50, rel=0.05)
    assert f["pitch_fit_rmse_cents"] < 1


def test_sweep_extension_stops_at_discontinuity() -> None:
    t = np.arange(0, 100, 5.0)
    midi = np.full(len(t), np.nan)
    midi[10:] = 40.0
    zc = np.full(len(t), np.nan)
    zc[6:] = [44.0, 43.0, 42.0, 41.0] + [40.0] * 10
    zc[5] = 60.0  # octave-like jump: must stop here
    ext = extend_sweep(midi, zc, t, skip_ms=5)
    assert np.isfinite(ext[6:10]).all() and np.isnan(ext[:6]).all()


# --------------------------------------------------------------------------- spectrum and resonance


def test_odd_even_ratio_separates_square_from_saw() -> None:
    feats = {}
    for wave in ("saw", "square"):
        spec = KickSpec(wave=wave, f_start=60, f_end=60, hold_ms=400, length_ms=500, click=False)
        x = make_kick(spec)
        midi = np.full(200, hz_to_midi(60.0))
        feats[wave], profile = spectral.harmonic_features(x, SR, 480, midi, 50, 450)
        if wave == "saw":
            assert profile[1] == pytest.approx(-6.0, abs=1.0)  # 1/h amplitudes: h=2 is -6 dB
    assert feats["square"]["harm_odd_even_db"] > 20
    assert feats["saw"]["harm_odd_even_db"] == pytest.approx(-2.4, abs=1.5)
    assert feats["saw"]["harm_hnr_db"] > 20


def test_centroid_of_pure_tone() -> None:
    t = np.arange(int(0.5 * SR)) / SR
    x = np.sin(2 * np.pi * 1000 * t)
    out = spectral.spectrum_over_time(x, SR, 0, 5, 50, 450)
    assert out["spec_centroid_tail_hz"] == pytest.approx(1000, rel=0.02)
    assert out["spec_flatness_tail"] < 0.01


def test_resonant_bell_found() -> None:
    rng = np.random.default_rng(3)
    t = np.arange(int(0.5 * SR)) / SR
    noise = rng.standard_normal(len(t)) * 0.1
    bell = 0.5 * np.sin(2 * np.pi * 2500 * t)
    feats, _ = spectral.resonant_peaks_over_time(noise + bell, SR, 0, 450)
    assert feats["bell_1_hz"] == pytest.approx(2500, rel=0.05)


def test_residual_resonance_survives_harmonic_removal() -> None:
    spec = KickSpec(wave="saw", f_start=50, f_end=50, hold_ms=400, length_ms=500, click=False)
    x = make_kick(spec)
    t = np.arange(len(x)) / SR
    x = x + 0.2 * np.sin(2 * np.pi * 1234 * t) * (t > 0.01)  # inharmonic resonance
    midi = np.full(200, hz_to_midi(50.0))
    freqs, ltas, removed = spectral.residual_ltas(x, SR, 480, midi, 30, 450)
    res = spectral.resonance_features(freqs, ltas, removed)
    assert removed
    assert res["res_peak_1_hz"] == pytest.approx(1234, rel=0.03)


@pytest.mark.parametrize("delay_ms", [2.0, 5.0, 9.0])
def test_comb_delay_from_cepstrum(delay_ms: float) -> None:
    rng = np.random.default_rng(1)
    x = make_kick(KickSpec(wave="tanh", hold_ms=400, length_ms=600))
    x = x + 0.05 * rng.standard_normal(len(x)) * (np.abs(x) > 1e-4)
    d = int(delay_ms * SR / 1000)
    y = x.copy()
    y[d:] += 0.9 * x[:-d]
    midi = np.full(200, hz_to_midi(50.0))
    freqs, ltas, _ = spectral.residual_ltas(y, SR, 480, midi, 100, 450)
    comb = spectral.comb_features(freqs, ltas, 50.0)
    assert comb["comb_delay_ms"] == pytest.approx(delay_ms, rel=0.05)
    freqs0, ltas0, _ = spectral.residual_ltas(x, SR, 480, midi, 100, 450)
    assert comb["comb_strength"] > 3 * spectral.comb_features(freqs0, ltas0, 50.0)["comb_strength"]


def test_mel_image_shape_and_range() -> None:
    img = spectral.mel_image(make_kick(KickSpec()), SR, 480)
    assert img.shape == (100, spectral.MEL_BANDS) and img.dtype == np.uint8 and img.max() == 192


# --------------------------------------------------------------------------- time structure


@pytest.mark.parametrize(("offset_ms", "level"), [(94.0, 0.7), (150.0, 1.0), (188.0, 0.5)])
def test_retrigger_detected(offset_ms: float, level: float) -> None:
    x = make_kick(KickSpec(wave="tanh", hold_ms=400, retrigger_ms=offset_ms, retrigger_level=level))
    seg = segment.segment(x, SR)
    out = timing.secondary_onset_features(x, SR, seg.onset, seg.useful_ms, bpm=160)
    assert out["retrig_count"] == 1
    assert out["retrig_first_ms"] == pytest.approx(offset_ms, abs=2)
    assert out["retrig_first_beats"] == pytest.approx(offset_ms * 160 / 60000, abs=0.02)


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_no_false_retrigger(wave: str) -> None:
    x = make_kick(KickSpec(wave=wave, hold_ms=400))
    seg = segment.segment(x, SR)
    assert timing.secondary_onset_features(x, SR, seg.onset, seg.useful_ms, bpm=None)["retrig_count"] == 0


def test_loop_ioi_and_tail_beats() -> None:
    hit = make_kick(KickSpec(wave="tanh", hold_ms=120, release_ms=60, length_ms=250, lead_ms=0))
    beat = int(SR * 60 / 150)
    loop = np.zeros(4 * beat)
    for k in range(4):
        loop[k * beat : k * beat + len(hit)] += hit
    out = timing.loop_features(loop, SR, bpm=150)
    assert out["loop_hits"] == 4
    assert out["loop_ioi_beats"] == pytest.approx(1.0, abs=0.02)
    assert out["loop_gate_ratio"] == pytest.approx(0.42, abs=0.1)


# --------------------------------------------------------------------------- modulation


@pytest.mark.parametrize(("rate", "depth"), [(8.0, 6.0), (15.0, 3.0)])
def test_am_rate_and_depth(rate: float, depth: float) -> None:
    x = make_kick(
        KickSpec(wave="tanh", f_end=80, hold_ms=500, length_ms=700, am_rate=rate, am_depth_db=depth)
    )
    out = modulation.am_features(x, SR, 480, 120, 490, 80.0)
    assert out["am_rate_hz"] == pytest.approx(rate, rel=0.1)
    assert out["am_depth_db"] == pytest.approx(depth, rel=0.3)


@pytest.mark.parametrize(("rate", "depth"), [(8.0, 30.0), (15.0, 50.0), (25.0, 100.0)])
def test_fm_rate_and_depth(rate: float, depth: float) -> None:
    x = make_kick(
        KickSpec(wave="tanh", f_end=80, hold_ms=500, length_ms=700, fm_rate=rate, fm_depth_cents=depth)
    )
    out = modulation.fm_features(x, SR, 480, 120, 490, 80.0)
    assert out["fm_rate_hz"] == pytest.approx(rate, rel=0.1)
    assert out["fm_depth_cents"] == pytest.approx(depth, rel=0.1)


def test_no_modulation_gives_small_depths() -> None:
    x = make_kick(KickSpec(wave="tanh", f_end=80, hold_ms=500, length_ms=700))
    assert modulation.am_features(x, SR, 480, 120, 490, 80.0)["am_depth_db"] < 1.0
    assert modulation.fm_features(x, SR, 480, 120, 490, 80.0)["fm_depth_cents"] < 10.0


def test_offbeat_bounce_and_rebound() -> None:
    t = np.arange(0, 400, 5.0)
    env = np.where(t < 150, -6.0 - t / 20, -13.5 + (t - 150) / 15)
    out = modulation.rebound_features(t, env, 20.0, bpm=200)  # half a beat = 150 ms
    assert out["env_rebound_db"] > 10
    assert out["offbeat_bounce_db"] < 0  # 0.5 beat is the dip here, not the bounce


# --------------------------------------------------------------------------- stereo and key


def test_stereo_crossover_and_side_ratio() -> None:
    from scipy.signal import butter, sosfiltfilt

    rng = np.random.default_rng(0)
    n = SR // 2
    mid = rng.standard_normal(n)
    side_src = sosfiltfilt(butter(8, 300, btype="high", fs=SR, output="sos"), rng.standard_normal(n))
    data = np.column_stack([mid + side_src, mid - side_src])
    out = stereo.stereo_features(data, SR, 0, n)
    assert out["stereo_is_mono"] == 0.0
    assert 200 <= out["stereo_crossover_hz"] <= 400
    assert out["stereo_sm_20_60_db"] < -30
    assert out["stereo_sm_2000_4000_db"] == pytest.approx(0.0, abs=1.5)
    mono = stereo.stereo_features(np.column_stack([mid, mid]), SR, 0, n)
    assert mono["stereo_is_mono"] == 1.0 and mono["stereo_crossover_hz"] == stereo.MONO_CROSSOVER_HZ


@pytest.mark.parametrize(
    ("tail_hz", "key", "match"),
    [(46.25, "F#", 1.0), (46.25, "F#m", 1.0), (47.33, "F#", 1.0), (49.0, "F#", 0.0)],
)
def test_key_consistency(tail_hz: float, key: str, match: float) -> None:
    out = keycheck.key_features(float(hz_to_midi(tail_hz)), key)
    assert out["key_match"] == match


def test_key_fifth_and_octave() -> None:
    out = keycheck.key_features(float(hz_to_midi(69.3)), "F#1")  # C#2 is the fifth of F#
    assert out["key_match"] == 0.0 and abs(out["key_dev_root_or_fifth_cents"]) < 5
    assert keycheck.key_features(float(hz_to_midi(46.25)), "F#1")["key_octave_match"] == 1.0
    assert keycheck.key_pitch_class("Bb") == (10, None)
