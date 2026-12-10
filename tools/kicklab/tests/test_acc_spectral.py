"""Acceptance tests for P2-ANA-019 (spectrum over time) and P2-ANA-020 (resonance features).

Every fixture is synthetic (``synth.make_kick`` plus filters applied here).
"""

from __future__ import annotations

import warnings

import numpy as np
import pytest
from scipy.signal import lfilter

from kicklab.features import segment, spectral
from kicklab.features.pitch import hz_to_midi
from kicklab.tests.synth import SR, KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)

ONSET = 480  # make_kick: 10 ms of lead at 48 kHz


# --------------------------------------------------------------------------- helpers


def peaking_eq(f0: float, gain_db: float, q: float, sr: int = SR) -> tuple[np.ndarray, np.ndarray]:
    """RBJ cookbook peaking EQ biquad ``(b, a)``."""
    amp = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * f0 / sr
    alpha = np.sin(w0) / (2 * q)
    cos = np.cos(w0)
    b = np.array([1 + alpha * amp, -2 * cos, 1 - alpha * amp])
    a = np.array([1 + alpha / amp, -2 * cos, 1 - alpha / amp])
    return b / a[0], a / a[0]


def _kick(wave: str, f_end: float, **kw: float) -> np.ndarray:
    return make_kick(KickSpec(wave=wave, f_end=f_end, hold_ms=300, length_ms=600, **kw))


def _bells(x: np.ndarray) -> dict[str, float]:
    seg = segment.segment(x, SR)
    feats, _ = spectral.resonant_peaks_over_time(x, SR, seg.onset, seg.useful_ms)
    return feats


def _top3(feats: dict[str, float]) -> list[float]:
    return [feats[f"bell_{i}_hz"] for i in (1, 2, 3)]


def _reports(feats: dict[str, float], hz: float, rel: float) -> float | None:
    """The reported top-3 peak frequency closest to ``hz`` if it lies within ``rel`` of it."""
    near = [f for f in _top3(feats) if np.isfinite(f) and abs(f / hz - 1) <= rel]
    return min(near, key=lambda f: abs(f - hz)) if near else None


# --------------------------------------------------------------------------- P2-ANA-019


@pytest.mark.parametrize("f0", [45.0, 50.0, 60.0, 80.0])
def test_square_odd_even_above_10_and_saw_below_2(f0: float) -> None:
    """Square wave fixture has odd/even ratio above 10 and saw fixture below 2 (power ratios)."""
    ratio = {}
    for wave in ("square", "saw"):
        x = make_kick(KickSpec(wave=wave, f_start=f0, f_end=f0, hold_ms=400, length_ms=500, click=False))
        midi = np.full(200, hz_to_midi(f0))
        feats, _ = spectral.harmonic_features(x, SR, ONSET, midi, 50, 450)
        ratio[wave] = 10 ** (feats["harm_odd_even_db"] / 10)
    assert ratio["square"] > 10
    assert ratio["saw"] < 2


# probe set: kick wave, final pitch (Hz), bell gain (dB), bell Q
BELL_HZ = 700.0
BELL_TOL = 0.05  # reported peak within 5 percent (35 Hz) of the bell
PROBES = [
    (wave, f_end)
    for wave, f_ends in {
        "sine": (45.0, 55.0, 65.0),
        "tanh": (45.0, 54.0, 55.0, 65.0),  # odd harmonics: one within 25 Hz of the bell
        "saw": (45.0, 50.0, 55.0, 60.0, 65.0),  # f_end 50: the 14th harmonic is the bell frequency
    }.items()
    for f_end in f_ends
]
BELLS = [(12.0, 8.0), (12.0, 15.0), (15.0, 8.0), (15.0, 15.0)]


@pytest.mark.parametrize(("wave", "f_end"), PROBES)
def test_injected_700hz_bell_appears_in_top_resonant_peaks(wave: str, f_end: float) -> None:
    """Injected narrow bell at 700 Hz appears in the top resonant peaks (top-3 persistent peaks)."""
    clean = _kick(wave, f_end)
    for gain, q in BELLS:
        b, a = peaking_eq(BELL_HZ, gain, q)
        found = _reports(_bells(lfilter(b, a, clean)), BELL_HZ, BELL_TOL)
        assert found is not None, f"{wave} f_end={f_end} +{gain} dB Q={q}"


