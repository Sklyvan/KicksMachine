"""P1-DSP-020 (D-252): the loudness fixture header is current, and kicklab behaves as the C++ tests assume.

tests/unit/test_truepeak_loudness.cpp checks the C++ meters against numbers in
tests/fixtures/LoudnessReference.h, generated from kicklab by tools/dsp_design/design_loudness_reference.py.
A stale header would make that comparison meaningless, so the first test regenerates and compares. The
others pin the properties of kicklab that the C++ side relies on (they would change the contract if kicklab
changed).
"""

from __future__ import annotations

import math
import subprocess
import sys
from pathlib import Path

import numpy as np
import pyloudnorm as pyln
import pytest

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

from kicklab.features.loudness import loudness_features

SR = 48000


def _noise(seconds: float, amp: float = 0.3, seed: int = 5) -> np.ndarray:
    rng = np.random.default_rng(seed)
    return (amp * rng.uniform(-1.0, 1.0, round(seconds * SR))).astype(np.float32)


def test_fixture_header_is_current() -> None:
    gen = REPO / "tools" / "dsp_design" / "design_loudness_reference.py"
    done = subprocess.run(
        [sys.executable, "-I", str(gen), "--check"],
        capture_output=True,
        text=True,
        check=False,
    )
    assert done.returncode == 0, (
        "tests/fixtures/LoudnessReference.h is stale: rerun the generator"
    )


def test_header_has_no_em_dash_and_no_audio_values() -> None:
    text = (REPO / "tests" / "fixtures" / "LoudnessReference.h").read_text(
        encoding="utf-8"
    )
    assert "\u2014" not in text
    assert len(text) < 20_000  # recipes and a few numbers, never samples


def test_short_term_of_a_short_render_is_its_energy_over_3_seconds() -> None:
    long = _noise(3.2)
    half = long[: SR // 2]
    steady = loudness_features(long.astype(np.float64), SR)["lufs_short_term_max"]
    short = loudness_features(half.astype(np.float64), SR)["lufs_short_term_max"]
    assert (steady - short) == pytest.approx(10 * math.log10(3.0 / 0.5), abs=0.1)


def test_short_term_is_the_maximum_over_windows() -> None:
    quiet = _noise(9.0, amp=0.01, seed=6)
    burst = _noise(0.4, amp=0.3, seed=7)
    x = quiet.copy()
    x[round(6.55 * SR) : round(6.55 * SR) + len(burst)] = burst
    full = loudness_features(x.astype(np.float64), SR)["lufs_short_term_max"]
    early = x.copy()
    early[round(6.55 * SR) : round(6.55 * SR) + len(burst)] = 0.0
    assert (
        full
        > loudness_features(early.astype(np.float64), SR)["lufs_short_term_max"] + 6.0
    )


def test_stereo_channels_add_in_power() -> None:
    x = _noise(2.0)
    mono = loudness_features(x.astype(np.float64), SR)["lufs_short_term_max"]
    dual = loudness_features(np.stack([x, x], axis=1).astype(np.float64), SR)[
        "lufs_short_term_max"
    ]
    assert dual - mono == pytest.approx(10 * math.log10(2.0), abs=1e-6)


def test_non_finite_samples_count_as_zero_and_silence_is_the_floor() -> None:
    x = _noise(1.0)
    y = x.copy()
    y[100] = np.nan
    y[200] = np.inf
    z = x.copy()
    z[100] = 0.0
    z[200] = 0.0
    a = loudness_features(y.astype(np.float64), SR)["lufs_short_term_max"]
    b = loudness_features(z.astype(np.float64), SR)["lufs_short_term_max"]
    assert a == pytest.approx(b, abs=1e-9)
    assert loudness_features(np.zeros(SR), SR)["lufs_short_term_max"] == -150.0


def test_kicklab_k_weighting_is_within_0_05_db_of_bs1770_4_biquads() -> None:
    """The bound D-252 quotes: pyloudnorm's RBJ designs against the standard's 48 kHz coefficients."""
    from scipy.signal import freqz

    official = [
        (
            [1.53512485958697, -2.69169618940638, 1.19839281085285],
            [1.0, -1.69065929318241, 0.73248077421585],
        ),
        ([1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]),
    ]
    mine = [(s.b, s.a) for s in pyln.Meter(SR)._filters.values()]
    freqs = np.array(
        [20.0, 38.0, 100.0, 500.0, 1000.0, 2000.0, 4000.0, 10000.0, 16000.0]
    )
    w = 2 * np.pi * freqs / SR

    def gain(stages: list) -> np.ndarray:
        h = np.ones(len(w), dtype=complex)
        for b, a in stages:
            h *= freqz(b, a, w)[1]
        return 20 * np.log10(np.abs(h))

    assert np.max(np.abs(gain(official) - gain(mine))) < 0.05
