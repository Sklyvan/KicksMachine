"""P2-ANA-015: SHS reads the fundamental of a clipped tail, and does not move real tones down.

The evaluator's octave probe as a test, on the fixture formula of ``test_acc_pitch``:
``0.8 clip(drive (sin 2 phi + mix sin(phi + 0.3)))``, steady and after two kinds of sweep.

* Asserted range (Proposed D-363): drive 4 to 32, octave mix 0.15 to 0.30, f0 40 to 70 Hz.
* Where pYIN fails (no tail frame both confident and within 30 cents) SHS is voiced on at least
  90 percent of the tail frames and every voiced one is within 30 cents. Where pYIN does not fail,
  SHS stays within ``AGREE_CENTS`` so that it never votes against a right pYIN.
* Octave traps, so that "always move down" does not pass: a real tone at 2f, an odd-only body, an
  even-heavy body and an inharmonic partial.
* Below mix 0.15 the result is printed with counts and nothing is claimed in either direction.

A seeded third of the grid runs by default (the same number of cases from every drive, mix and mode
cell); the rest is ``slow`` (``KICKLAB_RUN_SLOW=1``). Synthetic fixtures only; no library audio.
"""

from __future__ import annotations

import itertools
import warnings

import numpy as np
import pytest

from kicklab.features import pitch as pt
from kicklab.tests.test_acc_pitch import TOL_SHS, _cents, _clipped_tail

warnings.filterwarnings("ignore", category=RuntimeWarning)

DRIVES = (4, 8, 16, 32)
MIXES = (0.15, 0.2, 0.25, 0.3)
F0S = (40.0, 45.0, 50.0, 55.0, 62.0, 70.0)
MODES = ("steady", "exp_sweep", "log_sweep")
RATES = (44100, 48000, 96000)
SEED = 1402
TAIL_MS = (60.0, 400.0)  # as in test_acc_pitch
VOICED_FLOOR = 0.9
F_START = 300.0
EXP_TAU_S = 0.02
LOG_SWEEP_S = 0.1


def _envelope(t: np.ndarray) -> np.ndarray:
    """Envelope of ``test_acc_pitch._clipped_tail``: 1 ms attack, flat to 450 ms, then a release."""
    return np.clip(t / 0.001, 0, 1) * np.where(t < 0.45, 1.0, 10 ** (-60 * (t - 0.45) / 0.15 / 20))


