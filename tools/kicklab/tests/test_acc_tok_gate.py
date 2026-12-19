"""P2-ANA-013 tok length and gate type, after evaluation round 2 of PR #41 (D-277, D-278).

1. Tok: a known 10 ms click is recovered within 5 ms whenever its step above the body's own high
   band (``tok_step_db``) is at least ``TOK_STEP_FLOOR_DB``; below that floor the tok is not
   measurable: ``tok_ms`` is NaN and ``tok_status`` says why. A wrong number is never returned. The
   evaluator's cases (square and tanh8 bodies with the click at 0.6 times its level, 6 to 12 dB
   above the body's 1 to 16 kHz band) must be measured, not declared unmeasurable.
2. Gate type: cuts of 0.5, 1.5 and 4 ms after a 150, 260 or 400 ms hold read ``hard_cut`` at 44.1,
   48 and 96 kHz for sine and tanh bodies; natural decays and slow fades keep their labels.

The click builder is written here: a uniform-noise burst with 0.3 ms linear edges added to a body
of fixed shape whose pitch falls from ``f0`` to 55 Hz over 120 ms (``body_wave`` of the boundary
grid), at any start phase.
"""

from __future__ import annotations

import itertools
import warnings

import numpy as np
import pytest

from kicklab.features import segment
from kicklab.tests.test_acc_boundary_grid import BOUNDARY_MS, body_wave

warnings.filterwarnings("ignore", category=RuntimeWarning)

TOK_MS = 10.0
TOL_MS = 5.0
PHASES14 = [float(p) for p in np.linspace(0.0, 2 * np.pi, 14, endpoint=False)]
CLICK_MODES = ("step_0db", "step_-12db", "slope_tau80")
SCALES = (0.4, 0.6, 1.0, 1.5, 2.0)
TOK_BODIES = ("square", "tanh8", "sine", "h2loud")


def click_kick(
    sr: int,
    body: str,
    mode: str,
    phase0: float = 0.0,
    click_scale: float = 1.0,
    tok_ms: float = TOK_MS,
    f0: float = 220.0,
    seed: int = 0,
) -> np.ndarray:
    """Kick with a ``tok_ms`` uniform-noise click scaled by ``click_scale`` over a pitch-fall body.

    ``mode``: ``step_0db`` (flat punch, no level change at 120 ms), ``step_-12db`` (flat punch, then
    12 dB down) or ``slope_tau80`` (punch decaying with an 80 ms time constant). The tail decays
    with 200 ms. 7 ms of silence lead the kick.
    """
    n = int(0.8 * sr)
    ms = np.arange(n) / sr * 1000.0
    u = np.clip(ms / BOUNDARY_MS, 0.0, 1.0)
    freq = f0 * (55.0 / f0) ** u
    phase = phase0 + 2 * np.pi * np.cumsum(freq) / sr
    tail = np.exp(-(ms - BOUNDARY_MS) / 200.0)
    if mode == "slope_tau80":
        amp = np.where(ms < BOUNDARY_MS, np.exp(-ms / 80.0), np.exp(-BOUNDARY_MS / 80.0) * tail)
    else:
        step = 0.0 if mode == "step_0db" else -12.0
        amp = np.where(ms < BOUNDARY_MS, 1.0, 10 ** (step / 20) * tail)
    y = 0.85 * body_wave(body, phase, freq, sr) * amp
    k, edge = round(tok_ms * sr / 1000), max(1, int(0.0003 * sr))
    gate = np.ones(k)
    gate[:edge] = np.linspace(0.0, 1.0, edge)
    gate[-edge:] = np.linspace(1.0, 0.0, edge)
    y[:k] += click_scale * 0.45 * np.random.default_rng(1000 + seed).uniform(-1.7, 1.7, k) * gate
    return np.concatenate([np.zeros(int(7 * sr / 1000)), y])


def _check_tok(seg: segment.Segments, expect_ms: float) -> None:
    """Measured within 5 ms at or above the floor; NaN with a reason below it. Never a wrong value."""
    assert np.isfinite(seg.tok_step_db)
    if seg.tok_step_db >= segment.TOK_STEP_FLOOR_DB:
        assert seg.tok_status == "measured"
        assert seg.tok_ms == pytest.approx(expect_ms, abs=TOL_MS)
    else:
        assert seg.tok_status == "low_contrast"
        assert np.isnan(seg.tok_ms)
    assert np.isfinite(seg.tok_region_ms) and 1.0 <= seg.tok_region_ms <= segment.TOK_MAX_MS


TOK_DEFAULT = list(itertools.product((48000,), ("square", "tanh8"), SCALES, PHASES14, CLICK_MODES))
_DEFAULT_SET = set(TOK_DEFAULT)
TOK_SLOW = [
    c
    for c in itertools.product((44100, 48000, 96000), (*TOK_BODIES, "saw"), SCALES, PHASES14, CLICK_MODES)
    if c not in _DEFAULT_SET
]


