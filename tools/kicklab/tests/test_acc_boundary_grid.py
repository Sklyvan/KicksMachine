"""P2-ANA-013 re-run checks of the third PR #19 evaluation (BLOCKED P2-ANA-013, D-270 to D-273).

1. The probe grid: 3 rates x 8 bodies x 2 pitch ramps x 7 envelope modes x 6 perturbations = 2016
   kicks with a 10 ms tok and a 120 ms punch/tail boundary, each read within 5 ms. One body has its
   second harmonic 6 dB above the fundamental (``h2loud``), so it crosses zero four times per cycle.
   The full grid is ``slow`` (``KICKLAB_RUN_SLOW=1``); the default run keeps every h2loud case at
   48 kHz, h2loud at the other rates with and without noise, and every body once per mode.
2. The tremolo kick (seed 16): sine, tail 70.1 Hz, exponential pitch fall with a 23 ms time constant,
   500 ms hold, 25 Hz tremolo at 30 percent, at 7 phases of the modulation. Its pitch has no kink
   and its envelope no corner, so the boundary is the time the pitch settles within one semitone
   (the definition of ``pitch_settle_ms``): 78.35 ms, read within 5 ms at every phase, in
   ``segment`` and end to end through ``analyze_signal``, whose AM must then read 25 Hz and 30 %.

The fixture builder is written here, independently of ``segment``: a body of fixed shape driven by
a phase whose frequency falls from 220 Hz to the tail pitch until the boundary, then holds.
"""

from __future__ import annotations

import itertools
import warnings

import numpy as np
import pytest

from kicklab.features import segment
from kicklab.tests.synth import KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)

BOUNDARY_MS = 120.0
TOK_MS = 10.0
TOL_MS = 5.0
RATES = (44100, 48000, 96000)
BODIES = ("sine", "tanh2", "tanh4", "tanh8", "saw", "square", "asym", "h2loud")
RAMPS = ("log", "lin")
MODES = {
    "slope_tau40": {"mode": "slope", "tau_punch": 40.0},
    "slope_tau80": {"mode": "slope", "tau_punch": 80.0},
    "equal_decay": {"mode": "slope", "tau_punch": 200.0},
    "step_0db": {"mode": "step", "step_db": 0.0},
    "step_-2db": {"mode": "step", "step_db": -2.0},
    "step_-12db": {"mode": "step", "step_db": -12.0},
    "step_-24db": {"mode": "step", "step_db": -24.0},
}
PERTURBATIONS = ("none", "noise_-60dbfs", "dc_0.01", "one_nan", "tail_45hz", "tail_65hz")


def body_wave(body: str, phase: np.ndarray, freq: np.ndarray, sr: int) -> np.ndarray:
    """Body of fixed shape at ``phase`` (``freq`` limits the additive saw and square to 0.45 sr)."""
    s = np.sin(phase)
    if body == "sine":
        return s
    if body.startswith("tanh"):
        drive = float(body[4:])
        return np.tanh(drive * s) / np.tanh(drive)
    if body in ("saw", "square"):
        out = np.zeros_like(phase)
        for h in range(1, 60):
            if body == "square" and h % 2 == 0:
                continue
            out += np.where(h * freq < 0.45 * sr, np.sin(h * phase) / h, 0.0)
        return out / np.abs(out).max()
    if body == "asym":
        y = np.tanh(2.0 * (s + 0.3)) - np.tanh(0.6)
    elif body == "h2loud":
        y = 0.5 * s + 1.0 * np.sin(2.0 * phase)  # second harmonic 6 dB above the fundamental
    else:
        raise ValueError(body)
    return y / np.abs(y).max()


