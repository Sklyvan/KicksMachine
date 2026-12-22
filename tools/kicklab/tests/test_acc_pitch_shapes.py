"""P2-ANA-014 on pitch curves and bodies that no model in ``kicklab.features.pitch`` was built from.

The acceptance fixture is a stretched exponential on a sine. These fixtures are not: two linear
segments with corners, a step, an undershoot, a rising tail, vibrato and 20 seeded random monotone
curves, on bodies whose second harmonic is up to 12 dB above the fundamental, an asymmetric body
and a noisy one. The oscillator phase is integrated sample by sample from the stated curve, so the
true pitch of every frame is known.

Assertions (pYIN alone):

* every *confident* frame from 30 to 375 ms is within 20 cents of the curve;
* confident frames are at least 70 percent of those frames, so abstaining does not pass;
* only around the pitch step, frames within 2 periods of it are counted but not judged.

A representative subset runs by default; the full grid is ``slow`` (``KICKLAB_RUN_SLOW=1``).
Synthetic fixtures only; no library audio.
"""

from __future__ import annotations

import warnings
from collections.abc import Callable
from dataclasses import dataclass
from functools import cache

import numpy as np
import pytest
from scipy.interpolate import PchipInterpolator

from kicklab.features import pitch as pt
from kicklab.tests.synth import KickSpec, amp_env
from kicklab.tests.test_acc_pitch import TOL_PYIN, _cents, _pesto

warnings.filterwarnings("ignore", category=RuntimeWarning)

LIVE_MS = (30.0, 375.0)  # as in test_acc_pitch_families
CONFIDENT_FLOOR = 0.7  # share of the live frames that must be confident
STEP_MS = 120.0
STEP_ST = 3.0
STEP_GUARD_PERIODS = 2.0
RANDOM_SEEDS = range(20)
MAX_RANDOM_SLOPE = 35.0  # cents per ms from 30 ms on: what a kick sweep does there, not a jump
NOISE_AMP = 10 ** (-40 / 20)  # -40 dBFS RMS


# --------------------------------------------------------------------------- curves (Hz over seconds)


@dataclass(frozen=True)
class Shape:
    """A pitch curve in Hz at seconds after the onset, and where it jumps (ms), if anywhere."""

    name: str
    curve: Callable[[np.ndarray], np.ndarray]
    step_ms: float | None = None


def _segments(points: list[tuple[float, float]]) -> Callable[[np.ndarray], np.ndarray]:
    """Linear in semitones between ``(ms, Hz)`` points, flat after the last one."""
    ms = np.array([p[0] for p in points])
    log_f = np.log2([p[1] for p in points])
    return lambda t: 2.0 ** np.interp(t * 1000.0, ms, log_f)


def _fall(f_start: float, f_end: float, tau_ms: float, t: np.ndarray) -> np.ndarray:
    return f_end * (f_start / f_end) ** np.exp(-t * 1000.0 / tau_ms)


def _step_down(t: np.ndarray) -> np.ndarray:
    return _fall(300.0, 65.0, 20.0, t) * np.where(t * 1000.0 < STEP_MS, 1.0, 2.0 ** (-STEP_ST / 12))


def _rising_tail(t: np.ndarray) -> np.ndarray:
    rise = np.clip((t - 0.15) / 0.2, 0.0, 1.0)  # 150 to 350 ms
    return _fall(300.0, 55.0, 20.0, t) * (62.0 / 55.0) ** rise


def _vibrato(t: np.ndarray) -> np.ndarray:
    return _fall(300.0, 55.0, 25.0, t) * 2.0 ** (30.0 / 1200.0 * np.sin(2 * np.pi * 6.0 * t))


def _random_monotone(seed: int) -> Callable[[np.ndarray], np.ndarray]:
    """Falling curve through 2 to 4 knots after the onset (linear for even seeds, PCHIP for odd).

    Start 150 to 500 Hz, end 40 to 75 Hz, reached between 80 and 250 ms. Draws are repeated until
    the knots are at least 20 ms apart and the slope from 30 ms on stays below ``MAX_RANDOM_SLOPE``.
    """
    rng = np.random.default_rng(4000 + seed)
    probe_ms = np.arange(LIVE_MS[0], 300.0, 1.0)
    for _ in range(10_000):
        f_start, f_end = rng.uniform(150.0, 500.0), rng.uniform(40.0, 75.0)
        n_knots = int(rng.integers(2, 5))
        last = rng.uniform(80.0, 250.0)
        ms = np.r_[0.0, np.sort(rng.uniform(20.0, last - 20.0, n_knots - 1)), last]
        if np.diff(ms).min() < 20.0:
            continue
        inner = np.sort(rng.uniform(np.log2(f_end), np.log2(f_start), n_knots - 1))[::-1]
        log_f = np.r_[np.log2(f_start), inner, np.log2(f_end)]
        if seed % 2:
            spline = PchipInterpolator(ms, log_f)

            def curve(t: np.ndarray, s: PchipInterpolator = spline, end: float = last) -> np.ndarray:
                return 2.0 ** s(np.clip(t * 1000.0, 0.0, end))

        else:
            curve = _segments(list(zip(ms, 2.0**log_f, strict=True)))
        slope = np.abs(np.diff(1200.0 * np.log2(curve(probe_ms / 1000.0))))
        if slope.max() <= MAX_RANDOM_SLOPE:
            return curve
    raise AssertionError(f"no admissible curve for seed {seed}")