@pytest.mark.parametrize(("wave", "f_end"), [("sine", 55.0), ("tanh", 45.0), ("saw", 45.0), ("saw", 60.0)])
def test_control_without_bell_does_not_report_700hz(wave: str, f_end: float) -> None:
    """No bell, no 700 Hz: none of the kick's own partials is within 5 percent of 700 Hz here."""
    feats = _bells(_kick(wave, f_end))
    assert _reports(feats, BELL_HZ, BELL_TOL) is None


def test_bell_frequency_is_accurate_within_3_percent_on_a_stationary_bell() -> None:
    """On noise plus a stationary resonance the reported frequency is within 3 percent."""
    rng = np.random.default_rng(7)
    noise = 0.1 * rng.standard_normal(int(0.5 * SR))
    b, a = peaking_eq(BELL_HZ, 15.0, 10.0)
    feats, _ = spectral.resonant_peaks_over_time(lfilter(b, a, noise), SR, 0, 450)
    assert feats["bell_1_hz"] == pytest.approx(BELL_HZ, rel=0.03)


def test_bell_prominence_exceeds_control_when_bell_sits_on_a_harmonic() -> None:
    """f_end 50 saw has a 14th harmonic at exactly 700 Hz: the bell must make it a reported peak."""
    clean = _kick("saw", 50.0)
    b, a = peaking_eq(BELL_HZ, 15.0, 15.0)
    belled = _reports(_bells(lfilter(b, a, clean)), BELL_HZ, 0.02)
    assert belled is not None
    assert _reports(_bells(clean), BELL_HZ, 0.02) is None  # an unemphasised harmonic is not a resonance


SWEEP_F_END = [float(f) for f in range(44, 71)]  # 1 Hz steps: the bell meets every partial geometry


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_bell_sweep_f_end_44_to_70_finds_every_bell_and_flags_no_control(wave: str) -> None:
    """Injected narrow bell at 700 Hz appears in the top resonant peaks for every final pitch.

    27 final pitches from 44 to 70 Hz with the four committed bells (108 probes a wave, 324 in all):
    the bell sits on a partial, between two partials, and anywhere in between. No miss is allowed,
    and no kick without the bell reports a peak within 5 percent of 700 Hz.
    """
    misses, flagged = [], []
    for f_end in SWEEP_F_END:
        clean = _kick(wave, f_end)
        if _reports(_bells(clean), BELL_HZ, BELL_TOL) is not None:
            flagged.append(f_end)
        for gain, q in BELLS:
            b, a = peaking_eq(BELL_HZ, gain, q)
            feats = _bells(lfilter(b, a, clean))
            if _reports(feats, BELL_HZ, BELL_TOL) is None:
                misses.append((f_end, gain, q, [round(f, 1) for f in _top3(feats)]))
    assert not misses, f"{wave}: {len(misses)} of {len(SWEEP_F_END) * len(BELLS)} bells missed: {misses}"
    assert not flagged, f"{wave}: controls without a bell report 700 Hz at f_end {flagged}"


@pytest.mark.parametrize(
    ("wave", "f_end", "gain", "q"),
    [
        ("saw", 52.0, 12.0, 15.0),  # partials at 676 and 728 Hz, both lifted alike
        ("saw", 52.0, 15.0, 15.0),
        ("saw", 61.0, 12.0, 8.0),  # 671 and 732 Hz
        ("tanh", 49.0, 12.0, 8.0),  # odd partials at 637 and 735 Hz: the stronger one is 5 percent off
        ("tanh", 57.0, 15.0, 8.0),  # 627 and 741 Hz
        ("tanh", 60.0, 12.0, 8.0),  # 660 and 780 Hz: the emphasised partial alone reads 656 Hz
        ("tanh", 70.0, 12.0, 8.0),  # 630 and 770 Hz, the bell exactly half way
    ],
)
def test_bell_between_two_partials_is_located_between_them(
    wave: str, f_end: float, gain: float, q: float
) -> None:
    """A bell between two partials lifts both: the centre is interpolated, not the stronger partial."""
    b, a = peaking_eq(BELL_HZ, gain, q)
    feats = _bells(lfilter(b, a, _kick(wave, f_end)))
    assert _reports(feats, BELL_HZ, 0.03) is not None, _top3(feats)