def probe_kick(
    sr: int,
    body: str,
    ramp: str = "log",
    mode: str = "slope",
    tau_punch: float = 40.0,
    tau_tail: float = 200.0,
    step_db: float = -12.0,
    f_end: float = 55.0,
    punch_ms: float = BOUNDARY_MS,
    lead_ms: float = 10.0,
    phase0: float = 0.0,
) -> np.ndarray:
    """Kick with a 10 ms noise tok and a punch/tail boundary at ``punch_ms``, at any rate.

    The pitch falls from 220 Hz to ``f_end`` (log: linear in semitones; lin: linear in Hz) and holds
    from ``punch_ms`` on. ``mode="slope"``: the punch decays with ``tau_punch`` and the tail with
    ``tau_tail`` from the level reached; ``mode="step"``: a flat punch that steps by ``step_db``.
    ``phase0`` is the phase of the body at the first sample.
    """
    n = int(0.7 * sr)
    ms = np.arange(n) / sr * 1000.0
    u = np.clip(ms / punch_ms, 0.0, 1.0)
    freq = 220.0 * (f_end / 220.0) ** u if ramp == "log" else 220.0 + (f_end - 220.0) * u
    phase = phase0 + 2 * np.pi * np.cumsum(freq) / sr
    if mode == "slope":
        amp = np.where(
            ms < punch_ms,
            np.exp(-ms / tau_punch),
            np.exp(-punch_ms / tau_punch) * np.exp(-(ms - punch_ms) / tau_tail),
        )
    else:
        amp = np.where(ms < punch_ms, 1.0, 10 ** (step_db / 20) * np.exp(-(ms - punch_ms) / tau_tail))
    y = 0.8 * body_wave(body, phase, freq, sr) * amp
    k, edge = int(TOK_MS * sr / 1000), int(0.0005 * sr)
    gate = np.ones(k)
    gate[:edge] = np.sin(np.linspace(0, np.pi / 2, edge)) ** 2
    gate[-edge:] = np.cos(np.linspace(0, np.pi / 2, edge)) ** 2
    y[:k] += 0.5 * np.random.default_rng(0).standard_normal(k) * gate
    return np.concatenate([np.zeros(int(lead_ms * sr / 1000)), y])


def grid_kick(sr: int, body: str, ramp: str, mode: str, perturbation: str) -> np.ndarray:
    """One probe of the grid."""
    f_end = {"tail_45hz": 45.0, "tail_65hz": 65.0}.get(perturbation, 55.0)
    x = probe_kick(sr, body, ramp, f_end=f_end, **MODES[mode])
    if perturbation == "noise_-60dbfs":
        x = x + 1e-3 * np.random.default_rng(7).standard_normal(len(x))
    elif perturbation == "dc_0.01":
        x = x + 0.01
    elif perturbation == "one_nan":
        x = x.copy()
        x[int(0.25 * sr)] = np.nan
    return x


def _check_grid_case(sr: int, body: str, ramp: str, mode: str, perturbation: str) -> None:
    seg = segment.segment(grid_kick(sr, body, ramp, mode, perturbation), sr)
    assert seg.tok_ms == pytest.approx(TOK_MS, abs=TOL_MS)
    assert seg.boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)
    assert seg.tok_ms <= seg.boundary_ms <= seg.useful_ms


FULL_GRID = list(itertools.product(RATES, BODIES, RAMPS, MODES, PERTURBATIONS))
DEFAULT_GRID = sorted(
    {(48000, "h2loud", r, m, p) for r in RAMPS for m in MODES for p in PERTURBATIONS}
    | {
        (sr, "h2loud", r, m, p)
        for sr in (44100, 96000)
        for r in RAMPS
        for m in MODES
        for p in PERTURBATIONS[:2]
    }
    | {(48000, b, "log", m, "none") for b in BODIES for m in MODES}
)


@pytest.mark.parametrize(("sr", "body", "ramp", "mode", "perturbation"), DEFAULT_GRID)
def test_boundary_grid_subset_within_5_ms(
    sr: int, body: str, ramp: str, mode: str, perturbation: str
) -> None:
    """Acceptance (10 ms tok, 120 ms boundary within 5 ms): every h2loud case at 48 kHz and more."""
    _check_grid_case(sr, body, ramp, mode, perturbation)


@pytest.mark.slow
@pytest.mark.parametrize(("sr", "body", "ramp", "mode", "perturbation"), FULL_GRID)
def test_boundary_full_2016_probe_grid_within_5_ms(
    sr: int, body: str, ramp: str, mode: str, perturbation: str
) -> None:
    """Acceptance re-run of the evaluator's 2016-probe grid (``KICKLAB_RUN_SLOW=1``)."""
    _check_grid_case(sr, body, ramp, mode, perturbation)


@pytest.mark.parametrize("seed", [101, 102, 103, 104, 105])
@pytest.mark.parametrize("mode", list(MODES))
def test_h2loud_boundary_under_noise_for_other_seeds(mode: str, seed: int) -> None:
    """-60 dBFS noise with seeds other than the grid's, on the body whose pattern has 4 crossings."""
    x = probe_kick(48000, "h2loud", "log", **MODES[mode])
    x = x + 1e-3 * np.random.default_rng(seed).standard_normal(len(x))
    assert segment.segment(x, 48000).boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)