@pytest.mark.parametrize(("sr", "body", "scale", "phase0", "mode"), TOK_DEFAULT)
def test_tok_is_measured_within_5_ms_above_the_floor_and_nan_below(
    sr: int, body: str, scale: float, phase0: float, mode: str
) -> None:
    """Square and tanh8 bodies at 48 kHz, click x0.4 to x2.0, 14 start phases, 3 envelope modes."""
    _check_tok(segment.segment(click_kick(sr, body, mode, phase0, scale), sr), TOK_MS)


@pytest.mark.slow
@pytest.mark.parametrize(("sr", "body", "scale", "phase0", "mode"), TOK_SLOW)
def test_tok_rule_at_every_rate_and_body(sr: int, body: str, scale: float, phase0: float, mode: str) -> None:
    """The same rule at 44.1, 48 and 96 kHz for square, tanh8, sine, h2loud and saw bodies."""
    _check_tok(segment.segment(click_kick(sr, body, mode, phase0, scale), sr), TOK_MS)


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("body", ["square", "tanh8"])
def test_the_evaluators_click_at_0_6_is_measured_not_declared_unmeasurable(sr: int, body: str) -> None:
    """Click x0.6 over square and tanh8 bodies: every phase and mode must be measured, within 5 ms."""
    for phase0, mode in itertools.product(PHASES14, CLICK_MODES):
        seg = segment.segment(click_kick(sr, body, mode, phase0, 0.6), sr)
        assert seg.tok_status == "measured", (phase0, mode, seg.tok_step_db)
        assert seg.tok_ms == pytest.approx(TOK_MS, abs=TOL_MS)
        # the floor sits below every one of them (lowest step 2.47 dB, square at 96 kHz; D-277)
        assert seg.tok_step_db >= segment.TOK_STEP_FLOOR_DB + 0.25


@pytest.mark.parametrize("scale", [0.0, 0.05, 0.1])
def test_a_click_buried_in_a_square_body_is_not_measurable(scale: float) -> None:
    seg = segment.segment(click_kick(48000, "square", "step_0db", 0.0, scale), 48000)
    assert seg.tok_status == "low_contrast"
    assert np.isnan(seg.tok_ms)
    assert seg.tok_step_db < segment.TOK_STEP_FLOOR_DB


def test_the_floor_is_a_stated_constant() -> None:
    assert segment.TOK_STEP_FLOOR_DB == 2.0


TOK_STRESS = list(
    itertools.product(
        (44100, 48000, 96000),
        ("square", "tanh8", "saw"),
        (0.4, 0.6, 1.0),
        PHASES14[::2],
        CLICK_MODES,
        (5.0, 10.0, 20.0),
    )
)


@pytest.mark.slow
@pytest.mark.parametrize(("sr", "body", "scale", "phase0", "mode", "tok_ms"), TOK_STRESS)
def test_tok_is_never_wrong_for_a_body_starting_at_440_hz(
    sr: int, body: str, scale: float, phase0: float, mode: str, tok_ms: float
) -> None:
    """A body starting an octave higher is brighter right after the click: measured or NaN, never wrong."""
    seed = int(phase0 * 100) % 3
    x = click_kick(sr, body, mode, phase0, scale, tok_ms=tok_ms, f0=440.0, seed=seed)
    _check_tok(segment.segment(x, sr), tok_ms + 1.0)  # frame centres put a clean end 1 ms late


@pytest.mark.parametrize("tok_ms", [3.0, 6.0, 15.0, 20.0])
def test_strong_clicks_of_other_lengths(tok_ms: float) -> None:
    seg = segment.segment(click_kick(48000, "tanh8", "step_-12db", 1.0, 2.0, tok_ms=tok_ms), 48000)
    assert seg.tok_status == "measured"
    assert seg.tok_ms == pytest.approx(tok_ms, abs=TOL_MS)


def test_tok_fields_on_silence_and_short_input() -> None:
    silent = segment.segment(np.zeros(24000), 48000)
    assert silent.tok_status in ("low_contrast", "short")
    assert np.isfinite(silent.tok_region_ms)
    short = segment.segment(0.3 * np.sin(np.arange(200) * 0.2), 48000)
    assert short.tok_status == "short"
    assert np.isfinite(short.tok_ms)


# --------------------------------------------------------------------------- gate type


def gated_kick(sr: int, body: str, hold_ms: float, cut_ms: float, shape: str) -> np.ndarray:
    """Pitch-fall body decaying with 900 ms, held ``hold_ms``, then cut over ``cut_ms`` (lin or cos^2)."""
    n = int(0.8 * sr)
    ms = np.arange(n) / sr * 1000.0
    phase = 2 * np.pi * np.cumsum(55.0 + 165.0 * np.exp(-ms / 20.0)) / sr
    b = np.sin(phase) if body == "sine" else np.tanh(4 * np.sin(phase)) / np.tanh(4)
    u = np.clip((hold_ms + cut_ms - ms) / cut_ms, 0.0, 1.0)
    g = u if shape == "lin" else np.sin(u * np.pi / 2) ** 2
    return 0.8 * b * np.exp(-ms / 900.0) * g