def _resonator(x: np.ndarray, hz: float, gain_db: float, q: float) -> np.ndarray:
    """A resonance that is not the peaking biquad: the dry signal plus a two-pole band-pass.

    The band-pass has unit gain at ``hz`` and is scaled so the sum reaches ``gain_db`` there. Off the
    centre the two add out of phase, so the skirts are wider than those of the peaking equaliser.
    """
    w0 = 2 * np.pi * hz / SR
    alpha = np.sin(w0) / (2 * q)
    b = np.array([alpha, 0.0, -alpha]) / (1 + alpha)
    a = np.array([1 + alpha, -2 * np.cos(w0), 1 - alpha]) / (1 + alpha)
    return x + (10 ** (gain_db / 20) - 1) * lfilter(b, a, x)


@pytest.mark.parametrize("wave", ["tanh", "saw", "square"])
def test_bell_of_another_shape_is_found(wave: str) -> None:
    """The detector does not need the bell to be the peaking biquad that its own model is.

    Saw at 49 Hz: the second partial hides under the skirt of the fundamental (4.2 bins apart), the
    series then starts at the third, and the bell (686 and 735 Hz lifted alike) read 744 Hz.
    """
    for f_end in (45.0, 49.0, 52.0, 57.0, 61.0, 66.0, 70.0):
        clean = _kick(wave, f_end)
        for gain, q in BELLS:
            feats = _bells(_resonator(clean, BELL_HZ, gain, q))
            assert _reports(feats, BELL_HZ, BELL_TOL) is not None, (
                f"f_end={f_end} +{gain} dB Q={q}: {_top3(feats)}"
            )


LOW_F_END = [float(f) for f in range(35, 44)]  # the fundamental is 3 to 4 bins above DC in an 85 ms frame


@pytest.mark.parametrize("wave", ["tanh", "saw", "square"])
def test_bell_is_found_on_low_tails_35_to_43_hz(wave: str) -> None:
    """Injected narrow bell at 700 Hz appears in the top resonant peaks on tails below 44 Hz.

    Below 41 Hz the search window of the fundamental reaches DC. The series was then not recognised,
    the kick's own partials filled the three places (247, 316 and 387 Hz at 35 Hz) and the bell was
    not reported for any of the four bells at 35 and 39 Hz (tanh and square).
    """
    for f_end in LOW_F_END:
        clean = _kick(wave, f_end)
        control = _bells(clean)
        assert _reports(control, BELL_HZ, BELL_TOL) is None, f"control f_end={f_end}: {_top3(control)}"
        for gain, q in BELLS:
            b, a = peaking_eq(BELL_HZ, gain, q)
            feats = _bells(lfilter(b, a, clean))
            assert _reports(feats, BELL_HZ, BELL_TOL) is not None, (
                f"f_end={f_end} +{gain} dB Q={q}: {_top3(feats)}"
            )


@pytest.mark.parametrize("wave", ["tanh", "square"])
def test_own_partials_of_a_low_tail_are_not_resonances(wave: str) -> None:
    """A kick without a bell does not report its own low partials (3rd to 13th) as resonances."""
    for f_end in LOW_F_END:
        feats = _bells(_kick(wave, f_end))
        for i in (1, 2, 3):
            hz = feats[f"bell_{i}_hz"]
            if not np.isfinite(hz):
                continue
            on_partial = [h for h in range(3, 14, 2) if abs(hz / (h * f_end) - 1) <= 0.015]
            assert not on_partial, f"f_end={f_end}: {hz:.1f} Hz is partial {on_partial} ({_top3(feats)})"