OTHER_PATTERNS = {
    "h2_10db": lambda p: 0.3 * np.sin(p) + np.sin(2 * p),
    "h2_phase": lambda p: 0.5 * np.sin(p) + np.sin(2 * p + 0.7),
    "h3loud": lambda p: 0.5 * np.sin(p) + np.sin(3 * p),
    "h2_clipped": lambda p: np.tanh(2 * (0.5 * np.sin(p) + np.sin(2 * p))),
}


@pytest.mark.parametrize("punch_ms", [90.0, 150.0])
@pytest.mark.parametrize("mode", ["slope_tau80", "equal_decay", "step_0db", "step_-2db"])
@pytest.mark.parametrize("ramp", RAMPS)
@pytest.mark.parametrize("shape", list(OTHER_PATTERNS))
def test_boundary_of_bodies_with_four_or_six_crossings_per_cycle(
    shape: str, ramp: str, mode: str, punch_ms: float
) -> None:
    """Louder second or third harmonic, a phase offset between them, a clipper after them."""
    sr = 48000
    n = int(0.7 * sr)
    ms = np.arange(n) / sr * 1000.0
    u = np.clip(ms / punch_ms, 0.0, 1.0)
    freq = 220.0 * 0.25**u if ramp == "log" else 220.0 - 165.0 * u
    phase = 2 * np.pi * np.cumsum(freq) / sr
    kw = MODES[mode]
    tau_punch = kw.get("tau_punch", 40.0)
    if kw["mode"] == "slope":
        amp = np.where(
            ms < punch_ms, np.exp(-ms / tau_punch), np.exp(-punch_ms / tau_punch - (ms - punch_ms) / 200)
        )
    else:
        amp = np.where(ms < punch_ms, 1.0, 10 ** (kw["step_db"] / 20) * np.exp(-(ms - punch_ms) / 200))
    body = OTHER_PATTERNS[shape](phase)
    x = 0.8 * body / np.abs(body).max() * amp
    x[:480] += 0.5 * np.random.default_rng(1).standard_normal(480) * np.hanning(480)
    x = np.concatenate([np.zeros(480), x])
    assert segment.segment(x, sr).boundary_ms == pytest.approx(punch_ms, abs=TOL_MS)


# --------------------------------------------------------------------------- tremolo, seed 16

TREMOLO_PHASES = [2 * np.pi * k / 7 for k in range(7)]
TREMOLO_SETTLE_MS = 23.0 * np.log(12 * np.log2(400.0 / 70.1))  # one semitone above the tail: 78.35 ms


def tremolo_kick(phase: float | None, rate: float = 25.0, depth: float = 0.3) -> np.ndarray:
    """Seed 16 of the evaluator's AM probe; ``phase=None`` is the same kick without tremolo."""
    x = make_kick(KickSpec(wave="sine", f_end=70.1, tau_ms=23.0, hold_ms=500, length_ms=700, seed=16))
    if phase is None:
        return x
    t = np.arange(len(x)) / 48000
    return x * (1 + depth * np.sin(2 * np.pi * rate * t + phase))


@pytest.mark.parametrize("phase", [None, *TREMOLO_PHASES], ids=["none"] + [f"phase{k}" for k in range(7)])
def test_tremolo_kick_boundary_is_the_pitch_settle_time_at_every_phase(phase: float | None) -> None:
    """No kink and no envelope corner: the boundary is where the pitch settles, whatever the tremolo."""
    seg = segment.segment(tremolo_kick(phase), 48000)
    assert seg.boundary_ms == pytest.approx(TREMOLO_SETTLE_MS, abs=TOL_MS)
    assert seg.boundary_source == "settle"


def _check_tremolo_end_to_end(phase: float) -> None:
    from kicklab.analyze import analyze_signal

    x = tremolo_kick(phase)
    x = x / np.max(np.abs(x)) * 0.9
    out = analyze_signal(x[:, None], 48000, "kick", None, None, use_pesto=False)
    assert out["seg_boundary_ms"] == pytest.approx(TREMOLO_SETTLE_MS, abs=TOL_MS)
    assert out["am_rate_hz"] == pytest.approx(25.0, abs=1.0)
    assert out["am_depth_pct"] == pytest.approx(30.0, abs=5.0)


@pytest.mark.parametrize("k", [0, 3])
def test_tremolo_kick_end_to_end_subset(k: int) -> None:
    """Through ``analyze_signal``: boundary, then the AM rate and depth of P2-ANA-022 (2 phases)."""
    _check_tremolo_end_to_end(TREMOLO_PHASES[k])