def _phase(f0: float, mode: str, sr: int) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Times (s), fundamental phase and true fundamental (Hz) per sample."""
    t = np.arange(int(0.6 * sr)) / sr
    if mode == "steady":
        return t, 2 * np.pi * f0 * t, np.full_like(t, f0)
    if mode == "exp_sweep":
        curve = f0 * (F_START / f0) ** np.exp(-t / EXP_TAU_S)
    else:  # linear in semitones, ending in a corner
        curve = F_START * (f0 / F_START) ** np.clip(t / LOG_SWEEP_S, 0, 1)
    return t, 2 * np.pi * np.cumsum(curve) / sr, curve


def _octave_tail(f0: float, drive: float, mix: float, mode: str, sr: int) -> tuple[np.ndarray, np.ndarray]:
    t, phase, curve = _phase(f0, mode, sr)
    tone = np.clip(drive * (np.sin(2 * phase) + mix * np.sin(phase + 0.3)), -1.0, 1.0)
    return 0.8 * tone * _envelope(t), curve


def _run(x: np.ndarray, sr: int) -> dict[str, np.ndarray]:
    """Both trackers on one shared warp; every SHS output is checked for a valid confidence."""
    n = int(len(x) / sr * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    warp = pt.estimate_warp(x, sr, n)
    f_pyin, p_pyin = pt.track_pyin(x, sr, n, warp)
    f_shs, conf = pt.track_shs(x, sr, n, warp)
    _assert_confidence(f_shs, conf, n)
    return {"t": t, "pyin": f_pyin, "prob": p_pyin, "shs": f_shs, "conf": conf}


def _assert_confidence(f0: np.ndarray, conf: np.ndarray, n: int) -> None:
    """Acceptance: per-frame confidence in 0 to 1; pitch NaN exactly where it is under 0.5."""
    assert f0.shape == conf.shape == (n,)
    assert np.isfinite(conf).all() and conf.min() >= 0.0 and conf.max() <= 1.0
    np.testing.assert_array_equal(np.isnan(f0), conf < 0.5)


def _tail(t: np.ndarray) -> np.ndarray:
    return (t >= TAIL_MS[0]) & (t <= TAIL_MS[1])


# --------------------------------------------------------------------------- the clipped-tail grid


def _split_grid() -> tuple[list[tuple], list[tuple]]:
    """A seeded third of every (drive, mix, mode) cell, and the rest."""
    rng = np.random.default_rng(SEED)
    combos = list(itertools.product(F0S, RATES))
    default, slow = [], []
    for drive, mix, mode in itertools.product(DRIVES, MIXES, MODES):
        picked = set(rng.choice(len(combos), len(combos) // 3, replace=False).tolist())
        for i, (f0, sr) in enumerate(combos):
            (default if i in picked else slow).append((drive, mix, mode, f0, sr))
    return default, slow


DEFAULT_GRID, SLOW_GRID = _split_grid()


def test_the_grid_holds_what_it_claims() -> None:
    assert len(DEFAULT_GRID) + len(SLOW_GRID) == 4 * 4 * 3 * 6 * 3
    assert len(DEFAULT_GRID) == 4 * 4 * 3 * 6
    assert {(d, m, mode) for d, m, mode, _, _ in DEFAULT_GRID} == set(itertools.product(DRIVES, MIXES, MODES))
    # the steady case at drive 8 and mix 0.2 is the acceptance fixture of test_acc_pitch
    np.testing.assert_array_equal(_octave_tail(50.0, 8, 0.2, "steady", 48000)[0], _clipped_tail(50.0))


def _check(drive: int, mix: float, mode: str, f0: float, sr: int) -> None:
    x, curve = _octave_tail(f0, drive, mix, mode, sr)
    got = _run(x, sr)
    t = got["t"]
    true = np.interp(t / 1000.0, np.arange(len(x)) / sr, curve)
    tail = _tail(t)
    pyin_right = (
        np.isfinite(got["pyin"])
        & (got["prob"] >= pt.PYIN_CONFIDENT)
        & (np.abs(_cents(got["pyin"], true)) <= TOL_SHS)
    )
    voiced = np.isfinite(got["shs"]) & tail
    err = np.abs(_cents(got["shs"], true))[voiced]
    if not pyin_right[tail].any():
        assert voiced.sum() >= VOICED_FLOOR * tail.sum(), f"voiced on {voiced.sum()} of {tail.sum()}"
        limit = TOL_SHS
    else:
        limit = pt.AGREE_CENTS
    assert err.size == 0 or err.max() <= limit, (
        f"max {err.max():.1f} cents (limit {limit:.0f}), {(err > limit).sum()} of {err.size} voiced frames; "
        f"pYIN right on {pyin_right[tail].sum()} tail frames"
    )


@pytest.mark.parametrize(("drive", "mix", "mode", "f0", "sr"), DEFAULT_GRID)
def test_shs_reads_the_fundamental_of_the_clipped_tail(
    drive: int, mix: float, mode: str, f0: float, sr: int
) -> None:
    _check(drive, mix, mode, f0, sr)


@pytest.mark.slow
@pytest.mark.parametrize(("drive", "mix", "mode", "f0", "sr"), SLOW_GRID)
def test_shs_reads_the_fundamental_of_the_clipped_tail_full_grid(
    drive: int, mix: float, mode: str, f0: float, sr: int
) -> None:
    _check(drive, mix, mode, f0, sr)


# --------------------------------------------------------------------------- octave traps


def _even_heavy(p: np.ndarray) -> np.ndarray:
    """Harmonics 1, 2, 4 and 6 with the fundamental 6 dB under the second."""
    return 0.5 * np.sin(p) + np.sin(2 * p + 0.5) + 0.5 * np.sin(4 * p + 1.0) + 0.33 * np.sin(6 * p + 0.2)


TRAPS = {  # name: (body of the phase at f, stated answer as a multiple of f)
    "real_tone_at_2f_drive8": (lambda p: np.clip(8 * np.sin(2 * p), -1, 1), 2.0),
    "real_tone_at_2f_drive16": (lambda p: np.clip(16 * np.sin(2 * p), -1, 1), 2.0),
    "odd_only_near_square": (lambda p: np.clip(8 * np.sin(p), -1, 1), 1.0),
    "even_heavy": (lambda p: _even_heavy(p) / 2.0, 1.0),
    "inharmonic_2.41": (lambda p: (np.sin(p) + 10 ** (-12 / 20) * np.sin(2.41 * p + 0.4)) / 1.26, 1.0),
}
VARIANTS = ("plain", "at_-30dbfs", "noise_-40dbfs")


@pytest.mark.parametrize("f0", [45.0, 62.0])
@pytest.mark.parametrize("variant", VARIANTS)
@pytest.mark.parametrize("trap", list(TRAPS))
def test_shs_reads_the_stated_answer_on_octave_traps(trap: str, variant: str, f0: float) -> None:
    sr = 48000
    body, multiple = TRAPS[trap]
    t_s, phase, _ = _phase(f0, "steady", sr)
    x = 0.8 * body(phase) * _envelope(t_s)
    if variant == "at_-30dbfs":
        x = x * 10 ** (-30 / 20) / np.abs(x).max()
    elif variant == "noise_-40dbfs":
        x = x + 10 ** (-40 / 20) * np.random.default_rng(SEED).standard_normal(len(x))
    got = _run(x, sr)
    tail = _tail(got["t"])
    voiced = np.isfinite(got["shs"]) & tail
    assert voiced.sum() >= VOICED_FLOOR * tail.sum(), f"voiced on {voiced.sum()} of {tail.sum()}"
    err = np.abs(_cents(got["shs"], multiple * f0))[voiced]
    assert err.max() <= TOL_SHS, f"max {err.max():.1f} cents, median read {np.median(got['shs'][voiced]):.1f}"


# --------------------------------------------------------------------------- weak fundamental, printed


def test_weak_fundamental_is_reported_not_asserted() -> None:
    """Mix 0.10 and 0.12: counts for the decision entry (run with ``-s`` to read them).

    Nothing is asserted about the pitch; only the confidence output is checked (in ``_run``).
    """
    lines = []
    for drive, mix in itertools.product((8, 16), (0.10, 0.12)):
        right = octave = other = 0
        for f0 in F0S:
            got = _run(_octave_tail(f0, drive, mix, "steady", 48000)[0], 48000)
            voiced = np.isfinite(got["shs"]) & _tail(got["t"])
            if not voiced.any():
                other += 1
                continue
            cents = float(np.median(_cents(got["shs"], f0)[voiced]))
            if abs(cents) <= TOL_SHS:
                right += 1
            elif abs(cents - 1200.0) <= TOL_SHS:
                octave += 1
            else:
                other += 1
        assert right + octave + other == len(F0S)
        lines.append(
            f"weak fundamental drive {drive} mix {mix:.2f}: fundamental {right}, octave {octave}, "
            f"other or unvoiced {other} of {len(F0S)}"
        )
    print("\n" + "\n".join(lines))


# --------------------------------------------------------------------------- confidence on non-tones


def _noise(seed: int) -> np.ndarray:
    return 0.3 * np.random.default_rng(seed).standard_normal(48000)


def _click() -> np.ndarray:
    x = np.zeros(48000 // 2)
    n = int(0.02 * 48000)
    x[:n] = 0.8 * np.random.default_rng(SEED).standard_normal(n) * np.hanning(n)
    return x


def _shs(x: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    n = int(len(x) / 48000 * 1000 / pt.HOP_MS)
    f0, conf = pt.track_shs(x, 48000, n)
    _assert_confidence(f0, conf, n)
    return f0, conf


@pytest.mark.parametrize("seed", [1, 2, 3, 4, 5])
def test_shs_voices_at_most_10_percent_of_white_noise_frames(seed: int) -> None:
    f0, _ = _shs(_noise(seed))
    tracked = pt.grid(len(f0)) >= pt.TRACK_START_MS
    assert np.isfinite(f0)[tracked].mean() <= 0.10, f"voiced {np.isfinite(f0)[tracked].mean():.0%}"


def test_shs_confidence_on_a_20_ms_click() -> None:
    _shs(_click())


def test_shs_confidence_is_zero_on_silence() -> None:
    f0, conf = _shs(np.zeros(48000 // 2))
    assert conf.max() == 0.0 and np.isnan(f0).all()