def _kick_at(sr: int, wave: str, f_end: float) -> np.ndarray:
    """A kick like ``make_kick`` at any sample rate (own oscillator: 350 Hz start, 25 ms sweep)."""
    n = int(0.6 * sr)
    t = np.arange(n) / sr
    freq = f_end * 2 ** (np.log2(350.0 / f_end) * np.exp(-t * 1000 / 25.0))
    phase = 2 * np.pi * np.cumsum(freq) / sr
    if wave == "saw":
        osc = 0.6 * sum(np.sin(h * phase) / h * (h * freq < sr / 2 - 1000) for h in range(1, 200))
    else:
        osc = np.tanh(5 * np.sin(phase)) / np.tanh(5)
    env = np.clip(t / 0.0005, 0, 1) * np.where(t < 0.3, 1.0, 10 ** (-60 * (t - 0.3) / 0.15 / 20))
    env[t > 0.45] = 0.0
    y = 0.8 * osc * env
    m = int(0.003 * sr)
    y[:m] += 0.3 * np.random.default_rng(9).standard_normal(m) * np.hanning(m)
    return np.concatenate([np.zeros(int(0.01 * sr)), y])


@pytest.mark.parametrize("sr", [44100, 96000])
@pytest.mark.parametrize("wave", ["tanh", "saw"])
def test_bell_is_found_at_other_sample_rates(sr: int, wave: str) -> None:
    """The frame is 85 ms at any sample rate: at 96 kHz a 4096-sample frame did not resolve the partials."""
    for f_end in (47.0, 52.0, 57.0, 62.0, 70.0):
        clean = _kick_at(sr, wave, f_end)
        seg = segment.segment(clean, sr)
        control, _ = spectral.resonant_peaks_over_time(clean, sr, seg.onset, seg.useful_ms)
        assert _reports(control, BELL_HZ, BELL_TOL) is None, f"control f_end={f_end}: {_top3(control)}"
        for gain, q in BELLS:
            b, a = peaking_eq(BELL_HZ, gain, q, sr)
            y = lfilter(b, a, clean)
            seg = segment.segment(y, sr)
            feats, _ = spectral.resonant_peaks_over_time(y, sr, seg.onset, seg.useful_ms)
            assert _reports(feats, BELL_HZ, BELL_TOL) is not None, f"f_end={f_end} +{gain} dB Q={q}"


def test_bell_model_matches_the_peaking_biquad() -> None:
    """The fitted bell shape is the response of the peaking equaliser the fixtures use."""
    from scipy.signal import freqz

    hz = np.array([400.0, 600.0, 660.0, 700.0, 740.0, 800.0, 1200.0])
    for gain, q in BELLS:
        b, a = peaking_eq(BELL_HZ, gain, q)
        _, h = freqz(b, a, worN=hz, fs=SR)
        model = spectral._bell_db(hz, BELL_HZ, gain, q)
        assert np.max(np.abs(model - 20 * np.log10(np.abs(h)))) < 0.1


def test_one_bump_takes_one_place_in_a_frame() -> None:
    """Maxima within 1/12 octave of a stronger peak are one bump: the next resonance keeps its place."""
    found = [(712.0, 8.0), (700.0, 10.0), (2500.0, 7.0), (690.0, 9.0), (745.0, 6.0)]
    assert spectral._distinct_peaks(found) == [(700.0, 10.0), (2500.0, 7.0), (745.0, 6.0)]
    assert spectral._distinct_peaks([]) == []