@pytest.mark.slow
@pytest.mark.parametrize("k", range(7))
def test_tremolo_kick_end_to_end_at_all_7_phases(k: int) -> None:
    """Through ``analyze_signal`` at every phase (``KICKLAB_RUN_SLOW=1``)."""
    _check_tremolo_end_to_end(TREMOLO_PHASES[k])


@pytest.mark.parametrize("phase", [0.0, 2.0, 4.0])
@pytest.mark.parametrize(("rate", "depth"), [(6.0, 0.3), (12.0, 0.5), (25.0, 0.5)])
@pytest.mark.parametrize(("wave", "tau_ms"), [("sine", 40.0), ("tanh", 23.0), ("saw", 23.0)])
def test_tremolo_of_other_rates_depths_and_waves_does_not_move_the_boundary(
    wave: str, tau_ms: float, rate: float, depth: float, phase: float
) -> None:
    """Slow and deep tremolo, slower pitch falls and rich bodies: the boundary stays at the settle time."""
    x = make_kick(KickSpec(wave=wave, f_end=45.0, tau_ms=tau_ms, hold_ms=500, length_ms=700))
    x = x * (1 + depth * np.sin(2 * np.pi * rate * np.arange(len(x)) / 48000 + phase))
    settle = tau_ms * np.log(12 * np.log2(400.0 / 45.0))
    assert segment.segment(x, 48000).boundary_ms == pytest.approx(settle, abs=TOL_MS)


# --------------------------------------------------------------------------- units of the fix


def _crossings(x: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    x = segment.sanitise(x, sr)
    onset = segment.find_onset(x)
    t, d = segment._zero_crossings(x[onset : onset + int(0.53 * sr)], sr)
    keep = (t >= 16.0) & (t <= 500.0)
    return t[keep], d[keep]


def test_a_louder_second_harmonic_is_a_pattern_of_four_crossings() -> None:
    """The phase model of D-219 (pattern of 2) leaves 0.36 rad on a steady h2loud tail; 4 leaves none."""
    t, d = _crossings(probe_kick(48000, "h2loud"), 48000)
    assert segment._end_pattern_rms(t, d, 2) > 0.3
    assert segment._end_pattern_rms(t, d, 4) < 0.01
    t, d = _crossings(probe_kick(48000, "sine"), 48000)
    assert segment._end_pattern_rms(t, d, 2) < 0.01


@pytest.mark.parametrize("tau_ms", [15.0, 23.0, 40.0, 60.0])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_settle_time_of_an_exponential_fall_within_2_ms(wave: str, tau_ms: float) -> None:
    x = make_kick(KickSpec(wave=wave, f_end=50.0, tau_ms=tau_ms, hold_ms=500, length_ms=700))
    t, d = _crossings(x, 48000)
    expected = tau_ms * np.log(12 * np.log2(400.0 / 50.0))
    assert segment.settle_time(t, d, 2) == pytest.approx(expected, abs=2.0)


def test_settle_time_is_nan_for_a_steady_tone_a_rise_and_a_wrong_pattern() -> None:
    sr = 48000
    ms = np.arange(int(0.6 * sr)) / sr * 1000
    steady = np.sin(2 * np.pi * 55.0 * ms / 1000)
    t, d = _crossings(np.concatenate([np.zeros(480), steady]), sr)
    assert np.isnan(segment.settle_time(t, d, 2))
    rise = np.sin(2 * np.pi * np.cumsum(np.clip(40 + ms, 40, 120)) / sr)
    t, d = _crossings(np.concatenate([np.zeros(480), rise]), sr)
    assert np.isnan(segment.settle_time(t, d, 2))
    t, d = _crossings(probe_kick(sr, "h2loud"), sr)
    assert np.isnan(segment.settle_time(t, d, 2))  # the pattern of 2 does not hold on this body
    assert np.isfinite(segment.settle_time(t, d, 4))


def test_settle_time_refuses_a_track_with_a_stray_pair_of_crossings() -> None:
    x = make_kick(KickSpec(wave="sine", f_end=50.0, tau_ms=23.0, hold_ms=500, length_ms=700))
    t, d = _crossings(x, 48000)
    assert np.isfinite(segment.settle_time(t, d, 2))
    i = int(np.searchsorted(t, 300.0))
    t2 = np.insert(t, i, [t[i] - 0.3, t[i] - 0.2])
    d2 = np.insert(d, i, [-d[i - 1], d[i - 1]])
    assert np.isnan(segment.settle_time(t2, d2, 2))


def test_a_fine_scan_minimum_on_the_edge_of_the_scan_is_not_sharp(monkeypatch: pytest.MonkeyPatch) -> None:
    """A stray crossing pair late in the track misleads the coarse scan; the edge answer must not count.

    -60 dBFS noise (the grid's seed) on a slowly decaying h2loud kick at 44.1 kHz puts a stray pair
    of crossings near 475 ms. The coarse scan of the raw crossings then lands near 158 ms, the fine
    scan (25 ms either side) cannot reach 120 ms and its best break is its first one. With a single
    fine scan that edge answer must have an infinite width; the rescans of D-274 then reach the true
    break, which must be sharp.
    """
    sr = 44100
    x = grid_kick(sr, "h2loud", "lin", "step_0db", "noise_-60dbfs")
    t, d = _crossings(x, sr)
    with monkeypatch.context() as patch:
        patch.setattr(segment, "SWEEP_FINE_RECENTRE", 1)
        when, _, _, _, width = segment._fit_sweep_end(t, d, 4)
    assert abs(when - BOUNDARY_MS) > TOL_MS
    assert width == np.inf
    when, _, _, _, width = segment._fit_sweep_end(t, d, 4)
    assert when == pytest.approx(BOUNDARY_MS, abs=TOL_MS)
    assert width <= segment.SWEEP_MAX_WIDTH_MS
    assert segment.segment(x, sr).boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)


