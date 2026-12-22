"""Pitch curve by three-way consensus (BRIEF 5.3; D-031 as amended by D-178).

Frames
    All trackers write to a common 5 ms grid that starts at the onset. No frame earlier than
    ``TRACK_START_MS`` (30 ms) is ever tracked, output or fitted: those frames are NaN with
    confidence 0 in every tracker, in the consensus and in the curve given to the envelope fit.
    Analysis windows of frames from 30 ms on may reach back to the analysis start,
    ``max(CONTEXT_MS, tok end)`` (15 ms at the earliest), never into the tok.

Time warp (shared by the three trackers)
    A falling kick pitch moves up to about 30 cents per millisecond at 30 ms, so any window long
    enough for a 50 Hz tail (two periods, 40 ms) smears it by several semitones. The signal is
    therefore time-warped along the phase of a smooth pitch model so the model pitch becomes a
    constant ``f_ref`` (the lowest model pitch), and its level is normalised over two model
    periods. Each tracker measures the warped copy, where the pitch is nearly stationary, and
    its estimate is mapped back by the model ratio. The trackers' windows are long, so what the
    model misses inside a window shows in their readings: the model has to be right, which is
    why it is checked against the signal (below).

    The model is built offline and deterministically (:func:`estimate_warp`, D-360):

    1. *Formula.* A stretched exponential is fitted to a pYIN pass and refitted on the phase
       slope of the fundamental of its own warped copy (a sliding one-period DFT). Most kicks
       sweep like that, and for them this is exact.
    2. *Track.* A frame-wise measurement that assumes no shape. For every 10 ms frame and
       candidate pitch (20 cent steps) two blocks of two cycles, one cycle apart, are
       correlated, with sample times that follow a set of chirp rates; a path search picks one
       candidate per frame with costs for jumps and for subharmonics. The picked curve (5 ms
       nodes) is then corrected until the warped copy shows no phase advance: the filter taps of
       the demodulated harmonic lines are the measurement kernel, and an L1 penalty on the
       second differences keeps straight stretches and corners.
    3. *Choice.* The track replaces the formula only when its own warped copy shows that it
       explains the signal (small phase residual) and the formula is visibly wrong against it
       somewhere audible: a larger residual, or the two curves apart. The track was fitted to
       the residual, so that alone proves nothing on noise: the audio itself must also repeat
       clearly better, period to period, when warped by the track. A noisy or layered kick
       therefore keeps the formula.

    ``pitch_warp_mode`` records which model ran (:data:`WARP_MODES`).

Trackers (each on the warped copy)
    1. pYIN (librosa) on a 1 kHz low-passed copy at 8 kHz, frame ``PYIN_PERIODS`` periods of
       ``f_ref``. Each voiced frame is refined by parabolic interpolation of the fixed-window YIN
       difference function around the decoded period (librosa reports 10 cent bins and sums its
       difference function over a lag-dependent window). Confidence: the pYIN voiced
       probability; *confident* means at least ``PYIN_CONFIDENT``.
    2. Subharmonic summation (SHS) on a 16 kHz STFT (Hann window of 8 periods of ``f_ref``,
       2048 to 4096 samples, zero padded; frames too early for a full window reuse the first
       one), with interpolated harmonic peaks and two octave decisions: odd against even harmonic
       power (a lone odd harmonic counts only if it is a real spectral peak, D-388) and, down, whether
       the hard-limited signal repeats clearly better after two periods than after one (D-362).
       Confidence in 0 to 1 from the harmonic contrast (:func:`shs_confidence`); voiced at 0.5.
    3. PESTO (neural, CPU, weights shipped in the pinned ``pesto-pitch`` wheel). Its range
       starts at 27.5 Hz, so the signal is presented at a virtual sample rate four times lower
       (every pitch looks four times higher, the model hop is exactly 20 samples) and the result
       is divided back. Its output sits on 1/3-semitone bins and reads the bin centre at or above
       a tone, so ``f_ref`` is placed half a bin below a centre (:func:`snap_f_ref`) and readings
       are lowered by ``PESTO_HALF_BIN_ST``; frames within ``PESTO_EDGE_PERIODS`` warped periods
       of the analysis start abstain. Voiced and confident at ``PESTO_CONF``.

Consensus and fit
    A frame is accepted when at least two trackers are voiced and every voiced tracker agrees
    within 50 cents (without PESTO: both classical trackers voiced and within 25 cents); frames
    with two or more voiced trackers that disagree are *rejected* and their ratio is reported.
    The envelope ``end + drop * exp(-(t / tau) ** curvature)`` (semitones) is fitted on the
    accepted frames from 30 ms and extrapolated back to the onset.
"""

from __future__ import annotations

import logging
import warnings
from collections.abc import Callable
from dataclasses import dataclass, field
from functools import lru_cache
from typing import Any

import librosa
import numpy as np
import scipy.sparse as sp
import soxr
from scipy.interpolate import CubicSpline
from scipy.linalg import solveh_banded
from scipy.ndimage import median_filter, minimum_filter1d, uniform_filter1d
from scipy.optimize import least_squares
from scipy.signal import butter, fftconvolve, firwin, sosfiltfilt

LOG = logging.getLogger("kicklab.pitch")

HOP_MS = 5.0
TRACK_START_MS = 30.0  # D-178: no frame earlier than this is tracked, output or fitted
CONTEXT_MS = 15.0  # D-178: earliest audio an analysis window may use (and never inside the tok)
FADE_IN_MS = 2.0
FMIN, FMAX = 30.0, 1000.0
AGREE_CENTS = 50.0
AGREE_CENTS_TWO_WAY = 25.0
ENERGY_GATE_DB = -50.0
SHORT_FMIN = 70.0
SHORT_PREFER_HZ = 100.0
PYIN_SR = 8000
PYIN_FRAME = 1024
PYIN_LOWPASS_HZ = 1000.0
PYIN_VOICED_PROB = 0.05  # the HMM voicing decision does the work; consensus guards the rest
PYIN_CONFIDENT = 0.5  # "confident" pYIN frame: voiced probability at least this
PYIN_MIN_FRAME = int(np.ceil(PYIN_SR / FMIN / 2)) * 2 + 4  # librosa needs frame_length > sr / fmin
PYIN_PERIODS = 8  # warped frame length in periods of f_ref (a steady tone then gives 0.69)
YIN_REFINE_SPAN = 3
SHS_SR = 16000
SHS_WIN = 2048
SHS_NFFT = 8192
SHS_FMAX_HARM = 5000.0
SHS_MAX_HARM = 20
SHS_WEIGHT = 0.84
SHS_CENTS_STEP = 5.0
SHS_CONTRAST_DB = 12.0  # contrast that maps to confidence 0.5 (voiced)
SHS_CONTRAST_SPAN_DB = 24.0  # contrast range mapped onto confidence 0 to 1
SHS_CONTRAST_HARM = 10
SHS_OCTAVE_DB = 30.0  # a subharmonic pick has (almost) no power at its odd harmonics
SHS_PEAK_CENTS = 30.0  # a lone odd harmonic counts only as a peak this close to h * f0
SHS_LONE_SHARE = 0.9  # ... lone: it holds this share of the odd harmonic power
# octave decision by period doubling (D-362)
SHS_DOUBLE_LOWPASS_HZ = 1500.0
SHS_DOUBLE_GAIN = 8.0  # hard limit of the level-normalised copy
SHS_DOUBLE_WINDOW = 2  # doubled periods compared
SHS_DOUBLE_FLOOR = 0.01  # one period already repeats: nothing to decide
SHS_DOUBLE_RATIO = 0.2  # the doubled lag must cut the mismatch to this fraction
PESTO_FACTOR = 4  # model hop is exactly 20 samples at 16 kHz (5 ms real)
PESTO_MAX_HZ = 450.0
PESTO_CONF = 0.5
PESTO_MIN_SAMPLES = 4200  # the model reflect-pads 2048 samples on each side
PESTO_EDGE_PERIODS = 2.5  # warped frames this close to the analysis start abstain (padding)
PESTO_HALF_BIN_ST = 1.0 / 6.0  # PESTO reads the bin centre at or above a tone (see snap_f_ref)
WARP_MIN_FRAMES = 4
WARP_MAX_RATIO = 16.0
WARP_MODES = {"flat": 0, "fit": 1, "track": 2}  # pitch_warp_mode codes
WARP_NORM_PERIODS = 2
WARP_IF_ITER = 12  # most refits of the formula on the phase slope of its fundamental
WARP_IF_DAMPING = 0.6
WARP_IF_CONVERGED_CENTS = 0.5
WARP_IF_GATE_DB = -30.0
WARP_IF_MAX_ST = 6.0  # instantaneous-frequency frames further than this from the model are dropped
WARP_IF_EDGE_PERIODS = 0.5  # no phase-slope frame within half a warped period of the analysis start
WARP_IF_LEAD_PERIODS = 1.0
# frame-wise track, step 1: two-cycle correlation over a chirp grid and a path search (D-360)
TRACK_CAND_CENTS = 20.0
TRACK_RATES = (-60.0, -45.0, -30.0, -20.0, -12.0, -6.0, -2.0, 0.0, 3.0)  # pitch slope, cents per ms
TRACK_CYCLE_POINTS = 24
TRACK_CYCLES = 2  # cycles compared at a lag of one cycle: always one full period of the octave below
TRACK_UPSAMPLE = 8
TRACK_HOP_MS = 10.0
TRACK_GOOD_MISMATCH = 0.3  # 1 - correlation below this: the frame carries a periodic line
TRACK_OCTAVE_COST = 0.01  # per octave below ``FMAX``: among equal periodicities the higher pitch wins
TRACK_STEP_COST = 0.02  # per semitone between consecutive frames
TRACK_JUMP_ST = 6.0  # a larger change in one frame is an octave flip, not a sweep
TRACK_JUMP_COST = 1.0
TRACK_ENOUGH = 0.09  # mismatch at which a candidate explains the signal, as a YIN threshold does
TRACK_ENOUGH_LIMITED = 0.15  # the same on a hard-limited signal, where a tracker hears the octave
TRACK_LIMITED_LEVEL = 0.89  # samples within 1 dB of their block's peak sit on the limiter
TRACK_LIMITED_SHARE = 0.5  # hard-limited: this share of samples does (a sine has 0.3)
TRACK_SUB_COST = 0.1  # cost of a candidate whose octave above already explains the signal
TRACK_HALF_MISMATCH = 0.01  # the pick itself does not repeat this well ...
TRACK_HALF_RATIO = 0.25  # ... and its octave below repeats this much better: lines in between
# step 2: harmonic phase advance on the warped copy, solved for the pitch curve
TRACK_NODE_MS = 5.0
TRACK_MAX_HARM = 8
TRACK_MAX_HARM_HZ = 1500.0
TRACK_FILTER_PERIODS = 3.0  # length of the low-pass that isolates one harmonic line
TRACK_FILTER_CUTOFF = 0.55  # its cutoff, in units of f_ref (the next line sits at 1.0)
TRACK_ITER = 25
TRACK_TRUST_ST = 2.5  # farthest the refinement may move a node from the seed ...
TRACK_TRUST_EARLY_ST = 8.0  # ... and before the first frame, where the seed is extrapolated
TRACK_CONVERGED_ST = 0.01
# a track this far from clean after this many steps is dropped (it never becomes usable)
TRACK_GIVE_UP_STEP = 3
TRACK_GIVE_UP_RMS_CENTS = 20.0
TRACK_GIVE_UP_WORST_CENTS = 100.0
TRACK_SMOOTH = 0.005  # weight of the sparse second-difference penalty (piecewise linear sweeps)
TRACK_CORNER_ST = 0.005  # second differences far above this are corners
TRACK_INNER = 4  # reweighting passes of that penalty per measurement
TRACK_MIN_ROW_SUM = 0.5  # a frame whose kernel row does not sum to this measures no node
# step 3: the track replaces the fitted formula only where the formula is shown to be wrong
RESIDUAL_MIN_WEIGHT = 0.1  # frames quieter than this do not take part in the worst residual
TRACK_CLEAN_RMS_CENTS = 3.5  # the track replaces the formula only if its own residual is this small
TRACK_CLEAN_WORST_CENTS = 20.0
FORMULA_FAIL_EXCESS_CENTS = 10.0  # ... and at some frame the formula's residual exceeds its by this,
FORMULA_FAIL_APART_CENTS = 30.0  # ... or the two curves part by this where the tail is audible,
FORMULA_FAIL_REPEAT = 2.0  # ... and there the audio repeats this much better under the track
WARP_MAX_RMSE_ST = 0.5  # fallback model: beyond this the formula gives way to a smoothed curve
WARP_OCTAVE_SLACK_ST = 3.0  # a step this close to an octave past the expected one is an octave flip
WARP_OCTAVE_SLOPE_ST = 6.0  # largest rise per frame (towards the onset) carried into the expectation
FIT_MIN_FRAMES = 6
FIT_MAX_TAU_MS = 1000.0
_DIFF_STEP = float(np.finfo(np.float64).eps ** 0.5)  # relative step of the forward differences
FIT_SETTLE_SLACK_MS = 50.0
FIT_CURV_GAIN = 0.75  # free curvature kept only if it cuts the RMS error to this fraction
FIT_CURV_MIN_CENTS = 3.0  # ... and by at least this many cents
SEMITONE_CENTS = 100.0
SWEEP_MAX_STEP_ST = 2.5
SWEEP_MAX_FALL_ST = 0.3
SWEEP_ANCHOR_SEARCH = 10


