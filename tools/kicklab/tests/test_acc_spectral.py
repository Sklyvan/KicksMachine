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
    freqs, ltas, _ = spectral.residual_ltas(y, SR, ONSET, midi, 100, 450)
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
    assert np.isfinite(out["comb_delay_ms"])
    empty = spectral.comb_features(freqs[:3], flat[:3], 50.0)
    assert np.isnan(empty["comb_delay_ms"])