def test_boundary_source_names_the_cue() -> None:
    assert segment.segment(probe_kick(48000, "sine"), 48000).boundary_source == "sweep_end"
    assert segment.segment(tremolo_kick(None), 48000).boundary_source == "settle"
    sr = 48000
    ms = np.arange(int(0.6 * sr)) / sr * 1000
    steady = (
        0.8 * np.sin(2 * np.pi * 55.0 * ms / 1000) * np.where(ms < 120, 1.0, 0.3 * np.exp(-(ms - 120) / 200))
    )
    src = segment.segment(np.concatenate([np.zeros(480), steady]), sr).boundary_source
    assert src in {"level_drop", "knee"}


@pytest.mark.parametrize("gate", [(300.0, 150.0), (150.0, 2.0), (0.0, 500.0)], ids=["fade", "cut", "decay"])
@pytest.mark.parametrize("f_end", [45.0, 55.0, 70.0])
@pytest.mark.parametrize("shape", list(OTHER_PATTERNS))
def test_a_steady_tone_with_a_longer_pattern_has_no_sweep_end_and_no_settle_time(
    shape: str, f_end: float, gate: tuple[float, float]
) -> None:
    """Longer patterns add offsets; a steady tone must still read as no sweep end (D-219 rule)."""
    sr = 48000
    hold, release = gate
    ms = np.arange(int(0.7 * sr)) / sr * 1000
    body = OTHER_PATTERNS[shape](2 * np.pi * f_end * ms / 1000)
    rel = np.where(ms <= hold, 0.0, -60.0 * (ms - hold) / release)
    x = np.concatenate([np.zeros(480), 0.8 * body / np.abs(body).max() * 10 ** (rel / 20)])
    onset = segment.find_onset(x)
    sweep = segment.sweep_end(x, sr, onset, 15.0, 500.0)
    assert not sweep.clear
    assert np.isnan(sweep.settle_ms)


def test_pattern_and_settle_helpers_on_empty_and_tiny_tracks() -> None:
    empty = np.zeros(0)
    assert segment._end_pattern_rms(empty, empty, 2) == np.inf
    assert segment._end_pattern_rms(empty, empty, 4) == np.inf
    assert np.isnan(segment.settle_time(empty, empty, 2))
    t = np.array([20.0, 30.0, 40.0])
    assert np.isnan(segment.settle_time(t, np.array([1.0, -1.0, 1.0]), 4))
    assert segment.segment(np.zeros(48000), 48000).boundary_source in {"flux_knee", "knee", "level_drop"}


# --------------------------------------------------------------------------- noise seeds and start phases
# PR #41 evaluation round 1: the grid above uses one noise realisation (seed 7) and start phase 0. The
# asym body with a punch decaying at tau 80 ms read 18.7 ms under other seeds and phases (D-274).

START_PHASES = [0.0, 0.5, 1.6, 2.7, 3.8, 4.9, 6.0]
NOISE_SEEDS = range(30)