def hz_to_midi(f: np.ndarray | float) -> np.ndarray:
    """Frequency to fractional MIDI note (A4 = 69 = 440 Hz); NaN for non-positive input."""
    f = np.asarray(f, dtype=np.float64)
    with np.errstate(divide="ignore", invalid="ignore"):
        return np.where(f > 0, 69.0 + 12.0 * np.log2(f / 440.0), np.nan)


def midi_to_hz(m: np.ndarray | float) -> np.ndarray:
    """Fractional MIDI note to frequency."""
    return 440.0 * 2.0 ** ((np.asarray(m, dtype=np.float64) - 69.0) / 12.0)


def grid(n_frames: int) -> np.ndarray:
    """Frame times in ms after the onset."""
    return np.arange(n_frames) * HOP_MS


def context_start(skip_ms: float | None) -> float:
    """Analysis start in ms: ``CONTEXT_MS`` or the tok end if later, at most ``TRACK_START_MS``."""
    skip = float(skip_ms) if skip_ms is not None and np.isfinite(skip_ms) else 0.0
    return float(np.clip(skip, CONTEXT_MS, TRACK_START_MS))


def _fit_len(a: np.ndarray, n: int, fill: float = np.nan) -> np.ndarray:
    a = np.asarray(a, dtype=np.float64)[:n]
    return np.concatenate([a, np.full(n - len(a), fill)])


def _analysis_part(x: np.ndarray, sr: int, start_ms: float) -> np.ndarray:
    """The signal from ``start_ms`` after the onset, with a short fade-in; nothing earlier is used."""
    y = np.asarray(x, dtype=np.float64)[round(start_ms * sr / 1000) :].copy()
    y[~np.isfinite(y)] = 0.0
    n_fade = min(len(y), int(FADE_IN_MS * sr / 1000))
    if n_fade > 1:
        y[:n_fade] *= 0.5 - 0.5 * np.cos(np.pi * np.arange(n_fade) / n_fade)
    return y


def _resample(y: np.ndarray, sr_in: float, sr_out: float) -> np.ndarray:
    if len(y) == 0:
        return y
    return soxr.resample(y.astype(np.float32), sr_in, sr_out, quality="HQ").astype(np.float64)


def _pyin_input(x: np.ndarray, sr: int, start_ms: float) -> np.ndarray:
    """1 kHz low-passed analysis part at ``PYIN_SR``."""
    y = _analysis_part(x, sr, start_ms)
    if len(y) < 64:
        return np.zeros(0)
    sos = butter(8, PYIN_LOWPASS_HZ, btype="low", fs=sr, output="sos")
    padlen = min(len(y) - 1, 3 * (2 * len(sos) + 1))
    return _resample(sosfiltfilt(sos, y, padlen=padlen), sr, PYIN_SR)