NAMED = (
    Shape("two_segments", _segments([(0.0, 350.0), (60.0, 220.0), (140.0, 55.0)])),
    Shape("step_down", _step_down, STEP_MS),
    Shape("undershoot", _segments([(0.0, 300.0), (100.0, 55.0 * 2 ** (-2 / 12)), (200.0, 55.0)])),
    Shape("rising_tail", _rising_tail),
    Shape("vibrato", _vibrato),
)
SHAPES = {s.name: s for s in (*NAMED, *(Shape(f"random_{k:02d}", _random_monotone(k)) for k in RANDOM_SEEDS))}


# --------------------------------------------------------------------------- bodies (of the phase)


def _peak_normalised(fn: Callable[[np.ndarray], np.ndarray]) -> Callable[[np.ndarray], np.ndarray]:
    """``fn`` of the phase with its DC over one cycle removed and a peak of 1."""
    cycle = fn(np.linspace(0.0, 2 * np.pi, 4096, endpoint=False))
    dc = cycle.mean()
    peak = np.abs(cycle - dc).max()
    return lambda p: (fn(p) - dc) / peak


BODIES = {
    name: _peak_normalised(fn)
    for name, fn in {
        "sine": np.sin,
        "tanh4": lambda p: np.tanh(4 * np.sin(p)),
        "h2_6db": lambda p: np.sin(p) + 10 ** (6 / 20) * np.sin(2 * p + 0.5),
        "h2_12db": lambda p: np.sin(p) + 10 ** (12 / 20) * np.sin(2 * p + 0.5),
        "asym": lambda p: np.tanh(3 * np.sin(p) + 1.0),
        "tanh4_noise": lambda p: np.tanh(4 * np.sin(p)),
    }.items()
}


def _signal(shape: str, body: str, sr: int) -> np.ndarray:
    """0.6 s kick from its onset with a click, like ``test_acc_pitch_families._sweep``."""
    t = np.arange(int(0.6 * sr)) / sr
    phase = 2 * np.pi * np.cumsum(SHAPES[shape].curve(t)) / sr
    y = 0.8 * BODIES[body](phase) * amp_env(KickSpec(), t)
    k = int(0.003 * sr)
    y[:k] += 0.3 * np.random.default_rng(0).standard_normal(k) * np.hanning(k)
    if body.endswith("_noise"):
        y = y + NOISE_AMP * np.random.default_rng(1).standard_normal(len(y))
    return y


# --------------------------------------------------------------------------- the grid


def _full_grid() -> list[tuple[str, str, int]]:
    cases = [(shape, body) for shape in SHAPES for body in BODIES]
    grid = [(shape, body, 48000) for shape, body in cases]
    # a third of the cases also at the other rates, on a diagonal so that every body and shape is in it
    third = [(s, b) for i, s in enumerate(SHAPES) for j, b in enumerate(BODIES) if (i + j) % 3 == 0]
    grid += [(shape, body, sr) for shape, body in third for sr in (44100, 96000)]
    return grid


FULL_GRID = _full_grid()
_BODY_NAMES = tuple(BODIES)
DEFAULT_GRID = sorted(
    {(s.name, body, 48000) for s in NAMED for body in ("sine", "h2_12db")}
    | {(f"random_{k:02d}", _BODY_NAMES[k % len(_BODY_NAMES)], 48000) for k in range(0, 20, 2)}
    | {
        ("two_segments", "h2_6db", 48000),
        ("step_down", "asym", 48000),
        ("undershoot", "tanh4_noise", 48000),
        ("rising_tail", "tanh4", 48000),
        ("two_segments", "sine", 44100),
        ("vibrato", "h2_6db", 96000),
    }
)
SLOW_GRID = [case for case in FULL_GRID if case not in set(DEFAULT_GRID)]


def test_the_grid_holds_what_it_claims() -> None:
    assert len(SHAPES) == len(NAMED) + 20 and len(BODIES) == 6
    assert set(DEFAULT_GRID) <= set(FULL_GRID)
    assert len(FULL_GRID) == 25 * 6 + 2 * 50
    for k in (44100, 96000):
        assert {b for _, b, sr in FULL_GRID if sr == k} == set(BODIES)
        assert {s for s, _, sr in FULL_GRID if sr == k} == set(SHAPES)
    t = np.linspace(0.03, 0.375, 400)
    for k in RANDOM_SEEDS:
        f = SHAPES[f"random_{k:02d}"].curve(np.linspace(0.0, 0.6, 2000))
        assert np.all(np.diff(f) <= 1e-9) and 40.0 <= f[-1] <= 75.0 and 150.0 <= f[0] <= 500.0
        assert not np.allclose(SHAPES[f"random_{k:02d}"].curve(t), f[-1])  # still moving after 30 ms