def noisy_kick(sr: int, body: str, ramp: str, mode: str, seed: int, phase0: float) -> np.ndarray:
    """A grid kick at start phase ``phase0`` with -60 dBFS Gaussian noise of ``seed``."""
    x = probe_kick(sr, body, ramp, phase0=phase0, **MODES[mode])
    return x + 1e-3 * np.random.default_rng(seed).standard_normal(len(x))


def _check_noisy(sr: int, body: str, ramp: str, mode: str, seed: int, phase0: float) -> None:
    seg = segment.segment(noisy_kick(sr, body, ramp, mode, seed, phase0), sr)
    assert seg.boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)


@pytest.mark.parametrize("phase0", START_PHASES)
@pytest.mark.parametrize("seed", NOISE_SEEDS)
def test_asym_slow_punch_under_noise_for_30_seeds_and_7_start_phases(seed: int, phase0: float) -> None:
    """Acceptance family of the evaluator's miss: asym, log ramp, punch tau 80 ms, -60 dBFS, 48 kHz."""
    _check_noisy(48000, "asym", "log", "slope_tau80", seed, phase0)


NOISY_FULL = [
    (sr, body, ramp, mode, seed, START_PHASES[seed % 7])
    for sr, body, ramp, mode, seed in itertools.product(RATES, BODIES, RAMPS, MODES, NOISE_SEEDS)
]


@pytest.mark.slow
@pytest.mark.parametrize(("sr", "body", "ramp", "mode", "seed", "phase0"), NOISY_FULL)
def test_noise_family_of_the_grid_for_30_seeds_across_7_start_phases(
    sr: int, body: str, ramp: str, mode: str, seed: int, phase0: float
) -> None:
    """Every rate, body, ramp and mode at -60 dBFS: 30 noise seeds, start phases cycling over 7."""
    _check_noisy(sr, body, ramp, mode, seed, phase0)


@pytest.mark.slow
@pytest.mark.parametrize(("sr", "body", "ramp", "mode", "perturbation"), FULL_GRID)
def test_boundary_full_grid_at_a_start_phase_per_probe(
    sr: int, body: str, ramp: str, mode: str, perturbation: str
) -> None:
    """The 2016-probe grid with the body starting at one of 7 phases (boundary only, see BLOCKERS NOTE)."""
    index = FULL_GRID.index((sr, body, ramp, mode, perturbation))
    f_end = {"tail_45hz": 45.0, "tail_65hz": 65.0}.get(perturbation, 55.0)
    x = probe_kick(sr, body, ramp, f_end=f_end, phase0=START_PHASES[index % 7], **MODES[mode])
    if perturbation == "noise_-60dbfs":
        x = x + 1e-3 * np.random.default_rng(index).standard_normal(len(x))
    elif perturbation == "dc_0.01":
        x = x + 0.01
    elif perturbation == "one_nan":
        x = x.copy()
        x[int(0.25 * sr)] = np.nan
    assert segment.segment(x, sr).boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)


def test_a_misled_coarse_scan_is_rescanned_around_the_fine_answer() -> None:
    """A stray pair near 491 ms sends the coarse scan to 153 ms; the fine scan (128 to 178 ms) then put a
    clean-looking kink at 129.2 ms, 1 ms inside its edge. Scanning again around it finds 120 ms (D-274)."""
    sr = 48000
    x = probe_kick(sr, "asym", "lin", mode="step", step_db=0.0, phase0=0.5, lead_ms=7.0)
    x = x + 1e-3 * np.random.default_rng(2).standard_normal(len(x))
    assert segment.segment(x, sr).boundary_ms == pytest.approx(BOUNDARY_MS, abs=TOL_MS)


def test_a_pattern_holds_under_noise_jitter_but_not_when_it_is_the_wrong_one() -> None:
    """Noise at the quiet end jitters crossings by a few hundredths of a radian; a wrong pattern leaves
    far more, which the pattern twice as long removes (D-274)."""
    x = noisy_kick(48000, "asym", "log", "slope_tau80", 18, 0.0)
    xs = segment.sanitise(x, 48000)
    on = segment.find_onset(xs)
    t, d = segment._zero_crossings(segment.limited_track(xs[on : on + int(0.53 * 48000)], 48000), 48000)
    keep = (t >= 16.0) & (t <= 500.0)
    assert segment.pattern_holds(t[keep], d[keep], 2)
    t, d = _crossings(probe_kick(48000, "h2loud"), 48000)
    assert not segment.pattern_holds(t, d, 2)
    assert segment.pattern_holds(t, d, 4)