def test_resonant_peaks_degenerate_inputs() -> None:
    for x in (np.zeros(SR // 2), np.zeros(10), 1e-9 * np.ones(SR // 2)):
        feats, table = spectral.resonant_peaks_over_time(x, SR, 0, 100)
        assert table.ndim == 3
        assert np.isnan(feats["bell_1_hz"])
    noisy = np.full(SR // 2, np.nan)
    noisy[::7] = 0.3
    spectral.resonant_peaks_over_time(np.nan_to_num(noisy), SR, 0, 100)


# --------------------------------------------------------------------------- P2-ANA-020


def _comb(x: np.ndarray, delay_samples: int, gain: float, kind: str) -> np.ndarray:
    if kind == "feedforward":
        b = np.zeros(delay_samples + 1)
        b[0], b[-1] = 1.0, gain
        return lfilter(b, [1.0], x)
    a = np.zeros(delay_samples + 1)
    a[0], a[-1] = 1.0, -gain
    return lfilter([1.0], a, x)


def _fractional_comb(x: np.ndarray, delay_ms: float, gain: float) -> np.ndarray:
    """Feedforward comb with a non-integer delay (frequency-domain delay, silence-padded)."""
    n = len(x)
    nfft = 1 << int(np.ceil(np.log2(n + 4096)))
    omega = 2 * np.pi * np.fft.rfftfreq(nfft)
    spec = np.fft.rfft(x, nfft) * (1 + gain * np.exp(-1j * omega * delay_ms * SR / 1000))
    return np.fft.irfft(spec, nfft)[:n]


def _noisy_kick(wave: str, f_end: float) -> np.ndarray:
    rng = np.random.default_rng(1)
    x = make_kick(KickSpec(wave=wave, f_end=f_end, hold_ms=400, length_ms=600))
    return x + 0.05 * rng.standard_normal(len(x)) * (np.abs(x) > 1e-4)


def _comb_features(y: np.ndarray, f0: float) -> dict[str, float]:
    midi = np.full(200, hz_to_midi(f0))
    # as analyze_signal does: the comb is read from the frames inside the tail
    freqs, ltas, _ = spectral.residual_ltas(y, SR, ONSET, midi, 100, 450, tail_only=True)
    return spectral.comb_features(freqs, ltas, f0)


@pytest.mark.parametrize("wave", ["tanh", "saw", "sine"])
@pytest.mark.parametrize("f_end", [50.0, 60.0])
@pytest.mark.parametrize("kind", ["feedforward", "feedback"])
@pytest.mark.parametrize("gain", [0.5, 0.9])
def test_comb_2ms_gives_500hz_notch_spacing_within_3_percent(
    wave: str, f_end: float, kind: str, gain: float
) -> None:
    """Fixture with a comb filter of 2 ms delay yields notch spacing 500 Hz within 3%."""
    assert round(0.002 * SR) == 96  # exactly 96 samples at 48 kHz
    x = _noisy_kick(wave, f_end)
    comb = _comb_features(_comb(x, 96, gain, kind), f_end)
    assert comb["comb_spacing_hz"] == pytest.approx(500.0, rel=0.03)
    assert comb["comb_delay_ms"] == pytest.approx(2.0, rel=0.03)
    assert comb["comb_strength"] > 3 * _comb_features(x, f_end)["comb_strength"]


@pytest.mark.parametrize("delay_ms", [0.7, 1.37, 2.35, 3.3, 5.5, 7.77, 12.3])
def test_comb_non_integer_delays_are_recovered_within_3_percent(delay_ms: float) -> None:
    """Quefrency interpolation: delays that are not a whole number of samples are still within 3%."""
    x = _noisy_kick("tanh", 50.0)
    comb = _comb_features(_fractional_comb(x, delay_ms, 0.9), 50.0)
    assert comb["comb_delay_ms"] == pytest.approx(delay_ms, rel=0.03)
    assert comb["comb_spacing_hz"] == pytest.approx(1000.0 / delay_ms, rel=0.03)


@pytest.mark.parametrize(
    ("wave", "f_end", "hz"), [("saw", 50.0, 1234.0), ("tanh", 60.0, 2050.0), ("saw", 45.0, 3500.0)]
)
def test_harmonic_removal_leaves_injected_inharmonic_peak(wave: str, f_end: float, hz: float) -> None:
    """Harmonic removal leaves an injected inharmonic peak, and removes the kick's own harmonics."""
    x = make_kick(KickSpec(wave=wave, f_start=f_end, f_end=f_end, hold_ms=400, length_ms=500, click=False))
    t = np.arange(len(x)) / SR
    midi = np.full(200, hz_to_midi(f_end))

    freqs, ltas0, removed0 = spectral.residual_ltas(x, SR, ONSET, midi, 30, 450)
    clean = spectral.resonance_features(freqs, ltas0, removed0)
    assert removed0
    # the kick's own harmonics are gone: no residual peak stands 6 dB out of a pure harmonic kick
    assert not clean["res_peak_1_prom_db"] > 6, clean

    y = x + 0.2 * np.sin(2 * np.pi * hz * t) * (t > 0.01)
    freqs, ltas, removed = spectral.residual_ltas(y, SR, ONSET, midi, 30, 450)
    res = spectral.resonance_features(freqs, ltas, removed)
    assert removed
    assert res["res_peak_1_hz"] == pytest.approx(hz, rel=0.03)
    assert res["res_peak_1_prom_db"] > 6


def test_comb_features_degenerate_inputs() -> None:
    freqs = np.fft.rfftfreq(8192, 1 / SR)
    flat = np.full(len(freqs), -40.0)
    out = spectral.comb_features(freqs, flat, float("nan"))
    assert np.isnan(out["comb_delay_x_f0"])
    assert np.isnan(out["comb_delay_ms"])  # a flat spectrum has no ripple: no comb is reported
    assert np.isnan(out["comb_spacing_hz"])
    assert out["comb_strength"] == 0.0
    empty = spectral.comb_features(freqs[:3], flat[:3], 50.0)
    assert np.isnan(empty["comb_delay_ms"])


# ----- P2-ANA-020: the kick's own harmonic series is not a comb (square waves, noiseless fixtures)

COMB_WAVES = ["sine", "tanh", "saw", "square"]
COMB_F_ENDS = (45.0, 50.0, 55.0, 60.0, 65.0, 70.0, 75.0, 80.0)


def _comb_fixture(wave: str, f_end: float, noisy: bool) -> np.ndarray:
    if noisy:
        return _noisy_kick(wave, f_end)
    return make_kick(KickSpec(wave=wave, f_end=f_end, hold_ms=400, length_ms=600))


@pytest.mark.parametrize("wave", COMB_WAVES)
@pytest.mark.parametrize("noisy", [False, True])
def test_no_comb_is_reported_without_a_comb(wave: str, noisy: bool) -> None:
    """A kick without a comb reports none: the harmonic series (f0 or 2 f0 apart) is not a comb."""
    for f_end in COMB_F_ENDS:
        comb = _comb_features(_comb_fixture(wave, f_end, noisy), f_end)
        assert np.isnan(comb["comb_spacing_hz"]), f"{wave} f_end={f_end}: {comb}"
        assert np.isnan(comb["comb_delay_ms"])
        assert np.isnan(comb["comb_delay_x_f0"])
        assert np.isfinite(comb["comb_strength"])


@pytest.mark.parametrize("wave", COMB_WAVES)
@pytest.mark.parametrize("noisy", [False, True])
@pytest.mark.parametrize("kind", ["feedforward", "feedback"])
@pytest.mark.parametrize("gain", [0.5, 0.9])
def test_comb_2ms_on_square_and_noiseless_fixtures_within_3_percent(
    wave: str, noisy: bool, kind: str, gain: float
) -> None:
    """Fixture with a comb filter of 2 ms delay yields notch spacing 500 Hz within 3%.

    Square waves and noiseless kicks included; the square at 70 and 75 Hz read 140 and 150 Hz
    (2 f0) before the harmonic quefrencies were liftered out.
    """
    for f_end in COMB_F_ENDS:
        comb = _comb_features(_comb(_comb_fixture(wave, f_end, noisy), 96, gain, kind), f_end)
        assert comb["comb_spacing_hz"] == pytest.approx(500.0, rel=0.03), f"{wave} f_end={f_end}"
        assert comb["comb_delay_ms"] == pytest.approx(2.0, rel=0.03)


@pytest.mark.parametrize("wave", ["tanh", "saw", "square"])
@pytest.mark.parametrize("noisy", [False, True])
def test_comb_at_a_harmonic_quefrency_is_not_reported_and_its_neighbours_are(wave: str, noisy: bool) -> None:
    """A delay of ``1 / (2 f0)`` is not told from the harmonic series: no value, never a wrong one.

    On a 50 Hz tail a 10 ms comb has its teeth 100 Hz apart, on the harmonic grid. It is liftered
    out with the series and nothing is reported; 9.5 and 10.5 ms, outside the 4 percent lifter, are
    read within 3 percent.
    """
    x = _comb_fixture(wave, 50.0, noisy)
    on_grid = _comb_features(_fractional_comb(x, 10.0, 0.9), 50.0)
    assert np.isnan(on_grid["comb_delay_ms"]), on_grid
    for delay_ms in (9.5, 10.5):
        comb = _comb_features(_fractional_comb(x, delay_ms, 0.9), 50.0)
        assert comb["comb_delay_ms"] == pytest.approx(delay_ms, rel=0.03)


@pytest.mark.parametrize("f_end", [70.0, 75.0])
def test_square_kick_through_analyze_signal_reads_the_comb_and_no_comb_without_one(f_end: float) -> None:
    """The evaluator's case, end to end: a noiseless square kick read 2 f0 (140 and 150 Hz).

    Without a comb nothing is reported; with a 2 ms comb the notch spacing is 500 Hz within 3%.
    """
    from kicklab.analyze import analyze_signal

    x = make_kick(KickSpec(wave="square", f_end=f_end, hold_ms=400, length_ms=600, seed=3))
    for gain in (0.0, 0.5, 0.9):
        y = _comb(x, 96, gain, "feedforward") if gain else x
        y = y / np.max(np.abs(y)) * 0.9
        feats = analyze_signal(y[:, None], SR, "kick", None, None, use_pesto=False)
        if gain:
            assert feats["comb_spacing_hz"] == pytest.approx(500.0, rel=0.03), f"gain {gain}"
        else:
            assert np.isnan(feats["comb_spacing_hz"]), feats["comb_spacing_hz"]


@pytest.mark.parametrize("wave", ["sine", "tanh"])
@pytest.mark.parametrize("f_end", [60.0, 70.0])
def test_noiseless_kick_through_analyze_signal_does_not_read_its_click_as_a_comb(
    wave: str, f_end: float
) -> None:
    """Noiseless sine and tanh kicks, end to end: no comb without one, 500 Hz within 3% with one.

    With this click (seed 3) they read 931 to 1631 Hz without any comb: the frames centred on the
    tail start reach back over the click and the sweep, whose rippled spectrum was all the residual
    held. The comb is now read from the frames that lie inside the tail.
    """
    from kicklab.analyze import analyze_signal

    x = make_kick(KickSpec(wave=wave, f_end=f_end, hold_ms=400, length_ms=600, seed=3))
    for gain in (0.0, 0.5):
        y = _comb(x, 96, gain, "feedforward") if gain else x
        y = y / np.max(np.abs(y)) * 0.9
        feats = analyze_signal(y[:, None], SR, "kick", None, None, use_pesto=False)
        if gain:
            assert feats["comb_spacing_hz"] == pytest.approx(500.0, rel=0.03), f"gain {gain}"
        else:
            assert np.isnan(feats["comb_spacing_hz"]), feats["comb_spacing_hz"]


@pytest.mark.parametrize("wave", ["sine", "tanh"])
def test_tail_only_residual_reads_no_comb_from_the_click(wave: str) -> None:
    """A tail that starts 45 ms after the onset: the frames inside it hold no click, so no comb."""
    midi = np.full(200, hz_to_midi(60.0))
    for seed in (0, 3, 5):
        x = make_kick(KickSpec(wave=wave, f_end=60.0, hold_ms=400, length_ms=600, seed=seed))
        freqs, tail, _ = spectral.residual_ltas(x, SR, ONSET, midi, 45, 445, tail_only=True)
        assert np.isnan(spectral.comb_features(freqs, tail, 60.0)["comb_delay_ms"]), f"seed {seed}"
    # a tail shorter than the frames it would need keeps every frame: the same spectrum as the default
    short = spectral.residual_ltas(x, SR, ONSET, midi, 400, 445, tail_only=True)[1]
    assert np.array_equal(short, spectral.residual_ltas(x, SR, ONSET, midi, 400, 445)[1])


def test_comb_ripple_threshold_is_a_ripple_in_db() -> None:
    """The report rule is the ripple amplitude in dB: a synthetic cosine ripple on a flat spectrum."""
    freqs = np.fft.rfftfreq(8192, 1 / SR)
    for amp_db, reported in ((1.0, False), (2.0, False), (2.5, True), (4.0, True)):
        ltas = -40.0 + amp_db * np.cos(2 * np.pi * freqs * 0.002)
        comb = spectral.comb_features(freqs, ltas, float("nan"))
        assert np.isfinite(comb["comb_delay_ms"]) == reported, (amp_db, comb)
        assert np.isnan(comb["comb_delay_x_f0"])  # no pitch: the delay is still read, its ratio to f0 is not
        if reported:
            assert comb["comb_spacing_hz"] == pytest.approx(500.0, rel=0.03)
            assert comb["comb_delay_ms"] == pytest.approx(2.0, rel=0.03)