def _check(shape: str, body: str, sr: int) -> None:
    x = _signal(shape, body, sr)
    n = int(len(x) / sr * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    true = SHAPES[shape].curve(t / 1000.0)
    f0, prob = pt.track_pyin(x, sr, n)
    live = (t >= LIVE_MS[0]) & (t < LIVE_MS[1])
    confident = np.isfinite(f0) & (prob >= pt.PYIN_CONFIDENT) & live
    floor = int(np.ceil(CONFIDENT_FLOOR * live.sum()))
    assert confident.sum() >= floor, f"{confident.sum()} confident frames of {live.sum()}, need {floor}"
    judged = confident.copy()
    step = SHAPES[shape].step_ms
    if step is not None:
        period_ms = 1000.0 / float(SHAPES[shape].curve(np.array([(step + 1.0) / 1000.0]))[0])
        judged &= np.abs(t - step) > STEP_GUARD_PERIODS * period_ms
        assert judged.sum() >= 40
    err = np.abs(_cents(f0, true))[judged]
    worst = t[judged][np.argmax(err)]
    assert err.max() < TOL_PYIN, (
        f"max {err.max():.1f} cents at {worst:.0f} ms, {(err >= TOL_PYIN).sum()} of {judged.sum()} frames off"
    )


@pytest.mark.parametrize(("shape", "body", "sr"), DEFAULT_GRID)
def test_pyin_within_20_cents_on_shapes_not_drawn_from_the_design(shape: str, body: str, sr: int) -> None:
    _check(shape, body, sr)


@pytest.mark.slow
@pytest.mark.parametrize(("shape", "body", "sr"), SLOW_GRID)
def test_pyin_within_20_cents_on_the_full_shape_grid(shape: str, body: str, sr: int) -> None:
    _check(shape, body, sr)


# --------------------------------------------------------------------------- 30 ms rule and determinism

EDGE_SHAPES = ("two_segments", "step_down", "rising_tail")


@cache
def _edge_signal(shape: str) -> tuple[np.ndarray, int]:
    """The tanh body of ``shape`` behind 10 ms of silence, and the onset sample."""
    sr = 48000
    onset = int(0.01 * sr)
    return np.concatenate([np.zeros(onset), _signal(shape, "tanh4", sr)]), onset


@pytest.mark.parametrize("shape", EDGE_SHAPES)
def test_frames_before_30ms_are_never_tracked_on_the_new_shapes(
    shape: str, monkeypatch: pytest.MonkeyPatch
) -> None:
    _pesto()
    x, onset = _edge_signal(shape)
    fitted: list[tuple[np.ndarray, np.ndarray]] = []
    real_fit = pt.fit_envelope

    def spy(t: np.ndarray, m: np.ndarray) -> dict[str, float]:
        fitted.append((np.asarray(t).copy(), np.asarray(m).copy()))
        return real_fit(t, m)

    monkeypatch.setattr(pt, "fit_envelope", spy)
    res = pt.track_pitch(x, 48000, onset, onset + 24000, 5.0, 120.0, use_pesto=True)
    early = res.t_ms < pt.TRACK_START_MS
    assert early.sum() == 6
    for name, f in res.raw.items():
        assert np.isnan(f[early]).all(), name
        assert np.isfinite(f[~early]).sum() > 30, name  # tracking does run from 30 ms
    assert np.isnan(res.midi[early]).all()
    assert (res.confidence[early] == 0).all() and not res.rejected[early].any()
    assert len(fitted) == 1
    t_fit, m_fit = fitted[0]
    assert np.isnan(m_fit[t_fit < pt.TRACK_START_MS]).all()


@pytest.mark.parametrize("shape", EDGE_SHAPES)
def test_audio_before_the_analysis_start_is_never_used_on_the_new_shapes(shape: str) -> None:
    x, onset = _edge_signal(shape)
    cut = onset + round(pt.context_start(5.0) * 48)
    garbage = x.copy()
    garbage[:cut] = np.random.default_rng(1).uniform(-1, 1, cut)
    a = pt.track_pitch(x, 48000, onset, onset + 24000, 5.0, 120.0, use_pesto=False)
    b = pt.track_pitch(garbage, 48000, onset, onset + 24000, 5.0, 120.0, use_pesto=False)
    np.testing.assert_array_equal(a.midi, b.midi)
    for name in a.raw:
        np.testing.assert_array_equal(a.raw[name], b.raw[name], err_msg=name)


def test_pyin_is_deterministic_on_a_shape_with_corners() -> None:
    x = _signal("two_segments", "h2_6db", 48000)
    n = int(len(x) / 48000 * 1000 / pt.HOP_MS)
    a, b = pt.track_pyin(x, 48000, n), pt.track_pyin(x.copy(), 48000, n)
    np.testing.assert_array_equal(a[0], b[0])
    np.testing.assert_array_equal(a[1], b[1])