HARD_CUTS = list(
    itertools.product(
        (44100, 48000, 96000), ("sine", "tanh"), (150.0, 260.0, 400.0), (0.5, 1.5, 4.0), ("lin", "cos")
    )
)


@pytest.mark.parametrize(("sr", "body", "hold_ms", "cut_ms", "shape"), HARD_CUTS)
def test_hard_cuts_read_hard_cut(sr: int, body: str, hold_ms: float, cut_ms: float, shape: str) -> None:
    seg = segment.segment(gated_kick(sr, body, hold_ms, cut_ms, shape), sr)
    assert seg.gate_type == "hard_cut"
    assert seg.release_slope_db_ms >= segment.HARD_CUT_DB_PER_MS


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("tau_ms", [40.0, 70.0, 120.0, 250.0])
def test_natural_decays_keep_their_label(sr: int, tau_ms: float) -> None:
    ms = np.arange(int(1.6 * sr)) / sr * 1000.0
    phase = 2 * np.pi * np.cumsum(55.0 + 165.0 * np.exp(-ms / 20.0)) / sr
    seg = segment.segment(0.8 * np.sin(phase) * np.exp(-ms / tau_ms), sr)
    assert seg.gate_type == "natural_decay"


def fade_kick(sr: int, body: str, hold_ms: float, fade_ms: float, shape: str) -> np.ndarray:
    """Held body, then a fade over ``fade_ms``: 60 dB linear in dB (``db``) or linear in amplitude."""
    n = int(1.0 * sr)
    ms = np.arange(n) / sr * 1000.0
    phase = 2 * np.pi * np.cumsum(55.0 + 165.0 * np.exp(-ms / 20.0)) / sr
    b = np.sin(phase) if body == "sine" else np.tanh(4 * np.sin(phase)) / np.tanh(4)
    if shape == "db":
        g = 10 ** (-60.0 * np.clip((ms - hold_ms) / fade_ms, 0.0, None) / 20)
        g[ms > hold_ms + fade_ms] = 0.0
    else:
        g = np.clip((hold_ms + fade_ms - ms) / fade_ms, 0.0, 1.0)
    return 0.8 * b * np.exp(-ms / 900.0) * g


@pytest.mark.parametrize(
    ("fade_ms", "shape"),
    [(100.0, "db"), (100.0, "lin"), (200.0, "lin")],
)
@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("body", ["sine", "tanh"])
@pytest.mark.parametrize("hold_ms", [150.0, 260.0, 400.0])
def test_slow_fades_stay_gated_fades(sr: int, body: str, hold_ms: float, fade_ms: float, shape: str) -> None:
    """True slopes 0.6 (60 dB in 100 ms) and 0.81 and 0.4 dB/ms (6 to 46 dB of a linear fade)."""
    seg = segment.segment(fade_kick(sr, body, hold_ms, fade_ms, shape), sr)
    assert seg.gate_type == "gated_fade"


@pytest.mark.parametrize("sr", [44100, 48000, 96000])
@pytest.mark.parametrize("body", ["sine", "tanh"])
@pytest.mark.parametrize("hold_ms", [150.0, 260.0, 400.0])
def test_a_60_db_fade_over_200_ms_is_not_a_hard_cut(sr: int, body: str, hold_ms: float) -> None:
    seg = segment.segment(fade_kick(sr, body, hold_ms, 200.0, "db"), sr)
    assert seg.gate_type in ("gated_fade", "natural_decay")


def test_release_read_on_samples() -> None:
    """A 0.5 ms cut inside a 55 Hz cycle is read within a third of a half cycle; a 60 dB fade over 100 ms
    of a 550 Hz tone is read as its 6 to 46 dB part, 66.7 ms."""
    sr = 48000
    ms = np.arange(int(0.6 * sr)) / sr * 1000.0
    tone = np.sin(2 * np.pi * 55.0 * ms / 1000.0)
    cut = tone * np.clip((300.5 - ms) / 0.5, 0.0, 1.0)
    assert segment.release_from_samples(cut, sr, 0, 295.0, 320.0) <= 0.5 + 9.1 / 3 + 0.1
    tone = np.sin(2 * np.pi * 550.0 * ms / 1000.0)  # peaks every 0.9 ms: the fade's own shape
    fade = tone * 10 ** (-60.0 * np.clip((ms - 300.0) / 100.0, 0.0, None) / 20)
    fade[ms > 400.0] = 0.0
    assert segment.release_from_samples(fade, sr, 0, 300.0, 380.0) == pytest.approx(66.7, abs=3.0)
    assert np.isnan(segment.release_from_samples(np.zeros(1000), sr, 0, 10.0, 15.0))