def _empty(n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    return np.full(n_frames, np.nan), np.zeros(n_frames)


# --------------------------------------------------------------------------- time warp


def _flat(f_ref: float) -> Callable[[np.ndarray], np.ndarray]:
    return lambda t: np.full(np.shape(t), f_ref, dtype=np.float64)


@dataclass
class Warp:
    """Time warp that makes a model pitch curve constant.

    Attributes
    ----------
    model : callable
        Model pitch in Hz at times in ms after the onset.
    f_ref : float
        Pitch of the warped copy (the lowest model pitch over the span), Hz.
    start_ms : float
        Analysis start (ms after the onset) of the signals this warp applies to.
    mode : str
        Where the model comes from: ``"fit"`` (one fitted formula), ``"track"`` (frame-wise
        measured track, where the formula is shown to be wrong) or ``"flat"``.
    """

    model: Callable[[np.ndarray], np.ndarray] = field(default_factory=lambda: _flat(55.0))
    f_ref: float = 55.0
    start_ms: float = CONTEXT_MS
    mode: str = "flat"

    def ratio(self, t_ms: np.ndarray) -> np.ndarray:
        """Model pitch over ``f_ref`` (at least 1, so the warp only ever lowers frequencies)."""
        return np.clip(self.model(np.asarray(t_ms, dtype=np.float64)) / self.f_ref, 1.0, WARP_MAX_RATIO)

    def apply(self, y: np.ndarray, fs: float) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
        """Warp ``y`` (rate ``fs``, starting at ``start_ms``).

        Returns the warped signal (same rate), the input sample times ``t`` (ms after the onset)
        and their warped times ``u`` (ms after the start of the warped copy).
        """
        t = self.start_ms + np.arange(len(y)) / fs * 1000.0
        if len(y) < 4:
            return y.copy(), t, t - self.start_ms
        r = self.ratio(t)
        u = np.concatenate([[0.0], np.cumsum(0.5 * (r[1:] + r[:-1]))]) / fs * 1000.0
        u_grid = np.arange(int(u[-1] * fs / 1000.0) + 1) / fs * 1000.0
        return CubicSpline(t, y)(np.interp(u_grid, u, t)), t, u


def fit_warp(t_ms: np.ndarray, f_hz: np.ndarray, span_ms: tuple[float, float], start_ms: float) -> Warp:
    """Smooth pitch model through frames from ``TRACK_START_MS`` (flat if there are too few).

    The stretched-exponential envelope is fitted with a robust loss; if that fails or leaves an
    RMS error above ``WARP_MAX_RMSE_ST`` the frames are median filtered and interpolated (flat
    beyond the ends).
    """
    sel = np.isfinite(f_hz) & (f_hz > 0) & (t_ms >= TRACK_START_MS)
    if sel.sum() < WARP_MIN_FRAMES:
        return Warp(start_ms=start_ms)
    t, m = t_ms[sel], hz_to_midi(f_hz[sel])
    fit = _fit_stretched(t, m, free_curvature=True, loss="soft_l1", min_drop=0.0)
    if fit is not None and _robust_rms(envelope_model(t, *fit[0]) - m) <= WARP_MAX_RMSE_ST:
        p = fit[0]

        def model(tq: np.ndarray) -> np.ndarray:
            return midi_to_hz(envelope_model(tq, *p))

    else:
        ms = median_filter(m, size=5, mode="nearest")

        def model(tq: np.ndarray) -> np.ndarray:
            return midi_to_hz(np.interp(tq, t, ms))

    span = np.arange(start_ms, max(span_ms[1], start_ms + HOP_MS), 1.0)
    return Warp(model=model, f_ref=snap_f_ref(float(np.min(model(span)))), start_ms=start_ms, mode="fit")


def snap_f_ref(f_hz: float) -> float:
    """Largest frequency at or below ``f_hz`` half-way between two PESTO bin centres.

    PESTO's activations are one-hot on 1/3-semitone bins aligned to MIDI notes (also after the
    ``PESTO_FACTOR`` shift of two octaves), and it reports the bin centre at or above a steady
    tone (measured: 0, 8.3, 16.7 and 25 cents sharp for tones 0, 1/4, 1/2 and 3/4 of a bin
    above a centre, and an unstable 0 or 33 cents on a centre). The warped copy may sit at any
    pitch, so it sits half a bin below a centre and PESTO readings are lowered by half a bin
    (``PESTO_HALF_BIN_ST``): a steady tone then reads exactly, a residual of up to half a bin
    either way reads at most half a bin off.
    """
    m = float(hz_to_midi(np.clip(f_hz, FMIN, FMAX)))
    mid = np.floor((m - PESTO_HALF_BIN_ST) * 3 + 1e-9) / 3 + PESTO_HALF_BIN_ST
    return float(np.clip(midi_to_hz(mid), FMIN * 0.98, FMAX))


def _robust_rms(r: np.ndarray) -> float:
    """RMS of the residuals inside their central 90 percent (a few outliers do not count)."""
    a = np.sort(np.abs(r[np.isfinite(r)]))
    return float(np.sqrt(np.mean(a[: max(1, int(np.ceil(0.9 * len(a))))] ** 2))) if len(a) else np.inf


def _normalise_level(y: np.ndarray, fs: float, f_ref: float) -> np.ndarray:
    """Divide by the RMS over ``WARP_NORM_PERIODS`` periods of ``f_ref`` (floor at the energy gate)."""
    if len(y) == 0:
        return y
    n = max(1, round(WARP_NORM_PERIODS * fs / f_ref))
    env = np.sqrt(np.maximum(uniform_filter1d(y * y, n, mode="constant"), 0.0))
    peak = float(env.max())
    if peak <= 0:
        return y
    return y / np.maximum(env, peak * 10 ** (ENERGY_GATE_DB / 20))


def _periodic_lead(yw: np.ndarray, fs: float, f_ref: float, n_periods: float) -> np.ndarray:
    """``n_periods`` of the warped copy continued backwards with period ``1 / f_ref``.

    Only a boundary condition for the line filter at the first frames; it is cut off again
    before any frame is read.
    """
    period = fs / f_ref
    i0 = int(np.ceil(FADE_IN_MS * fs / 1000.0))
    idx = np.arange(-int(np.ceil(n_periods * period)), 0, dtype=np.float64)
    pos = idx + np.ceil((i0 - idx) / period) * period
    return np.interp(pos, np.arange(len(yw)), yw)


def _instantaneous_pitch(
    y: np.ndarray, fs: float, warp: Warp, t_frames: np.ndarray
) -> tuple[np.ndarray, np.ndarray]:
    """Pitch from the phase slope of the warped fundamental, mapped back to the onset grid.

    The fundamental of the warped copy is taken with a sliding DFT over exactly one period of
    ``f_ref``: over one period every harmonic is orthogonal to the fundamental, so harmonics do
    not leak whatever the waveform. Its phase advance over the next period gives the frequency
    (support: two warped periods). Returns per-frame pitch (Hz) and fundamental amplitude (0 in
    the first half period after the fade-in).
    """
    yw, t, u = warp.apply(y, fs)
    n = len(t_frames)
    length = max(4, round(fs / warp.f_ref))
    if len(yw) < 4 * length:
        return np.full(n, np.nan), np.zeros(n)
    lead = _periodic_lead(yw, fs, warp.f_ref, WARP_IF_LEAD_PERIODS)
    yy = np.concatenate([lead, yw])
    omega = 2 * np.pi * warp.f_ref / fs
    c = np.concatenate([[0.0], np.cumsum(yy * np.exp(-1j * omega * np.arange(len(yy))))])
    fund = c[length:] - c[:-length]  # fund[j]: samples j .. j + length - 1
    phase = np.unwrap(np.angle(fund))
    inst = warp.f_ref + (phase[length:] - phase[:-length]) / length * fs / (2 * np.pi)
    centre_inst = np.arange(len(inst)) + length - 0.5 - len(lead)  # sample index in yw
    centre_amp = np.arange(len(fund)) + (length - 1) / 2 - len(lead)
    uk = np.interp(t_frames, t, u, left=np.nan, right=np.nan) * fs / 1000.0
    f = np.interp(uk, centre_inst, inst, left=np.nan, right=np.nan) * warp.ratio(t_frames)
    amp = np.nan_to_num(np.interp(uk, centre_amp, np.abs(fund) / length, left=np.nan, right=np.nan))
    amp[np.nan_to_num(uk, nan=-1.0) < (FADE_IN_MS / 1000.0 + WARP_IF_EDGE_PERIODS / warp.f_ref) * fs] = 0.0
    return f, amp


def _dejump_octaves(f_hz: np.ndarray) -> np.ndarray:
    """Fold seed frames that sit an octave from their later neighbour onto its octave.

    A pitch cannot move an octave in one 5 ms frame, but a seed tracker flips between a note and
    its octave on a tail with a strong octave layer. Walking back from the last voiced frame
    keeps the curve continuous (on the octave of the end of the file).
    """
    out = np.asarray(f_hz, dtype=np.float64).copy()
    prev = np.nan
    for k in range(len(out) - 1, -1, -1):
        if not np.isfinite(out[k]) or out[k] <= 0:
            continue
        if np.isfinite(prev):
            step = 12.0 * np.log2(out[k] / prev)
            if abs(abs(step) - 12.0) <= WARP_OCTAVE_SLACK_ST:
                out[k] *= 0.5 if step > 0 else 2.0
        prev = out[k]
    return out


def _one_octave(f_hz: np.ndarray) -> np.ndarray:
    """Bring the track's seed to one octave: the one most of its frames were picked in.

    A pitch cannot move an octave between two frames, but a seed flips between a note and its
    octave on a tail with a strong octave layer. Walking back from the last frame, each frame is
    expected to continue the step of the frames after it (a sweep rises towards the onset); one
    that is about an octave from that expectation is folded back. The last frames of a fading
    tail often flip, so they do not decide the octave.
    """
    picked = np.asarray(f_hz, dtype=np.float64)
    out = picked.copy()
    if len(out) == 0:
        return out
    slope = 0.0
    for k in range(len(out) - 2, -1, -1):
        off = 12.0 * np.log2(out[k] / out[k + 1]) - slope
        if abs(abs(off) - 12.0) <= WARP_OCTAVE_SLACK_ST:
            out[k] *= 0.5 if off > 0 else 2.0
        slope = float(np.clip(12.0 * np.log2(out[k] / out[k + 1]), 0.0, WARP_OCTAVE_SLOPE_ST))
    return out * 2.0 ** np.round(np.median(np.log2(picked / out)))


# --------------------------------------------------------------------------- frame-wise track (D-360)


@lru_cache(maxsize=1)
def _cycle_grid() -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Candidate pitches and the sample times (ms) of two blocks one cycle apart, per chirp rate.

    For a candidate ``f`` and a pitch slope ``s`` the phase of a local exponential chirp is
    inverted, so both blocks hold ``TRACK_CYCLES`` cycles on the same phase grid: a sweep of
    that slope repeats exactly. Returns ``(candidates, offsets, valid)`` with offsets of shape
    ``(candidates, rates, 2 * points)``.
    """
    n_cand = int(np.floor(1200 * np.log2(FMAX / FMIN) / TRACK_CAND_CENTS)) + 1
    cands = FMIN * 2.0 ** (np.arange(n_cand) * TRACK_CAND_CENTS / 1200)
    n = TRACK_CYCLE_POINTS * TRACK_CYCLES
    block = (np.arange(n) - n / 2 + 0.5) / TRACK_CYCLE_POINTS  # cycles
    phase = np.concatenate([block - 0.5, block + 0.5])[None, None, :]
    k = np.asarray(TRACK_RATES)[None, :, None] * np.log(2) / 1200  # per ms
    f = cands[:, None, None] / 1000.0  # cycles per ms
    with np.errstate(divide="ignore", invalid="ignore"):
        tau = np.where(k == 0, phase / f, np.log1p(k * phase / f) / np.where(k == 0, 1.0, k))
    valid = np.isfinite(tau).all(axis=2)
    return cands, np.nan_to_num(tau).astype(np.float32), valid


def _cycle_mismatch(y: np.ndarray, start_ms: float, frames_ms: np.ndarray) -> np.ndarray:
    """``1 - correlation`` of consecutive cycles per frame and candidate (best chirp rate).

    A block that would start before the analysis start is shifted later, never earlier.
    Candidates whose blocks do not fit into the signal get 2 (the worst value).
    """
    cands, offsets, valid = _cycle_grid()
    fs = PYIN_SR * TRACK_UPSAMPLE
    yu = _resample(y, PYIN_SR, fs).astype(np.float32)
    n = len(yu)
    half = offsets.shape[-1] // 2
    steps = np.rint(offsets * (fs / 1000.0)).astype(np.int32)  # nearest sample of the fine copy
    out = np.full((len(frames_ms), len(cands)), 2.0)
    at = np.empty_like(steps)  # reused: two arrays of this size per frame cost more than the sums
    s = np.empty(steps.shape, dtype=np.float32)
    for i, t in enumerate(frames_ms):
        np.add(steps, np.int32(round((t - start_ms) * fs / 1000.0)), out=at)
        at -= np.minimum(at[..., :1], 0)
        ok = valid & (at[..., -1] < n)
        yu.take(at, mode="clip", out=s)
        s -= s.mean(axis=-1, keepdims=True)  # one common mean: a ramp is not periodic
        u, v = s[..., :half], s[..., half:]
        d = 1.0 - np.einsum("ijk,ijk->ij", u, v) / np.sqrt(
            np.einsum("ijk,ijk->ij", u, u) * np.einsum("ijk,ijk->ij", v, v) + 1e-20
        )
        out[i] = np.where(ok, d, 2.0).min(axis=1)
    return out


def _path(mismatch: np.ndarray, cands: np.ndarray, enough: float) -> np.ndarray:
    """Cheapest candidate per frame: mismatch, the octave terms and a step cost.

    Every periodic signal also repeats after two, three or four periods, so a candidate with a
    multiple whose mismatch is at most ``enough`` pays ``TRACK_SUB_COST``; among equals the
    higher pitch wins. On a hard-limited tail that is mostly an octave layer the track therefore
    follows the layer, as a pitch tracker does (SHS makes the octave decision, D-362).
    """
    near = minimum_filter1d(mismatch, 3, axis=1, mode="nearest")
    above = np.full_like(mismatch, np.inf)
    for multiple in (2, 3, 4):
        shift = round(1200.0 * np.log2(multiple) / TRACK_CAND_CENTS)
        above[:, :-shift] = np.minimum(above[:, :-shift], near[:, shift:])
    cost = mismatch + TRACK_OCTAVE_COST * np.log2(cands[-1] / cands)[None, :]
    cost += np.where(above <= enough, TRACK_SUB_COST, 0.0)
    m = hz_to_midi(cands)
    step = np.abs(m[None, :] - m[:, None])  # from (rows) to (columns)
    trans = TRACK_STEP_COST * step + np.where(step > TRACK_JUMP_ST, TRACK_JUMP_COST, 0.0)
    acc = cost[0].copy()
    back = np.zeros(cost.shape, dtype=np.int64)
    for i in range(1, len(cost)):
        total = acc[:, None] + trans
        back[i] = total.argmin(axis=0)
        acc = total.min(axis=0) + cost[i]
    path = np.zeros(len(cost), dtype=np.int64)
    path[-1] = int(acc.argmin())
    for i in range(len(cost) - 1, 0, -1):
        path[i - 1] = back[i, path[i]]
    return path


def _hard_limited_share(x: np.ndarray, sr: int) -> float:
    """Median share of samples within ``TRACK_LIMITED_LEVEL`` of the peak of their 30 ms block.

    Blocks more than 30 dB below the loudest one are left out.
    """
    size = int(0.03 * sr)
    n = len(x) // size
    if n == 0:
        return 0.0
    blocks = np.abs(x[: n * size]).reshape(n, size)
    peak = blocks.max(axis=1)
    loud = peak > 10 ** (-30 / 20) * peak.max()
    if not peak.max() > 0:
        return 0.0
    near = blocks[loud] >= TRACK_LIMITED_LEVEL * peak[loud, None]
    return float(np.median(near.mean(axis=1)))


def _seed_track(y: np.ndarray, start_ms: float, enough: float) -> tuple[np.ndarray, np.ndarray, int]:
    """``(frame times, pitch Hz, sub)`` of the frames from ``TRACK_START_MS`` with a periodic line.

    ``sub`` is 2 when the octave below the pick repeats far better than the pick itself (the
    signal has lines half-way between the harmonics of the pick, e.g. a weak fundamental under a
    clipped octave layer), else 1.
    """
    end = start_ms + len(y) / PYIN_SR * 1000.0
    frames = np.arange(TRACK_START_MS, end - HOP_MS, TRACK_HOP_MS)
    if len(frames) == 0:
        return np.zeros(0), np.zeros(0), 1
    hop = PYIN_SR / 1000.0
    centre = ((frames - start_ms) * hop).astype(int)
    half = int(10.0 * hop)
    level = np.array([np.sqrt(np.mean(y[max(0, c - half) : c + half] ** 2)) for c in centre])
    loud = level >= level.max() * 10 ** (ENERGY_GATE_DB / 20)
    if not loud.any():
        return np.zeros(0), np.zeros(0), 1
    cands = _cycle_grid()[0]
    # silent frames carry no periodicity; they are not quite neutral, as the octave cost of
    # ``_path`` still leans to high candidates over a long gap
    mismatch = np.ones((len(frames), len(cands)))
    mismatch[loud] = _cycle_mismatch(y, start_ms, frames[loud])
    path = _path(mismatch, cands, enough)
    rows = np.arange(len(path))
    picked = mismatch[rows, path]
    good = loud & (picked <= TRACK_GOOD_MISMATCH)
    octave = round(1200.0 / TRACK_CAND_CENTS)
    low = path - octave
    halves = good & (low >= 0)
    below = minimum_filter1d(mismatch, 5, axis=1, mode="nearest")[rows[halves], low[halves]]
    lines = (picked[halves] > TRACK_HALF_MISMATCH) & (below < TRACK_HALF_RATIO * picked[halves])
    sub = 2 if len(lines) and np.mean(lines) > 0.5 else 1
    return frames[good], cands[path[good]], sub


@lru_cache(maxsize=128)
def _line_filter(period: int) -> np.ndarray:
    """Low-pass that keeps one demodulated harmonic line, ``TRACK_FILTER_PERIODS`` periods long."""
    n = int(TRACK_FILTER_PERIODS * period) | 1
    return firwin(n, TRACK_FILTER_CUTOFF * PYIN_SR / period, fs=PYIN_SR, window=("kaiser", 5.0))


@lru_cache(maxsize=1)
def _line_kernel() -> tuple[np.ndarray, np.ndarray]:
    """``(offset in periods, weight)`` of the model error in one phase measurement."""
    period = 64
    taps = _line_filter(period)
    return (np.arange(len(taps)) - (len(taps) - 1) / 2) / period, taps * period


def _phase_pitch(y: np.ndarray, warp: Warp, period: int, sub: int = 1) -> tuple[np.ndarray, ...]:
    """Pitch of the warped copy from the phase advance of its harmonic lines.

    Each line ``h`` of ``f_ref / sub`` (``f_ref`` is ``period`` samples) is shifted to zero and
    low-passed; the phase advance per sample divided by ``h`` gives the offset from that base,
    and the lines are weighted by their power. ``sub = 2`` when the signal also has lines half-way
    between the harmonics of ``f_ref`` (they would otherwise beat inside the filter). Returns
    warped pitch of ``f_ref`` (Hz), amplitude, the sample position of each value in the warped
    copy and the warp times ``t`` (input, ms) and ``u`` (warped, ms).
    """
    yw, t, u = warp.apply(y, PYIN_SR)
    period *= sub
    f_ref = PYIN_SR / period
    if len(yw) < 4 * period:
        return np.zeros(0), np.zeros(0), np.zeros(0), t, u
    taps = _line_filter(period)
    lead = _periodic_lead(yw, PYIN_SR, f_ref, TRACK_FILTER_PERIODS)
    yy = np.concatenate([lead, yw])
    h = np.arange(1, max(1, min(TRACK_MAX_HARM, int(TRACK_MAX_HARM_HZ / f_ref))) + 1)[:, None]
    carrier = np.exp(-2j * np.pi * np.arange(period) / period)[(h * np.arange(len(yy))) % period]
    z = fftconvolve(yy[None, :] * carrier, taps[None, :], mode="valid", axes=1)
    prod = z[:, 1:] * np.conj(z[:, :-1])
    weight = np.abs(prod) * h
    dphi = (weight * np.angle(prod) / h).sum(axis=0) / np.maximum(weight.sum(axis=0), 1e-30)
    f_w = sub * f_ref * (1.0 + dphi * period / (2 * np.pi))
    centre = np.arange(len(f_w)) + len(taps) / 2 - len(lead)
    return f_w, np.sqrt(np.abs(prod).sum(axis=0)), centre, t, u


def _solve_banded_spd(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """Solve a symmetric positive definite banded system (dense storage)."""
    rows, cols = np.nonzero(a)
    bw = int(np.max(np.abs(rows - cols)))
    ab = np.zeros((bw + 1, len(b)))
    for k in range(bw + 1):
        ab[bw - k, k:] = np.diagonal(a, k)
    return solveh_banded(ab, b)


def _residual_warp(
    model: Callable[[np.ndarray], np.ndarray], start_ms: float, end_ms: float
) -> tuple[Warp, int]:
    """The warp by ``model`` whose ``f_ref`` has a whole number of samples, and that number."""
    low = float(np.min(model(np.arange(start_ms, end_ms + 1.0, 1.0))))
    period = int(np.clip(np.ceil(PYIN_SR / low), 4, PYIN_SR // FMIN))
    return Warp(model=model, f_ref=PYIN_SR / period, start_ms=start_ms), period


def _repetition_mismatch(
    y: np.ndarray,
    start_ms: float,
    model: Callable[[np.ndarray], np.ndarray],
    end_ms: float,
    sub: int,
    tm: np.ndarray,
) -> np.ndarray:
    """Share of the power that does not repeat after one period of the copy warped by ``model``.

    One value per time of ``tm``, over two periods around it but nothing before
    ``TRACK_START_MS`` (neither model is checked there); NaN where there is no signal.
    Unlike the phase residual this is not what the track was fitted to: noise raises it alike
    for both models, and only a model that follows the pitch better lowers it.
    """
    warp, period = _residual_warp(model, start_ms, end_ms)
    yw, t, u = warp.apply(y, PYIN_SR)
    lag = period * sub
    if len(yw) <= lag:
        return np.full(len(tm), np.nan)
    diff = np.concatenate([[0.0], np.cumsum((yw[lag:] - yw[:-lag]) ** 2)])
    power = np.concatenate([[0.0], np.cumsum(yw[lag:] ** 2 + yw[:-lag] ** 2)])
    first = np.interp(tm, t, u) * (PYIN_SR / 1000.0) - lag / 2 - period
    lowest = np.interp(TRACK_START_MS, t, u) * (PYIN_SR / 1000.0)
    a = np.clip(np.rint(np.maximum(first, lowest)).astype(int), 0, len(diff) - 1)
    b = np.clip(np.rint(first + 2 * period).astype(int), 0, len(diff) - 1)
    total = power[b] - power[a]
    return np.where(total > 0, (diff[b] - diff[a]) / np.where(total > 0, total, 1.0), np.nan)


def _phase_residual(
    y: np.ndarray, start_ms: float, model: Callable[[np.ndarray], np.ndarray], end_ms: float, sub: int = 1
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """What the copy warped by ``model`` still shows of a pitch error, per frame from 30 ms.

    Returns frame times (ms), the residual in semitones (measured pitch of the warped copy
    over ``f_ref``) and a level weight in 0.02 to 1; all empty when there is too little signal.
    """
    none = np.zeros(0), np.zeros(0), np.zeros(0)
    end = start_ms + len(y) / PYIN_SR * 1000.0
    warp, period = _residual_warp(model, start_ms, end_ms)
    f_w, amp, centre, t, u = _phase_pitch(y, warp, period, sub)
    if len(f_w) == 0:
        return none
    tm = np.arange(TRACK_START_MS, min(end - 1.0, end_ms + 1.0), TRACK_NODE_MS)
    uk = np.interp(tm, t, u) * (PYIN_SR / 1000.0)
    first = (FADE_IN_MS / 1000.0) * PYIN_SR + WARP_IF_EDGE_PERIODS * period
    ok = (uk >= max(centre[0], first)) & (uk <= centre[-1])
    if ok.sum() < WARP_MIN_FRAMES:
        return none
    tm, uk = tm[ok], uk[ok]
    resid = 12.0 * np.log2(np.clip(np.interp(uk, centre, f_w) * period / PYIN_SR, 0.6, 1.6))
    level = np.interp(uk, centre, amp)
    weight = np.clip(level / (0.1 * np.percentile(level, 75) + 1e-30), 0.02, 1.0)  # any level
    return tm, resid, weight


def _refine_track(
    y: np.ndarray, start_ms: float, nodes: np.ndarray, m: np.ndarray, sub: int, trust: np.ndarray
) -> np.ndarray | None:
    """Correct the node curve ``m`` (MIDI) until the warped copy shows no phase advance.

    What one frame measures is the model error seen through the line filter, so the correction
    is solved for with that kernel and an L1 penalty on the second differences of the curve
    (trend filtering by reweighting): between equally good fits it takes the one with the fewest
    corners. No node moves more than ``trust`` semitones from where it started: on a real kick
    the phase of a stretch that is not periodic is noise, and must not carry the curve away.

    None when after ``TRACK_GIVE_UP_STEP`` steps the residual is still far from what
    :func:`_track_is_better` accepts: most real kicks, which the track never describes.
    """
    low = np.maximum(m - trust, hz_to_midi(FMIN))
    high = np.minimum(m + trust, hz_to_midi(FMAX))
    diff = np.diff(np.eye(len(nodes)), 2, axis=0)
    for step in range(TRACK_ITER):
        model = _node_model(nodes, m)
        tm, resid, weight = _phase_residual(y, start_ms, model, nodes[-1], sub)
        if len(tm) == 0:
            break
        if step == TRACK_GIVE_UP_STEP:
            worst, rms = _residual_stats(resid, weight)
            if rms > TRACK_GIVE_UP_RMS_CENTS or worst > TRACK_GIVE_UP_WORST_CENTS:
                return None
        offset = (nodes[None, :] - tm[:, None]) * model(tm)[:, None] / (1000.0 * sub)  # in filter periods
        kernel = np.interp(offset, *_line_kernel(), left=0.0, right=0.0)
        # at high pitch the nodes are periods apart and a frame between them may see only the
        # side lobes, whose sum is about zero or negative: dividing by it would blow up the system
        total = kernel.sum(axis=1, keepdims=True)
        usable = total >= TRACK_MIN_ROW_SUM
        kernel = np.where(usable, kernel / np.where(usable, total, 1.0), 0.0)
        data = (kernel * weight[:, None]).T @ kernel + 1e-4 * np.eye(len(nodes))
        target = kernel.T @ (weight * resid)
        delta = np.zeros(len(nodes))
        for _ in range(TRACK_INNER):
            penalty = (diff.T * (TRACK_SMOOTH / (np.abs(diff @ (m + delta)) + TRACK_CORNER_ST))) @ diff
            delta = _solve_banded_spd(data + penalty, target - penalty @ m)
        delta = np.clip(m + delta, low, high) - m
        m = m + delta
        if np.abs(delta[nodes >= TRACK_START_MS]).max() < TRACK_CONVERGED_ST:
            break
    return m


def _residual_stats(resid: np.ndarray, weight: np.ndarray) -> tuple[float, float]:
    """``(worst, level-weighted RMS)`` of a phase residual in cents."""
    cents = SEMITONE_CENTS * resid
    heard = weight >= RESIDUAL_MIN_WEIGHT
    worst = float(np.abs(cents[heard]).max()) if heard.any() else np.inf
    return worst, float(np.sqrt(np.average(cents**2, weights=weight)))


def _node_model(nodes: np.ndarray, m: np.ndarray) -> Callable[[np.ndarray], np.ndarray]:
    """Pitch in Hz, linear in semitones between the nodes and flat beyond them."""
    values = m.copy()

    def model(tq: np.ndarray) -> np.ndarray:
        return midi_to_hz(np.interp(tq, nodes, values))

    return model


def _formula_warp(y: np.ndarray, t_frames: np.ndarray, start_ms: float) -> Warp:
    """One formula for the whole kick: pYIN seed, then refits on the phase of the fundamental.

    A stretched exponential is fitted to a pYIN pass and refined on the instantaneous frequency
    of the fundamental of its own warped copy (:func:`_instantaneous_pitch`). Exact for a kick
    whose sweep is such a curve.
    """
    n1 = max(1, int(len(y) / PYIN_SR * 1000 / HOP_MS))
    f1, _ = _pyin_pass1(y, n1)
    f1 = _dejump_octaves(f1)  # D-217: a seed that flips between a note and its octave bends the model
    t1 = start_ms + grid(n1)
    span = (start_ms, float(max(t_frames[-1], t1[-1])))
    warp = fit_warp(t1, f1, span, start_ms)
    for i in range(WARP_IF_ITER):
        f_if, amp = _instantaneous_pitch(y, PYIN_SR, warp, t_frames)
        if not np.any(amp > 0):
            break
        prev = hz_to_midi(warp.model(t_frames))
        resid = hz_to_midi(f_if) - prev
        ok = (t_frames >= TRACK_START_MS) & (np.abs(resid) <= WARP_IF_MAX_ST)
        ok &= amp >= amp.max() * 10 ** (WARP_IF_GATE_DB / 20)
        if ok.sum() < WARP_MIN_FRAMES:
            break
        step = 1.0 if i == 0 else WARP_IF_DAMPING  # damped after the first step: no two-cycle
        target = midi_to_hz(prev + step * resid)
        new = fit_warp(t_frames, np.where(ok, target, np.nan), span, start_ms)
        track = t_frames >= TRACK_START_MS
        change = np.nanmax(
            np.abs(hz_to_midi(new.model(t_frames[track])) - hz_to_midi(warp.model(t_frames[track])))
        )
        warp = new
        if change * SEMITONE_CENTS < WARP_IF_CONVERGED_CENTS:
            break
    return warp


def _track_warp(
    x: np.ndarray, y: np.ndarray, sr: int, t_frames: np.ndarray, start_ms: float
) -> tuple[Warp, np.ndarray, int] | None:
    """The frame-wise measured track: ``(warp, its node times, sub)``, or None.

    None when fewer than ``WARP_MIN_FRAMES`` frames are periodic, or when the refinement gives
    up (:func:`_refine_track`). ``sub`` as in :func:`_seed_track`.
    """
    tail = np.nan_to_num(np.asarray(x[int(TRACK_START_MS / 1000.0 * sr) :], dtype=np.float64))
    limited = _hard_limited_share(tail, sr) >= TRACK_LIMITED_SHARE
    frames, f0, sub = _seed_track(y, start_ms, TRACK_ENOUGH_LIMITED if limited else TRACK_ENOUGH)
    if len(frames) < WARP_MIN_FRAMES:
        return None
    f0 = _one_octave(f0)  # one octave for the whole curve, so the warp has no 1200 cent step
    # the curve ends with the last periodic frame and is held flat beyond it (no drift in silence)
    nodes = np.arange(start_ms, frames[-1] + 0.5 * TRACK_NODE_MS, TRACK_NODE_MS)
    seed = np.interp(nodes, frames, hz_to_midi(f0))
    slope = (hz_to_midi(f0[1]) - hz_to_midi(f0[0])) / (frames[1] - frames[0])
    early = nodes < frames[0]  # before the first frame: continue the first slope backwards
    seed[early] += np.clip(slope, -0.5, 0.0) * (nodes[early] - frames[0])
    trust = np.where(early, TRACK_TRUST_EARLY_ST, TRACK_TRUST_ST)
    seed = np.clip(seed, hz_to_midi(FMIN), hz_to_midi(FMAX))
    refined = _refine_track(y, start_ms, nodes, seed, sub, trust)
    if refined is None:
        return None
    model = _node_model(nodes, refined)
    end = start_ms + len(y) / PYIN_SR * 1000.0
    span = np.arange(start_ms, max(float(t_frames[-1]), end, start_ms + HOP_MS), 1.0)
    f_ref = snap_f_ref(float(np.min(model(span))))
    return Warp(model=model, f_ref=f_ref, start_ms=start_ms, mode="track"), nodes, sub


def _track_is_better(
    y: np.ndarray, start_ms: float, formula: Warp, track: Warp, end_ms: float, sub: int
) -> bool:
    """Whether the track replaces the formula: only if the signal shows that the formula is wrong.

    Both models are judged by what their warped copy still shows of a pitch error. The track
    must leave a small one (the signal is periodic enough to be tracked at all), and at some
    audible frame the formula's must be larger or the two curves far apart. The track was
    fitted to that residual, so on noise it always looks good there; the frame therefore only
    counts if the audio itself also repeats clearly better under the track.
    """
    tm, resid_t, weight_t = _phase_residual(y, start_ms, track.model, end_ms, sub)
    tm_f, resid_f, _ = _phase_residual(y, start_ms, formula.model, end_ms, sub)
    if len(tm) == 0 or len(tm_f) == 0:
        return False
    worst_t, rms_t = _residual_stats(resid_t, weight_t)
    if not (rms_t <= TRACK_CLEAN_RMS_CENTS and worst_t <= TRACK_CLEAN_WORST_CENTS):
        return False
    # frame by frame: a release that is noisy for both models does not count against the formula
    excess = SEMITONE_CENTS * (np.abs(np.interp(tm, tm_f, resid_f)) - np.abs(resid_t))
    # a corner narrower than the line filter hardly shows in the residual, only between the curves
    apart = 1200.0 * np.abs(np.log2(formula.model(tm) / track.model(tm)))
    suspect = (weight_t >= RESIDUAL_MIN_WEIGHT) & (
        (excess > FORMULA_FAIL_EXCESS_CENTS) | (apart > FORMULA_FAIL_APART_CENTS)
    )
    if not suspect.any():
        return False
    at = tm[suspect]
    by_formula = _repetition_mismatch(y, start_ms, formula.model, end_ms, sub, at)
    by_track = _repetition_mismatch(y, start_ms, track.model, end_ms, sub, at)
    return bool(np.any(by_formula > FORMULA_FAIL_REPEAT * by_track))


def estimate_warp(x: np.ndarray, sr: int, n_frames: int, start_ms: float = CONTEXT_MS) -> Warp:
    """Shared warp for the trackers (see the module doc): formula, or the track where it fails.

    Parameters
    ----------
    x : numpy.ndarray
        Mono signal starting at the onset.
    sr : int
        Sample rate.
    n_frames : int
        Number of 5 ms onset-grid frames.
    start_ms : float
        Analysis start (see :func:`context_start`).
    """
    y = _pyin_input(x, sr, start_ms)
    t_frames = grid(n_frames)
    if len(y) < int(0.02 * PYIN_SR):
        return Warp(start_ms=start_ms)
    formula = _formula_warp(y, t_frames, start_ms)
    tracked = _track_warp(x, y, sr, t_frames, start_ms)
    if tracked is None:
        return formula
    track, nodes, sub = tracked
    return track if _track_is_better(y, start_ms, formula, track, float(nodes[-1]), sub) else formula


def _unwarp(
    fw: np.ndarray,
    cw: np.ndarray,
    hop_ms: float,
    warp: Warp,
    t_frames: np.ndarray,
    t: np.ndarray,
    u: np.ndarray,
) -> tuple[np.ndarray, np.ndarray]:
    """Map warped-frame estimates (centred at ``j * hop_ms``) to onset-grid frames from 30 ms."""
    f, c = _empty(len(t_frames))
    ok = (t_frames >= TRACK_START_MS) & (t_frames <= t[-1])
    if not ok.any() or len(fw) == 0:
        return f, c
    pos = np.interp(t_frames[ok], t, u) / hop_ms
    j = np.clip(np.floor(pos).astype(int), 0, max(len(fw) - 2, 0))
    a = np.clip(pos - j, 0.0, 1.0)
    j1 = np.minimum(j + 1, len(fw) - 1)
    with np.errstate(divide="ignore", invalid="ignore"):
        lm = np.log2(np.where(fw > 0, fw, np.nan))
    both = (1 - a) * lm[j] + a * lm[j1]
    near = np.where(a < 0.5, lm[j], lm[j1])
    v = np.where(np.isfinite(both), both, near)
    f[ok] = 2.0**v * warp.ratio(t_frames[ok])
    c[ok] = (1 - a) * np.nan_to_num(cw[j]) + a * np.nan_to_num(cw[j1])
    f = np.where((f >= FMIN) & (f <= FMAX), f, np.nan)
    return f, np.clip(c, 0.0, 1.0)


# --------------------------------------------------------------------------- pYIN


def _pyin_raw(y: np.ndarray, frame: int, fmin: float) -> tuple[np.ndarray, np.ndarray]:
    """librosa pYIN at ``PYIN_SR`` with a 5 ms hop; frames centred at ``k * 5 ms``."""
    hop = int(PYIN_SR * HOP_MS / 1000)
    if len(y) < 2:
        return np.full(1, np.nan), np.zeros(1)
    fmin = max(fmin, 2.0 * PYIN_SR / frame * (1.0 + 1e-6) + 1e-3)  # two periods of fmin must fit the frame
    f0, _, prob = librosa.pyin(
        y,
        fmin=fmin,
        fmax=FMAX,
        sr=PYIN_SR,
        frame_length=frame,
        hop_length=hop,
        center=True,
        fill_na=np.nan,
    )
    prob = np.clip(np.nan_to_num(np.asarray(prob, dtype=np.float64)), 0.0, 1.0)
    return np.where(prob >= PYIN_VOICED_PROB, f0, np.nan), prob


def _yin_refine(y: np.ndarray, f0: np.ndarray, frame: int) -> np.ndarray:
    """Refine voiced pYIN frames by parabolic interpolation of the fixed-window difference function.

    The window has the same length and centre for every lag around the decoded period, unlike
    librosa's (which sums over ``frame - lag`` samples and pulls troughs to shorter periods).
    """
    hop = int(PYIN_SR * HOP_MS / 1000)
    pad = np.concatenate([np.zeros(frame // 2), y, np.zeros(frame // 2 + frame)])
    out = f0.copy()
    for k in np.flatnonzero(np.isfinite(f0)):
        tau0 = PYIN_SR / f0[k]
        lags = np.arange(int(np.floor(tau0)) - YIN_REFINE_SPAN, int(np.ceil(tau0)) + YIN_REFINE_SPAN + 1)
        win = frame - lags[-1]
        if lags[0] < 2 or win < lags[-1]:
            continue
        s = pad[k * hop : k * hop + frame]
        starts = (frame - win - lags) // 2  # every lag's window centred on the frame centre
        d = np.array(
            [
                np.sum((s[a : a + win] - s[a + lag : a + lag + win]) ** 2)
                for a, lag in zip(starts, lags, strict=True)
            ]
        )
        i = int(np.argmin(d))
        if i == 0 or i == len(d) - 1:
            continue
        den = d[i - 1] - 2 * d[i] + d[i + 1]
        delta = 0.5 * (d[i - 1] - d[i + 1]) / den if den > 0 else 0.0
        out[k] = PYIN_SR / (lags[i] + delta)
    return out


def _merge_passes(
    long: tuple[np.ndarray, np.ndarray], short: tuple[np.ndarray, np.ndarray]
) -> tuple[np.ndarray, np.ndarray]:
    """Prefer the short-window estimate where it is voiced and at least ``SHORT_PREFER_HZ``."""
    use_short = np.isfinite(short[0]) & (np.nan_to_num(short[0]) >= SHORT_PREFER_HZ)
    return np.where(use_short, short[0], long[0]), np.where(use_short, short[1], long[1])


def _pyin_pass1(y: np.ndarray, n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    """Unwarped pYIN seed: 128 ms frames, plus 32 ms frames (pitch at least ``SHORT_FMIN``)."""
    out = []
    for frame, fmin in ((PYIN_FRAME, FMIN), (PYIN_FRAME // 4, SHORT_FMIN)):
        f0, prob = _pyin_raw(y, frame, fmin)
        out.append((_fit_len(f0, n_frames), _fit_len(prob, n_frames, 0.0)))
    return _merge_passes(out[0], out[1])


def track_pyin(
    x: np.ndarray, sr: int, n_frames: int, warp: Warp | None = None
) -> tuple[np.ndarray, np.ndarray]:
    """pYIN on a 1 kHz low-passed copy; ``(f0, voiced probability)`` per onset-grid frame.

    ``x`` starts at the onset. Frames before ``TRACK_START_MS`` are NaN with probability 0. A
    frame is *confident* when its probability is at least ``PYIN_CONFIDENT``. Without ``warp``
    the shared warp is estimated from ``x`` (:func:`estimate_warp`).
    """
    warp = warp or estimate_warp(x, sr, n_frames)
    y = _pyin_input(x, sr, warp.start_ms)
    if len(y) < int(0.02 * PYIN_SR):
        return _empty(n_frames)
    yw, t, u = warp.apply(y, PYIN_SR)
    yw = _normalise_level(yw, PYIN_SR, warp.f_ref)
    frame = int(np.clip(round(PYIN_PERIODS * PYIN_SR / warp.f_ref / 2) * 2, PYIN_MIN_FRAME, 2048))
    fw, pw = _pyin_raw(yw, frame, FMIN)
    fw = _yin_refine(yw, fw, frame)
    return _unwarp(fw, pw, HOP_MS, warp, grid(n_frames), t, u)


# --------------------------------------------------------------------------- SHS


@lru_cache(maxsize=2)
def _shs_matrix() -> tuple[sp.csr_matrix, np.ndarray, int]:
    """Sparse interpolation matrix mapping spectrum bins to SHS salience per candidate f0."""
    n_cand = int(np.floor(1200 * np.log2(FMAX / FMIN) / SHS_CENTS_STEP)) + 1
    cands = FMIN * 2.0 ** (np.arange(n_cand) * SHS_CENTS_STEP / 1200)
    bin_hz = SHS_SR / SHS_NFFT
    n_bins = int(SHS_FMAX_HARM / bin_hz) + 2
    rows, cols, vals = [], [], []
    for c, f0 in enumerate(cands):
        harmonics = np.arange(1, min(SHS_MAX_HARM, int(SHS_FMAX_HARM // f0)) + 1)
        pos = harmonics * f0 / bin_hz
        lo = np.floor(pos).astype(int)
        frac = pos - lo
        w = SHS_WEIGHT ** (harmonics - 1)
        rows += [*lo, *(lo + 1)]
        cols += [c] * (2 * len(harmonics))
        vals += [*(w * (1 - frac)), *(w * frac)]
    mat = sp.csr_matrix((vals, (rows, cols)), shape=(n_bins, n_cand))
    return mat, cands, n_bins


def _stft_frames(
    y: np.ndarray, hop: int, n_frames: int, win: int, nfft: int, clamp_start: bool = False
) -> np.ndarray:
    """Magnitude STFT with frames centred at ``k * hop``, shape ``(n_frames, bins)``.

    Zero padded at both ends; with ``clamp_start`` a frame never reaches before the first sample
    (frames within half a window of the start all use the first full window).
    """
    pad = np.concatenate(
        [np.zeros(win // 2), y, np.zeros(win + n_frames * hop)]
    )  # long enough for a clamped last frame
    first = hop * np.arange(n_frames)
    if clamp_start:
        first = np.maximum(first, win // 2)
    idx = np.arange(win)[None, :] + first[:, None]
    return np.abs(np.fft.rfft(pad[idx] * np.hanning(win), n=nfft, axis=1))


def shs_confidence(contrast_db: np.ndarray) -> np.ndarray:
    """Harmonic contrast (dB) to a confidence in 0 to 1: 0.5 at ``SHS_CONTRAST_DB``, NaN gives 0."""
    c = np.asarray(contrast_db, dtype=np.float64)
    conf = (np.where(np.isnan(c), -np.inf, c) - SHS_CONTRAST_DB) / SHS_CONTRAST_SPAN_DB + 0.5
    return np.clip(np.nan_to_num(conf, nan=0.0, neginf=0.0, posinf=1.0), 0.0, 1.0)


def _hard_limit(y: np.ndarray) -> np.ndarray:
    """Band-limit a level-normalised signal and clip it hard (only the edge timing is left)."""
    if len(y) < 64:
        return np.clip(SHS_DOUBLE_GAIN * y, -1.0, 1.0)
    sos = butter(4, SHS_DOUBLE_LOWPASS_HZ, btype="low", fs=SHS_SR, output="sos")
    return np.clip(SHS_DOUBLE_GAIN * sosfiltfilt(sos, y), -1.0, 1.0)


def _lag_mismatch(z: np.ndarray, at: np.ndarray, lag: float) -> float:
    """Mean squared difference of ``z[at]`` and ``z[at + lag]`` over their mean power."""
    a = z[at]
    b = np.interp(at + lag, np.arange(len(z)), z)
    return float(np.sum((a - b) ** 2) / (np.sum(a * a) + np.sum(b * b) + 1e-12))


def _doubled_period(z: np.ndarray, centre: int, f0: float) -> bool:
    """True if ``z`` repeats far better after two periods of ``f0`` than after one.

    Every second cycle then differs, so the pitch is ``f0 / 2`` however hard the signal is
    clipped. When one and two periods repeat equally well (a real tone at ``f0``, noise, an
    inharmonic partial) this is False.
    """
    lag = SHS_SR / f0
    span = SHS_DOUBLE_WINDOW * 2.0 * lag  # samples compared
    total = int(np.ceil(span + 2.0 * lag)) + 2
    if total > len(z):
        return False
    start = int(np.clip(centre - total // 2, 0, len(z) - total))
    at = start + np.arange(int(span))
    once = _lag_mismatch(z, at, lag)
    return once >= SHS_DOUBLE_FLOOR and _lag_mismatch(z, at, 2.0 * lag) <= SHS_DOUBLE_RATIO * once


def _shs_pass(
    y: np.ndarray, hop: int, n_frames: int, win: int, fmin: float, clamp_start: bool = False
) -> tuple[np.ndarray, np.ndarray]:
    """One SHS pass: ``(f0, harmonic contrast in dB)`` per frame (f0 NaN where silent)."""
    mag = _stft_frames(y, hop, n_frames, win, SHS_NFFT, clamp_start)
    mat, cands, n_bins = _shs_matrix()
    mag = mag[:, :n_bins]
    comp = np.sqrt(mag / (mag.max(axis=1, keepdims=True) + 1e-12))
    comp -= comp.mean(axis=1, keepdims=True)
    sal = np.asarray(comp @ mat)
    sal[:, cands < fmin] = -np.inf
    best = np.argmax(sal, axis=1)
    f0 = np.full(n_frames, np.nan)
    contrast = np.full(n_frames, -np.inf)
    floor = mag.max() * 1e-4
    bin_hz = SHS_SR / SHS_NFFT
    limited = _hard_limit(y)
    for k in range(n_frames):
        if mag[k].max() <= floor or not np.isfinite(sal[k, best[k]]):
            continue
        cand = _octave_check(mag[k] ** 2, cands[best[k]], bin_hz)
        if cand / 2 >= fmin and _doubled_period(limited, k * hop, _refine(mag[k], cand)):
            cand /= 2
        f0[k] = _refine(mag[k], cand)
        contrast[k] = harmonic_contrast_db(mag[k] ** 2, f0[k], bin_hz)
    return f0, contrast


def _octave_check(power: np.ndarray, f0: float, bin_hz: float) -> float:
    """Report the octave above when the odd harmonics of ``f0`` hold no power (a subharmonic pick).

    Subharmonic summation scores ``f0 / 2`` almost as high as ``f0`` for a tone with few
    harmonics, and the skirt of a strong line (a level change inside the window widens it) is
    enough to tip it. Only power that stands out as a peak counts as an odd harmonic: what the
    spectrum holds at ``h * f0`` above its level half a harmonic either side.
    """
    if 2 * f0 > FMAX:
        return f0
    odd = _harm_power(power, f0, bin_hz, np.array([1, 3, 5]), peaks_only=True)
    even = _harm_power(power, f0, bin_hz, np.array([2, 4, 6]))
    if even > 0 and odd < even * 10 ** (-SHS_OCTAVE_DB / 10):
        return 2 * f0
    return f0


def _harm_power(
    power: np.ndarray, f0: float, bin_hz: float, h: np.ndarray, peaks_only: bool = False
) -> float:
    """Power at the harmonics ``h * f0``.

    With ``peaks_only`` a harmonic counts only by its height above the level midway to its
    neighbours. When one harmonic above the first then holds nearly all of it, that lone line
    also has to be a spectral peak within ``SHS_PEAK_CENTS`` of where the even harmonics put it:
    otherwise it is an inharmonic partial, not proof of the fundamental.
    """
    idx = np.round(h * f0 / bin_hz).astype(int)
    keep = (idx > 0) & (idx < len(power) - 1)
    idx, h = idx[keep], h[keep]
    if len(idx) == 0:
        return 0.0
    at = np.maximum(np.maximum(power[idx - 1], power[idx]), power[idx + 1])
    if peaks_only:
        bins = np.arange(len(power))
        side = np.maximum(
            np.interp((h - 0.5) * f0 / bin_hz, bins, power), np.interp((h + 0.5) * f0 / bin_hz, bins, power)
        )
        at = np.maximum(at - side, 0.0)
        top = int(np.argmax(at))
        if h[top] > 1 and at[top] >= SHS_LONE_SHARE * at.sum() > 0:
            base = _even_base(power, f0 / bin_hz)
            if not _peak_near(power, np.array([h[top] * base]))[0]:
                at[top] = 0.0
    return float(at.sum())


def _peak_position(power: np.ndarray, j: int) -> float:
    """Sub-bin position of the local maximum at bin ``j`` (parabola on the log power)."""
    a, b, c = np.log(power[j - 1 : j + 2] + 1e-30)
    den = a - 2 * b + c
    return j + (float(np.clip(0.5 * (a - c) / den, -0.5, 0.5)) if den < 0 else 0.0)


def _even_base(power: np.ndarray, pos: float) -> float:
    """Line spacing ``f0`` (in bins) read from the strongest of the lines 2, 4 and 6 of ``pos``.

    A salience pick is pulled towards whatever it has to explain; the strong even line gives the
    spacing without that pull, so an inharmonic partial does not pass for an odd harmonic.
    """
    best, spacing = 0.0, pos
    for h in (2, 4, 6):
        centre = h * pos
        span = max(1, int(np.ceil(centre * (2 ** (SHS_PEAK_CENTS / 1200) - 1))))
        lo, hi = max(1, int(centre) - span), min(len(power) - 1, int(centre) + span + 2)
        if hi <= lo:
            continue
        j = lo + int(np.argmax(power[lo:hi]))
        if 0 < j < len(power) - 1 and power[j] >= max(power[j - 1], power[j + 1]) and power[j] > best:
            best, spacing = float(power[j]), _peak_position(power, j) / h
    return spacing


def _peak_near(power: np.ndarray, pos: np.ndarray) -> np.ndarray:
    """Whether a local maximum of ``power`` lies within ``SHS_PEAK_CENTS`` of each bin position.

    The peak position is read by a parabola on the log power; the tolerance is never under
    three quarters of a bin.
    """
    found = np.zeros(len(pos), dtype=bool)
    for i, p in enumerate(pos):
        tol = max(0.75, p * (2 ** (SHS_PEAK_CENTS / 1200) - 1))
        lo = max(1, int(np.floor(p - tol - 0.5)))
        hi = min(len(power) - 2, int(np.ceil(p + tol + 0.5)))
        for j in range(lo, hi + 1):
            if not (power[j] >= power[j - 1] and power[j] > power[j + 1]):
                continue
            if abs(_peak_position(power, j) - p) <= tol:
                found[i] = True
                break
    return found


def harmonic_contrast_db(
    power: np.ndarray, f0: float, bin_hz: float, n_harm: int = SHS_CONTRAST_HARM
) -> float:
    """Power at harmonics ``h * f0`` over power at ``(h + 0.5) * f0`` in dB (noise gives about 0 dB)."""
    if not np.isfinite(f0) or f0 <= 0:
        return -np.inf
    h = np.arange(1, n_harm + 1)
    h = h[(h + 0.5) * f0 / bin_hz < len(power) - 2]
    if len(h) == 0:
        return -np.inf
    on_idx = np.round(h * f0 / bin_hz).astype(int)
    on = np.maximum(np.maximum(power[on_idx - 1], power[on_idx]), power[on_idx + 1]).sum()
    off = np.interp((h + 0.5) * f0 / bin_hz, np.arange(len(power)), power).sum()
    return float(10 * np.log10((on + 1e-30) / (off + 1e-30)))


def _refine(spec: np.ndarray, f0: float, n_harm: int = 8) -> float:
    """Refine an f0 estimate from quadratically interpolated harmonic peaks (weighted by h * amp)."""
    bin_hz = SHS_SR / SHS_NFFT
    logm = np.log(spec + 1e-12)
    est, wsum = 0.0, 0.0
    for h in range(1, n_harm + 1):
        centre = h * f0 / bin_hz
        span = max(2, int(centre * (2 ** (30 / 1200) - 1)))
        lo, hi = int(centre) - span, int(centre) + span + 1
        if lo < 1 or hi >= len(spec) - 1:
            break
        i = lo + int(np.argmax(spec[lo:hi]))
        a, b, c = logm[i - 1], logm[i], logm[i + 1]
        denom = a - 2 * b + c
        # a parabola through three bins places a peak within half a bin; more means there is no
        # peak in reach (the skirt of another line) and the offset is held at the bin edge
        delta = float(np.clip(0.5 * (a - c) / denom, -0.5, 0.5)) if denom < 0 else 0.0
        w = h * spec[i]
        est += w * (i + delta) * bin_hz / h
        wsum += w
    return est / wsum if wsum > 0 else f0


def track_shs(
    x: np.ndarray, sr: int, n_frames: int, warp: Warp | None = None
) -> tuple[np.ndarray, np.ndarray]:
    """Subharmonic summation on the warped copy; ``(f0, confidence)`` per onset-grid frame.

    The confidence lies in 0 to 1 (:func:`shs_confidence` of the harmonic contrast) and a frame
    is voiced when it is at least 0.5. Frames before ``TRACK_START_MS`` are NaN (confidence 0).
    """
    warp = warp or estimate_warp(x, sr, n_frames)
    y = _resample(_analysis_part(x, sr, warp.start_ms), sr, SHS_SR)
    if len(y) < int(0.02 * SHS_SR):
        return _empty(n_frames)
    yw, t, u = warp.apply(y, SHS_SR)
    yw = _normalise_level(yw, SHS_SR, warp.f_ref)
    hop = int(SHS_SR * HOP_MS / 1000)
    win = int(np.clip(round(PYIN_PERIODS * SHS_SR / warp.f_ref / 2) * 2, SHS_WIN, 2 * SHS_WIN))
    fw, contrast = _shs_pass(yw, hop, int(len(yw) / hop) + 2, win, FMIN, clamp_start=True)
    f, c = _unwarp(fw, shs_confidence(contrast), HOP_MS, warp, grid(n_frames), t, u)
    return np.where(c >= 0.5, f, np.nan), c


# --------------------------------------------------------------------------- PESTO


@lru_cache(maxsize=1)
def _pesto_model() -> Any:
    import pesto  # optional heavy dependency (torch); weights ship inside the pinned wheel
    import torch

    torch.set_num_threads(1)
    model = pesto.load_model("mir-1k_g7", step_size=HOP_MS / PESTO_FACTOR, sampling_rate=16000)
    if abs(model.hop_size - HOP_MS / PESTO_FACTOR) > 1e-6:
        raise RuntimeError("PESTO hop is not an integer number of samples")
    model.eval()
    return model


def pesto_available() -> bool:
    """True if PESTO and torch import and the model loads."""
    try:
        _pesto_model()
    except Exception as exc:
        LOG.warning("PESTO unavailable: %s", type(exc).__name__)
        return False
    return True


def _pesto_raw(y: np.ndarray, n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    """PESTO on ``y`` sampled at ``16000 / PESTO_FACTOR``; real Hz and confidence per 5 ms frame."""
    import torch

    model = _pesto_model()
    virtual_sr = 16000 / PESTO_FACTOR
    need = max(int(n_frames * HOP_MS / 1000 * virtual_sr) + 1, PESTO_MIN_SAMPLES)
    y = np.concatenate([y.astype(np.float32), np.zeros(max(0, need - len(y)), dtype=np.float32)])
    with torch.inference_mode():
        out = model(torch.from_numpy(np.ascontiguousarray(y)), convert_to_freq=True, return_activations=False)
    f0 = _fit_len(out[0].numpy() / PESTO_FACTOR, n_frames) * 2.0 ** (-PESTO_HALF_BIN_ST / 12)
    conf = np.clip(np.nan_to_num(_fit_len(out[1].numpy(), n_frames, 0.0)), 0.0, 1.0)
    return np.where((conf >= PESTO_CONF) & (f0 <= PESTO_MAX_HZ) & (f0 >= FMIN), f0, np.nan), conf


def track_pesto(
    x: np.ndarray, sr: int, n_frames: int, warp: Warp | None = None
) -> tuple[np.ndarray, np.ndarray]:
    """PESTO on the warped copy at a virtual pitch shift of ``PESTO_FACTOR``; ``(f0, confidence)``.

    Frames before ``TRACK_START_MS`` are NaN (confidence 0); a frame is voiced (and confident)
    when its confidence is at least ``PESTO_CONF``.
    """
    warp = warp or estimate_warp(x, sr, n_frames)
    virtual_sr = 16000 / PESTO_FACTOR
    y = _resample(_analysis_part(x, sr, warp.start_ms), sr, virtual_sr)
    if len(y) < int(0.02 * virtual_sr):
        return _empty(n_frames)
    yw, t, u = warp.apply(y, virtual_sr)
    yw = _normalise_level(yw, virtual_sr, warp.f_ref)
    fw, cw = _pesto_raw(yw, int(len(yw) / virtual_sr * 1000 / HOP_MS) + 2)
    edge = grid(len(fw)) < FADE_IN_MS + PESTO_EDGE_PERIODS * 1000.0 / warp.f_ref  # padding dominates
    fw, cw = np.where(edge, np.nan, fw), np.where(edge, 0.0, cw)
    f, c = _unwarp(fw, cw, HOP_MS, warp, grid(n_frames), t, u)
    return np.where(c >= PESTO_CONF, f, np.nan), c


# --------------------------------------------------------------------------- consensus and fit


@dataclass
class PitchResult:
    """Per-frame pitch (MIDI; NaN where rejected and before ``TRACK_START_MS``) and fitted envelope.

    ``midi`` is the consensus curve, exactly the frames the envelope is fitted on;
    ``confidence`` is the mean tracker confidence on accepted frames and 0 elsewhere;
    ``rejected`` marks frames with at least two voiced trackers that disagree.
    """

    t_ms: np.ndarray
    midi: np.ndarray
    confidence: np.ndarray
    raw: dict[str, np.ndarray]
    features: dict[str, float]
    rejected: np.ndarray = field(default_factory=lambda: np.zeros(0, dtype=bool))


def consensus(
    estimates: list[np.ndarray], strict_two: bool, precise: int | None = None
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Combine tracker f0 arrays (NaN = unvoiced).

    Agreement decides whether a frame is accepted; the reported value is the estimate of the
    ``precise`` tracker when it is voiced, else the median.

    Returns
    -------
    tuple
        Consensus MIDI (NaN if rejected), number of voiced trackers, and a boolean "all trackers
        voiced and agreeing" mask.
    """
    m = np.vstack([hz_to_midi(e) for e in estimates])
    voiced = np.isfinite(m)
    n_voiced = voiced.sum(axis=0)
    spread = np.nanmax(np.where(voiced, m, -np.inf), axis=0) - np.nanmin(np.where(voiced, m, np.inf), axis=0)
    limit = (AGREE_CENTS_TWO_WAY if strict_two else AGREE_CENTS) / SEMITONE_CENTS
    need = len(estimates) if strict_two else 2
    ok = (n_voiced >= need) & (spread <= limit)
    with np.errstate(all="ignore"), warnings.catch_warnings():
        warnings.simplefilter("ignore", RuntimeWarning)
        med = np.nanmedian(np.where(voiced, m, np.nan), axis=0)
    if precise is not None:
        med = np.where(voiced[precise], m[precise], med)
    all_agree = ok & (n_voiced == len(estimates))
    return np.where(ok, med, np.nan), n_voiced, all_agree


def envelope_model(t: np.ndarray, end: float, drop: float, tau: float, curv: float) -> np.ndarray:
    """Stretched exponential pitch envelope in semitones: ``end + drop * exp(-(t / tau) ** curv)``."""
    return end + drop * np.exp(-((np.maximum(t, 0.0) / tau) ** curv))


def _forward_jacobian(
    fun: Callable[[np.ndarray], np.ndarray],
    p: np.ndarray,
    f0: np.ndarray,
    lo: np.ndarray,
    hi: np.ndarray,
) -> np.ndarray:
    """Forward differences of ``fun`` at ``p``, step for step what SciPy's ``"2-point"`` does.

    The same numbers (the fit has near-equal local minima, so a different derivative changes some
    curves) without the generic machinery around them, which cost a sixth of every fit. ``f0`` is
    ``fun(p)``; a step that would leave ``[lo, hi]`` turns around.
    """
    h = _DIFF_STEP * np.where(p >= 0, 1.0, -1.0) * np.maximum(1.0, np.abs(p))
    below, above = p - lo, hi - p
    fits = np.abs(h) <= np.maximum(below, above)
    h = np.where(((p + h < lo) | (p + h > hi)) & fits, -h, h)
    h = np.where(fits, h, np.where(above >= below, above, -below))
    jac = np.empty((len(f0), len(p)), order="F")  # the layout changes the solver's rounding
    for i in range(len(p)):
        q = p.copy()
        q[i] += h[i]
        jac[:, i] = (fun(q) - f0) / (q[i] - p[i])
    return jac


def _fit_stretched(
    t: np.ndarray, m: np.ndarray, free_curvature: bool, loss: str = "linear", min_drop: float = -12.0
) -> tuple[np.ndarray, float] | None:
    """Least-squares envelope in semitones (curvature fixed at 1 unless ``free_curvature``).

    Several time-constant starts; each initial drop extrapolates the first frame back to the
    onset. Returns ``(end, drop, tau, curvature)`` and the RMS error in semitones.
    """
    if len(t) < WARP_MIN_FRAMES:
        return None
    end0 = float(np.median(m[-max(3, len(m) // 5) :]))
    lo_end = max(0.0, float(m.min()) - 2.0)
    hi_end = min(127.0, float(m.max()) + 0.5)
    end0 = float(np.clip(end0, lo_end + 1e-6, hi_end - 1e-6))
    best: tuple[np.ndarray, float] | None = None
    best_cost = np.inf
    for tau0 in (8.0, 20.0, 40.0, 80.0, 200.0):
        drop0 = float(np.clip((m[0] - end0) * np.exp(t[0] / tau0), 0.5, 60.0))
        x0 = [end0, drop0, tau0] + ([1.0] if free_curvature else [])
        lo = [lo_end, min_drop, 1.0] + ([0.3] if free_curvature else [])
        hi = [hi_end, 72.0, FIT_MAX_TAU_MS] + ([3.0] if free_curvature else [])

        def resid(p: np.ndarray) -> np.ndarray:
            return envelope_model(t, p[0], p[1], p[2], p[3] if free_curvature else 1.0) - m

        lower, upper = np.array(lo), np.array(hi)

        def jac(
            p: np.ndarray,
            resid: Callable[[np.ndarray], np.ndarray] = resid,
            lower: np.ndarray = lower,
            upper: np.ndarray = upper,
        ) -> np.ndarray:
            return _forward_jacobian(resid, p, resid(p), lower, upper)

        try:
            res = least_squares(resid, x0=x0, jac=jac, bounds=(lo, hi), loss=loss, f_scale=0.3, x_scale="jac")
        except ValueError:
            continue
        if res.cost < best_cost:
            best_cost = float(res.cost)
            best = (np.asarray(res.x, dtype=np.float64), float(np.sqrt(np.mean(resid(res.x) ** 2))))
    if best is None:
        return None
    p = best[0] if free_curvature else np.r_[best[0], 1.0]
    return p, best[1]


def fit_envelope(t: np.ndarray, m: np.ndarray) -> dict[str, float]:
    """Fit the pitch envelope on tracked frames from ``TRACK_START_MS``, extrapolated to the onset.

    A pure exponential in semitones (curvature 1) is fitted first; the free curvature is kept
    only when it cuts the RMS error to ``FIT_CURV_GAIN`` of it and by ``FIT_CURV_MIN_CENTS``.
    Frames before ``TRACK_START_MS`` are ignored even if present (old cached curves).

    Returns start/end (Hz and MIDI), drop (semitones), time constant (ms), curvature, the time
    to settle within one semitone of the end, and the RMS fit error in cents. A fit is only kept
    (``pitch_fit_ok``) when the envelope settles before the last tracked frame plus
    ``FIT_SETTLE_SLACK_MS`` (the end note is then identified by the data).
    """
    t = np.asarray(t, dtype=np.float64)
    m = np.asarray(m, dtype=np.float64)
    sel = np.isfinite(m) & (t >= TRACK_START_MS)
    t, m = t[sel], m[sel]
    nan = float("nan")
    out = {
        "pitch_fit_ok": 0.0,
        "pitch_start_midi": nan,
        "pitch_end_midi": nan,
        "pitch_start_hz": nan,
        "pitch_end_hz": nan,
        "pitch_drop_st": nan,
        "pitch_tau_ms": nan,
        "pitch_curvature": nan,
        "pitch_settle_ms": nan,
        "pitch_fit_rmse_cents": nan,
        "pitch_fit_frames": float(len(t)),
        "pitch_first_ms": float(t[0]) if len(t) else nan,
    }
    if len(t) < FIT_MIN_FRAMES:
        return out
    fixed = _fit_stretched(t, m, free_curvature=False)
    free = _fit_stretched(t, m, free_curvature=True)
    fit = fixed
    if free is not None and (
        fixed is None
        or (
            free[1] <= FIT_CURV_GAIN * fixed[1]
            and (fixed[1] - free[1]) * SEMITONE_CENTS >= FIT_CURV_MIN_CENTS
        )
    ):
        fit = free
    if fit is None:
        return out
    end, drop, tau, curv = (float(v) for v in fit[0])
    settle = tau * np.log(abs(drop)) ** (1.0 / curv) if abs(drop) > 1.0 else 0.0
    if settle > t[-1] + FIT_SETTLE_SLACK_MS:
        return out
    out.update(
        pitch_fit_ok=1.0,
        pitch_start_midi=end + drop,
        pitch_end_midi=end,
        pitch_start_hz=float(midi_to_hz(end + drop)),
        pitch_end_hz=float(midi_to_hz(end)),
        pitch_drop_st=drop,
        pitch_tau_ms=tau,
        pitch_curvature=curv,
        pitch_settle_ms=float(settle),
        pitch_fit_rmse_cents=fit[1] * SEMITONE_CENTS,
    )
    return out


def extend_sweep(midi: np.ndarray, zc_midi: np.ndarray, t: np.ndarray, skip_ms: float) -> np.ndarray:
    """Legacy zero-crossing sweep extension (D-031). Not used by :func:`track_pitch` since D-178.

    Kept only so the shared unit test of its stopping rule still imports; it never fills a frame
    before ``TRACK_START_MS``.
    """
    out = np.full_like(midi, np.nan)
    tol = AGREE_CENTS / SEMITONE_CENTS
    anchors = [
        k for k in np.flatnonzero(np.isfinite(midi))[:SWEEP_ANCHOR_SEARCH] if abs(zc_midi[k] - midi[k]) <= tol
    ]
    if not anchors:
        return out
    k0 = int(anchors[0])
    prev = midi[k0]
    for k in range(k0 - 1, -1, -1):
        if t[k] < max(skip_ms, TRACK_START_MS):
            break
        if np.isfinite(midi[k]):
            prev = midi[k]
            continue
        if not np.isfinite(zc_midi[k]):
            break
        step = zc_midi[k] - prev
        if step > SWEEP_MAX_STEP_ST or step < -SWEEP_MAX_FALL_ST:
            break
        out[k] = zc_midi[k]
        prev = zc_midi[k]
    return out


def track_pitch(
    x: np.ndarray,
    sr: int,
    onset: int,
    end: int,
    skip_ms: float,
    tail_start_ms: float,
    use_pesto: bool = True,
) -> PitchResult:
    """Run the trackers between ``onset`` and ``end`` and build the consensus curve.

    Parameters
    ----------
    x : numpy.ndarray
        Mono signal at ``sr``.
    sr : int
        Sample rate (48 kHz).
    onset, end : int
        Analysis span in samples.
    skip_ms : float
        Tok length: analysis windows start at :func:`context_start` (15 to 30 ms, never inside
        the tok); frames are tracked from ``TRACK_START_MS`` whatever the tok length.
    tail_start_ms : float
        Punch/tail boundary, used to report agreement on the tail.
    use_pesto : bool
        Include the neural tracker (otherwise two trackers and the stricter rule).
    """
    seg = np.asarray(x[onset:end], dtype=np.float64)
    seg = np.where(np.isfinite(seg), seg, 0.0)
    n_frames = max(1, int(len(seg) / sr * 1000 / HOP_MS))
    t = grid(n_frames)
    warp = estimate_warp(seg, sr, n_frames, context_start(skip_ms))
    raw: dict[str, np.ndarray] = {}
    conf: dict[str, np.ndarray] = {}
    raw["pyin"], conf["pyin"] = track_pyin(seg, sr, n_frames, warp)
    raw["shs"], conf["shs"] = track_shs(seg, sr, n_frames, warp)
    if use_pesto:
        raw["pesto"], conf["pesto"] = track_pesto(seg, sr, n_frames, warp)
    hop = int(sr * HOP_MS / 1000)
    centre = np.clip((np.arange(n_frames) * hop), 0, max(len(seg) - 1, 0))
    env = 20 * np.log10(
        np.array([np.sqrt(np.mean(seg[max(0, c - hop) : c + hop] ** 2)) if len(seg) else 0.0 for c in centre])
        + 1e-12
    )
    gate = env >= env.max() + ENERGY_GATE_DB
    active = gate & (t >= TRACK_START_MS)
    for key in raw:
        raw[key] = np.where(active, raw[key], np.nan)
        conf[key] = np.where(active, np.nan_to_num(conf[key]), 0.0)
    midi, n_voiced, all_agree = consensus(list(raw.values()), strict_two=not use_pesto, precise=0)
    accepted = np.isfinite(midi)
    candidates = active & (n_voiced >= 2)
    rejected = candidates & ~accepted
    tail = active & (t >= tail_start_ms)
    two_plus = tail & (n_voiced >= 2)
    confidence = np.where(accepted, np.mean(list(conf.values()), axis=0), 0.0)
    feats = fit_envelope(t, midi)
    tail_sel = accepted & (t >= max(tail_start_ms, feats.get("pitch_settle_ms") or 0.0))
    if not tail_sel.any():
        tail_sel = accepted & (t >= tail_start_ms)
    tail_midi = float(np.median(midi[tail_sel])) if tail_sel.any() else float("nan")
    feats.update(
        pitch_tail_midi=tail_midi,
        pitch_tail_hz=float(midi_to_hz(tail_midi)) if np.isfinite(tail_midi) else float("nan"),
        pitch_tail_frames=float(tail.sum()),
        pitch_accept_rate_tail=float(accepted[tail].mean()) if tail.any() else float("nan"),
        pitch_agree_rate_tail=float(accepted[two_plus].mean()) if two_plus.any() else float("nan"),
        pitch_all3_rate_tail=float(all_agree[tail].mean()) if tail.any() and use_pesto else float("nan"),
        pitch_rejected_frames=float(rejected.sum()),
        pitch_rejected_ratio=float(rejected[candidates].mean()) if candidates.any() else float("nan"),
        pitch_trackers=float(len(raw)),
        pitch_warp_mode=float(WARP_MODES[warp.mode]),
        pitch_sweep_frames=0.0,  # D-178: no zero-crossing sweep extension; column kept for the report
    )
    for t_probe in (30, 50, 100, 200):
        k = int(t_probe / HOP_MS)
        feats[f"pitch_midi_{t_probe}ms"] = (
            float(midi[k]) if k < n_frames and np.isfinite(midi[k]) else float("nan")
        )
    return PitchResult(t_ms=t, midi=midi, confidence=confidence, raw=raw, features=feats, rejected=rejected)
