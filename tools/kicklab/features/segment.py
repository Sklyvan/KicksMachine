"""Segmentation: onset, tok length, punch/tail boundary, useful length and gate shape (BRIEF 5.2)."""

from __future__ import annotations

from collections.abc import Iterator
from dataclasses import asdict, dataclass
from typing import NamedTuple

import numpy as np
from scipy.ndimage import median_filter, uniform_filter1d
from scipy.signal import butter, fftconvolve, sosfiltfilt

from kicklab.features.loudness import power_db

ONSET_REL = 0.01  # first sample above 1 % of the absolute peak (-40 dB)
USEFUL_REL_DB = -60.0
TOK_FFT = 256
TOK_BAND = (1000.0, 16000.0)
BODY_FFT = 2048
BODY_BAND = (20.0, 4000.0)
BODY_MELS = 40
BODY_SMOOTH = 8
TOK_MIN_MS, TOK_MAX_MS = 1.0, 30.0
TOK_FLUX_REL = 0.2
TOK_HP_HZ = 1000.0
TOK_DROP_DB = 12.0
TOK_STEP_FLOOR_DB = 2.0  # smallest step of the click above the body's own high band that is measured
TOK_CLICK_FRAMES = 4  # last frames of the click whose median is its level at a candidate end
TOK_BODY_MS = 10  # frames after a candidate end whose loudest is the body's high-band ceiling
TOK_HOLD_FRAMES = 5  # frames that must all stay below the threshold for the click to have ended
BOUNDARY_FLUX_REL = 0.15
BOUNDARY_MAX_MS = 500.0
BOUNDARY_AGREE_MS = 40.0
KNEE_CLEAR_DB = 1.5
KNEE_WIN_MS = 10.0
KNEE_MAX_REL = 0.6
KNEE_STEP_DB = 0.5  # smallest level drop taken for the end of a gated punch layer
KNEE_STEP_RATIO = 4.0  # and the drop must be this many times the RMS error the fit leaves
KNEE_STEP_WIN_MS = 25.0  # Hann window of the envelope the drop is read on
KNEE_STEP_MIN_MS = 35.0  # first frame centre used: the end of the tok is not a boundary
KNEE_STEP_MIN_FRAMES = 8  # frames wholly on each side of a break
HOLD_DROP_DB = 6.0
RELEASE_DROP_DB = 40.0
HARD_CUT_DB_PER_MS = 1.0
RELEASE_LOOKBACK_MS = 40.0  # level of the hold read on the samples before its end
RELEASE_LOOKAHEAD_MS = 10.0  # samples read after the frame envelope's release end
GATE_MIN_TAIL_MS = 30.0  # shortest stretch the gate type is read on
NATURAL_R2 = 0.9
NATURAL_HOLD_RATIO = 0.4
DC_FLAT_REL = 1e-3  # a stretch counts as silent when it stays within -60 dB of the largest excursion
DC_MIN_MS = 1.0
DC_MIN_TAIL_MS = 20.0  # at the end of the file: longer than half a cycle of a 25 Hz tail
DC_INSIDE_REL = 0.25
DC_AGREE_REL = 0.2
OFFSET_TAIL_MS = 150.0
SWEEP_BAND_HZ = (20.0, 300.0)
SWEEP_MARGIN_MS = 5.0  # crossings this close to the tok are left out (filter ringing of the click)
SWEEP_MIN_CROSSINGS = 12
SWEEP_COARSE_ORDER = 4
SWEEP_COARSE_STEP_MS = 3.0
SWEEP_FINE_ORDER = 3
SWEEP_FINE_PRE_MS, SWEEP_FINE_POST_MS = 60.0, 120.0
SWEEP_FINE_SPAN_MS = 25.0
SWEEP_CLEAR_RAD = 0.01  # RMS phase error the kink must remove against a smooth curve (no sweep end)
SWEEP_CLEAR_FILTERED_RAD = 0.03  # the same behind a filter, whose ringing bends a steady track
SWEEP_CLEAR_RATIO = 5.0  # and that gain must be this many times the error the kink model leaves
SWEEP_FIT_RAD = 0.1  # largest RMS phase error of the kink model for the track to be trusted
SWEEP_BAND_F = (
    9.0  # squared error within 9 / (degrees of freedom) of the minimum: the 3 sigma band of the break
)
SWEEP_MAX_WIDTH_MS = 5.0  # furthest break inside that band for the answer to count
SWEEP_CAPTURE_WIN_MS = 50.0  # window of the spread of the limited track: a cycle of a 20 Hz tone
SWEEP_CAPTURE_MIN = 0.7  # spread below which the limiter is not held by a tone (tone 0.95, noise 0.1)
SWEEP_PERIODS = (2, 4, 6)  # crossing patterns tried in turn: 2, 4 and 6 crossings per cycle (D-270)
SWEEP_PERIOD_GAIN = 0.5  # a longer pattern replaces a shorter one only when it halves the phase error
SWEEP_FINE_RECENTRE = 3  # fine scans, each centred on the last answer while it sits near an edge
SETTLE_SEMITONES = 1.0  # a sweep has settled once it stays within one semitone of its end (as the pitch)
SETTLE_MIN_DROP = 2.0  # semitones the track must fall from its start for a settle time to exist
SETTLE_END_MS = 60.0  # the end pitch is the median over this last stretch of the track
SETTLE_PATTERN_RAD = 0.03  # largest phase error of the crossing pattern at the steady end of the track
SETTLE_STRAY_REL = 0.1  # largest log deviation of a pattern span from its running median (no stray crossing)
SETTLE_KINK_RATIO = 1.1  # a fitted break this close after the settle time is the end of a blurred ramp


@dataclass
class Segments:
    """Segment boundaries in samples (absolute) and milliseconds (relative to the onset)."""

    onset: int
    peak_db: float
    tok_ms: float
    tok_contrast_db: float
    tok_step_db: float  # step of the click above the body's high band; below the floor the tok is NaN
    tok_status: str  # measured, capped (30 ms or longer), low_contrast (NaN) or short (input under 12 ms)
    tok_region_ms: float  # always finite: the tok/punch split used by the other features
    attack_ms: float
    boundary_ms: float
    boundary_flux_ms: float
    boundary_knee_ms: float
    boundary_source: str  # sweep_end, level_drop, knee, settle or flux_knee: the cue that set the boundary
    useful_ms: float
    hold_ms: float
    release_ms: float
    release_slope_db_ms: float
    tail_decay_r2: float
    gate_type: str
    truncated: bool

    def as_features(self) -> dict[str, float | str | bool]:
        """Flat dict for the feature table (``onset`` in ms)."""
        out = asdict(self)
        out.pop("onset")
        return {f"seg_{k}": v for k, v in out.items()}


def sanitise(x: np.ndarray, sr: int) -> np.ndarray:
    """``x`` without non-finite samples and without a constant offset (the input is not modified).

    A NaN or inf sample is a dropout: it becomes zero instead of poisoning every running sum. A
    constant (DC) offset is only observable where the file is silent, so it is measured there: on
    the silent lead (the samples before the first excursion larger than -60 dB of the largest one)
    or, when the file starts on the kick, on a silent stretch of at least 20 ms at the very end. A
    flat stretch at the very top or bottom of the signal range is the plateau of a clipped wave and
    is not taken for an offset. A file with no silent stretch gets the whole-cycle mean of its end
    when that reading is stable (see :func:`_steady_offset`) and is otherwise returned with its
    finite samples unchanged. The offset is never estimated from the mean of the file, which is
    biased by the partial cycles of a short low tone.

    Parameters
    ----------
    x : np.ndarray
        Mono signal.
    sr : int
        Sample rate in Hz.

    Returns
    -------
    np.ndarray
        Float64 signal of the same length.
    """
    y = np.asarray(x, dtype=np.float64)
    finite = np.isfinite(y)
    if not finite.any():
        return np.zeros(len(y))
    if finite.all() and (len(y) == 0 or y[0] == 0.0):
        return y  # the common case: nothing to repair
    vals = np.where(finite, y, np.nan)
    dc = 0.0
    for seq, min_ms in ((vals, DC_MIN_MS), (vals[::-1], DC_MIN_TAIL_MS)):
        ref = seq[np.isfinite(seq)][0]
        diff = np.where(np.isfinite(seq), seq - ref, 0.0)
        up, down = float(diff.max()), float(-diff.min())
        moved = np.abs(diff) > DC_FLAT_REL * max(up, down)
        run = int(np.argmax(moved)) if moved.any() else len(seq)
        # the level of a silent stretch lies inside the range of the signal; a level at its very
        # top or bottom is the plateau of a clipped wave, not an offset
        inside = min(up, down) >= DC_INSIDE_REL * max(up, down)
        if run >= max(int(min_ms * sr / 1000), 2) and inside and np.isfinite(seq[:run]).any():
            dc = float(np.nanmean(seq[:run]))
            break
    else:
        dc = _steady_offset(np.where(finite, y, 0.0), sr)
    return np.where(finite, y - dc, 0.0)


def _steady_offset(y: np.ndarray, sr: int) -> float:
    """Offset of a file with no silent stretch, or 0 when it cannot be told from the signal.

    The mean over whole cycles of the last 150 ms (see :func:`_tail_offset`) is the offset plus a
    small share of the level there (a decaying tone does not cancel exactly over a cycle). The same
    reading on the 150 ms before must agree within 20 %: an offset is the same in both, while the
    share of a decaying level is not.
    """
    n = int(OFFSET_TAIL_MS * sr / 1000)
    if len(y) < 2 * n:
        return 0.0
    late, early = _tail_offset(y, sr), _tail_offset(y[:-n], sr)
    if abs(late) > DC_FLAT_REL * (y.max() - y.min()) and abs(late - early) <= DC_AGREE_REL * abs(late):
        return late
    return 0.0


def frame_rms_db(x: np.ndarray, hop: int, win: int) -> np.ndarray:
    """RMS in dB of frames starting at ``k * hop`` (window ``win``); a NaN or inf sample counts as zero."""
    finite = np.nan_to_num(np.asarray(x, dtype=np.float64), nan=0.0, posinf=0.0, neginf=0.0)
    csum = np.concatenate([[0.0], np.cumsum(finite**2)])
    starts = np.arange(0, max(len(x) - 1, 1), hop)
    ends = np.minimum(starts + win, len(x))
    return power_db((csum[ends] - csum[starts]) / np.maximum(ends - starts, 1))


def find_onset(x: np.ndarray) -> int:
    """First sample whose magnitude exceeds 1 % of the absolute peak."""
    peak = np.abs(x).max() if len(x) else 0.0
    if peak <= 0:
        return 0
    return int(np.argmax(np.abs(x) >= ONSET_REL * peak))


def spectral_flux(
    x: np.ndarray,
    sr: int,
    start: int,
    hop: int,
    nfft: int,
    band: tuple[float, float],
    floor_db: float = 60.0,
    mel_bands: int = 0,
    smooth_frames: int = 1,
) -> np.ndarray:
    """Positive log-magnitude spectral flux, frames starting at ``start - nfft`` every ``hop``.

    Frame ``k`` is stamped at the end of its window minus half a window, i.e. its centre, and the
    returned array is aligned so index ``k`` is the frame centred at ``start + (k * hop) - nfft / 2``.
    Only bins inside ``band`` (Hz) count; magnitudes are floored at ``floor_db`` below the maximum.
    With ``mel_bands`` the flux is taken on mel-band energies, which averages out the beating of
    unresolved neighbouring harmonics; ``smooth_frames`` averages the log spectra over time first
    (removes fluctuations locked to the period of a low fundamental).
    """
    pad = np.concatenate([np.zeros(nfft), np.asarray(x, dtype=np.float64), np.zeros(nfft)])
    begin = start  # index in ``pad`` of the sample ``start - nfft``
    n = max(2, (len(pad) - begin - nfft) // hop + 1)
    idx = begin + np.arange(nfft)[None, :] + hop * np.arange(n)[:, None]
    idx = np.minimum(idx, len(pad) - 1)
    mag = np.abs(np.fft.rfft(pad[idx] * np.hanning(nfft), axis=1))
    if mel_bands:
        import librosa

        fb = librosa.filters.mel(sr=sr, n_fft=nfft, n_mels=mel_bands, fmin=band[0], fmax=band[1])
        mag = np.sqrt((mag**2) @ fb.T)
    else:
        freqs = np.fft.rfftfreq(nfft, 1 / sr)
        mag = mag[:, (freqs >= band[0]) & (freqs <= band[1])]
    logmag = 20 * np.log10(mag + 1e-12)
    logmag = np.maximum(logmag, logmag.max() - floor_db)
    if smooth_frames > 1:
        logmag = uniform_filter1d(logmag, size=smooth_frames, axis=0, mode="nearest")
    flux = np.zeros(n)
    flux[1:] = np.maximum(np.diff(logmag, axis=0), 0).mean(axis=1)
    return flux


def flux_times_ms(n: int, hop: int, nfft: int, sr: int) -> np.ndarray:
    """Centre time (ms after ``start``) of the frames returned by :func:`spectral_flux`."""
    return (np.arange(n) * hop - nfft / 2) * 1000.0 / sr


class Tok(NamedTuple):
    """Tok reading: ``ms`` is NaN unless ``status`` is ``measured``, ``capped`` or ``short``."""

    ms: float
    contrast_db: float
    step_db: float
    status: str
    region_ms: float
    split_ms: float  # the 12 dB rule of D-180 alone; the boundary search starts from it (D-277)


def _tok(x: np.ndarray, sr: int, onset: int) -> Tok:
    """Tok length from the high band (above 1 kHz) envelope, against the body's own high band (D-277).

    The 1 ms RMS of the high band (2 ms windows) peaks in the first 10 ms. The tok ends at the first
    frame 12 dB below that peak (the rule of D-180) when the next ``TOK_BODY_MS`` frames all stay
    below that level too: the click fell 12 dB and the body is quieter. Otherwise the 12 dB point
    was a dip of a body with a high band of its own (edges of a square or clipped body ripple from
    frame to frame) or was never reached, and the end is read against the body: at each candidate
    end ``i`` up to 30 ms the click level is the median of its last ``TOK_CLICK_FRAMES`` frames and
    the body level the loudest of the next ``TOK_BODY_MS`` (its ceiling, read right after the click,
    so a body that is brighter early on is not underestimated). The step is the largest
    click-minus-body difference over the candidates; the tok ends at the first frame after which
    ``TOK_HOLD_FRAMES`` frames all stay below the higher of the peak minus 12 dB and the body ceiling
    plus half the step (hysteresis: a dip inside a noisy click does not end it). Below a step of
    ``TOK_STEP_FLOOR_DB`` the click cannot be told from the body: ``ms`` is NaN and ``status`` is
    ``low_contrast``. A click that never falls back within 30 ms reads 30 ms (``capped``).
    ``region_ms`` is always finite: the end used to split the tok from the punch downstream.
    ``split_ms`` is the 12 dB rule alone, where the boundary search starts.
    ``step_db`` is the step, or for the 12 dB rule the peak minus the body ceiling after the end.
    ``contrast_db`` is the peak minus the median high band level between 30 and 60 ms (D-180).
    """
    sos = butter(4, TOK_HP_HZ, btype="high", fs=sr, output="sos")
    seg = x[onset : onset + int(0.07 * sr)]
    if len(seg) < int(0.012 * sr):
        return Tok(TOK_MAX_MS, float("nan"), float("nan"), "short", TOK_MAX_MS, TOK_MAX_MS)
    hp = sosfiltfilt(sos, seg)
    hop = int(sr / 1000)
    env = frame_rms_db(hp, hop, 2 * hop)
    t = np.arange(len(env)) + 1.0
    k = int(np.argmax(np.where(t <= 10.0, env, -np.inf)))
    late = (t >= 30) & (t <= 60)
    contrast = float(env[k] - np.median(env[late])) if late.any() else float("nan")
    drop = np.nonzero((env < env[k] - TOK_DROP_DB) & (t > t[k]))[0]
    split = float(np.clip(t[drop[0]] if len(drop) else TOK_MAX_MS, TOK_MIN_MS, TOK_MAX_MS))
    if len(drop) and t[drop[0]] <= TOK_MAX_MS:
        after = env[drop[0] : drop[0] + TOK_BODY_MS]
        if len(after) == TOK_BODY_MS and after.max() < env[k] - TOK_DROP_DB:
            # the 12 dB rule holds: the click fell 12 dB and the body stays below that for 10 ms
            return Tok(split, contrast, float(env[k] - after.max()), "measured", split, split)
    step, body = float("-inf"), float("nan")
    for i in range(k + 1, min(int(TOK_MAX_MS), len(env) - TOK_BODY_MS)):
        here = float(np.median(env[max(k, i - TOK_CLICK_FRAMES) : i]) - env[i : i + TOK_BODY_MS].max())
        if here > step:
            step, body = here, float(env[i : i + TOK_BODY_MS].max())
    if not np.isfinite(step):
        return Tok(TOK_MAX_MS, contrast, float("nan"), "short", TOK_MAX_MS, split)
    thr = max(float(env[k]) - TOK_DROP_DB, body + 0.5 * max(step, 0.0))
    below = env < thr
    end = TOK_MAX_MS
    for i in range(k + 1, len(env) - TOK_HOLD_FRAMES + 1):
        if below[i : i + TOK_HOLD_FRAMES].all():
            end = float(t[i])
            break
    end = float(np.clip(end, TOK_MIN_MS, TOK_MAX_MS))
    if step < TOK_STEP_FLOOR_DB:
        return Tok(float("nan"), contrast, step, "low_contrast", end, split)
    return Tok(end, contrast, step, "capped" if end >= TOK_MAX_MS else "measured", end, split)


def release_from_samples(x: np.ndarray, sr: int, onset: int, hold_end_ms: float, rel_end_ms: float) -> float:
    """Release time (ms) from 6 dB to 46 dB below the level at the end of the hold, read on samples.

    The level ``L`` is the largest absolute sample in the ``RELEASE_LOOKBACK_MS`` before the hold end
    of the frame envelope. The release ends at the last sample at or above ``L`` - 46 dB, at most
    ``RELEASE_LOOKAHEAD_MS`` after the frame envelope's release end, and starts at the last sample
    before that at or above ``L`` - 6 dB. A cut inside a cycle of the tail is resolved to the part of a
    half cycle where the waveform is below half its peak. NaN when the stretch is empty or silent.
    """
    ms = sr / 1000.0
    lo = onset + round(float(hold_end_ms - RELEASE_LOOKBACK_MS) * ms)
    mid = onset + round(float(hold_end_ms) * ms)
    hi = onset + round(float(rel_end_ms + RELEASE_LOOKAHEAD_MS) * ms)
    lo, mid, hi = max(lo, 0), min(max(mid, 0), len(x)), min(hi, len(x))
    if mid - lo < 2 or hi - mid < 2:
        return float("nan")
    a = np.abs(x[lo:hi])
    level = float(a[: mid - lo].max())
    if level <= 0.0:
        return float("nan")
    loud = np.nonzero(a >= level * 10 ** (-(HOLD_DROP_DB + RELEASE_DROP_DB) / 20))[0]
    end = int(loud[-1]) + 1
    start = np.nonzero(a[:end] >= level * 10 ** (-HOLD_DROP_DB / 20))[0]
    return float(max(end - int(start[-1]), 1) / ms)


def _kneedle(t: np.ndarray, y: np.ndarray) -> float:
    """Kneedle: point of a decaying curve furthest below the chord between its ends."""
    if len(t) < 3:
        return float(t[-1]) if len(t) else 0.0
    chord = y[0] + (y[-1] - y[0]) * (t - t[0]) / max(t[-1] - t[0], 1e-9)
    return float(t[int(np.argmax(chord - y))])


def _broken_stick(t: np.ndarray, y: np.ndarray) -> tuple[float, float]:
    """Break of the best two-line fit of a dB curve and its clarity: ``(time, dB)``.

    The break that minimises the squared error of two connected straight lines lands on the
    corner of a two-slope envelope to within the sampling step. The clarity is the drop in RMS fit
    error against a single line (near zero for a plain exponential decay, which has no knee). It
    is zero when the decay does not slow down at the break, because a decay that speeds up is a
    gate release, not a punch/tail boundary.
    """
    if len(t) < 6:
        return float(t[-1]) if len(t) else 0.0, 0.0
    t0 = t - t[0]
    line = np.polyfit(t0, y, 1)
    rms_line = float(np.sqrt(np.mean((y - np.polyval(line, t0)) ** 2)))
    best, best_k, best_c = np.inf, len(t) // 2, 0.0
    for k in range(2, len(t) - 2):
        basis = np.column_stack([np.ones_like(t0), t0, np.maximum(t0 - t0[k], 0.0)])
        coef, *_ = np.linalg.lstsq(basis, y, rcond=None)
        sse = float(np.sum((y - basis @ coef) ** 2))
        if sse < best:
            best, best_k, best_c = sse, k, float(coef[2])
    clarity = rms_line - float(np.sqrt(best / len(t)))
    return float(t[best_k]), (clarity if best_c > 0 else 0.0)


def drop_envelope(x: np.ndarray, sr: int, onset: int) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Envelope for :func:`level_drop`: Hann-weighted power in dB every 1 ms after the onset.

    The 10 ms rectangular window of the knee envelope ripples by about 0.7 dB RMS on a 45 Hz tone
    (it is shorter than a cycle), which hides drops below 3 dB. A 25 ms Hann window leaves less
    than 0.1 dB of ripple from 40 Hz up.

    Parameters
    ----------
    x : np.ndarray
        Mono signal (finite samples).
    sr : int
        Sample rate in Hz.
    onset : int
        Onset sample.

    Returns
    -------
    tuple[np.ndarray, np.ndarray, np.ndarray]
        Frame centre times (ms after the onset), level in dB and ``share``: the part of the window
        weight that lies after a break placed ``r`` frames before the frame centre, for
        ``r = -(h - 1) .. (h - 1)`` with ``h`` the half window in frames. All empty when the signal
        is shorter than the window.
    """
    ms = sr / 1000.0
    hop, n = int(ms), int(KNEE_STEP_WIN_MS * ms)
    seg = np.asarray(x[onset : onset + int((BOUNDARY_MAX_MS + KNEE_STEP_WIN_MS) * ms)], dtype=np.float64)
    if len(seg) < n or n < 4:
        return np.zeros(0), np.zeros(0), np.zeros(0)
    window = np.hanning(n + 2)[1:-1]
    window /= window.sum()
    power = np.maximum(fftconvolve(seg**2, window, mode="valid")[::hop], 0.0)
    t = (np.arange(len(power)) * hop + n / 2) / ms
    half = int(np.ceil(n / (2 * hop)))
    r = np.arange(-(half - 1), half)
    cum = np.concatenate([[0.0], np.cumsum(window)])
    share = 1.0 - cum[np.clip(n // 2 - r * hop, 0, n)]
    return t, power_db(power), share


def level_drop(
    t: np.ndarray, y: np.ndarray, share: np.ndarray, latest_ms: float
) -> tuple[float, float, float]:
    """Level drop of a dB envelope: ``(time_ms, drop_db, residual_rms_db)``.

    The model is a gated punch layer: one straight line in dB before the break ``T``, another one
    after it, and no continuity between them. Both lines are fitted on the frames whose window
    lies wholly on one side; a frame that straddles the break is predicted, with no free
    parameter, as the mix of the two powers in the proportion ``share`` of its window weight on
    each side. That is exact for a level step of any size, where a ramp in dB lands late on a
    large step. The break with the smallest squared error wins. An envelope with a corner and no
    drop (two slopes, a hold and a release) reads a drop near 0.

    Parameters
    ----------
    t : np.ndarray
        Frame centre times in ms (ascending, evenly spaced).
    y : np.ndarray
        Envelope in dB at those times.
    share : np.ndarray
        Window weight after a break, from :func:`drop_envelope`.
    latest_ms : float
        Latest break tried: the last drop of an envelope is its gate release, not a boundary.

    Returns
    -------
    tuple[float, float, float]
        Break time, drop in dB at the break (positive when the level falls) and RMS error of the
        model in dB over all frames. The drop is 0 when no break leaves 8 frames on each side.
    """
    half = (len(share) + 1) // 2
    k = np.arange(half + KNEE_STEP_MIN_FRAMES - 1, len(t) - half - KNEE_STEP_MIN_FRAMES + 1)
    k = k[t[k] <= latest_ms] if len(k) else k
    if len(k) == 0:
        return (float(t[-1]) if len(t) else 0.0), 0.0, 0.0
    u = t - t[0]
    sums = [np.concatenate([[0.0], np.cumsum(v)]) for v in (np.ones_like(u), u, y, u * u, u * y, y * y)]

    def line(lo: np.ndarray, hi: np.ndarray) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
        """Least-squares line through frames ``lo`` to ``hi - 1``: intercept, slope, squared error."""
        m, su, sy, suu, suy, syy = (c[hi] - c[lo] for c in sums)
        slope = (m * suy - su * sy) / (m * suu - su * su)
        icpt = (sy - slope * su) / m
        return icpt, slope, np.maximum(syy - icpt * sy - slope * suy, 0.0)

    a1, b1, e1 = line(np.zeros_like(k), k - half + 1)
    a2, b2, e2 = line(k + half, np.full_like(k, len(t)))
    idx = k[:, None] + np.arange(-(half - 1), half)[None, :]
    before = 10.0 ** ((a1[:, None] + b1[:, None] * u[idx]) / 10.0)
    after = 10.0 ** ((a2[:, None] + b2[:, None] * u[idx]) / 10.0)
    mixed = power_db((1.0 - share) * before + share * after)
    sse = e1 + e2 + np.sum((y[idx] - mixed) ** 2, axis=1)
    i = int(np.argmin(sse))
    drop = (a1[i] + b1[i] * u[k[i]]) - (a2[i] + b2[i] * u[k[i]])
    return float(t[k[i]]), float(drop), float(np.sqrt(sse[i] / len(t)))


def is_clear_drop(drop_db: float, residual_rms_db: float) -> bool:
    """Whether a :func:`level_drop` is a real drop: at least 0.5 dB and 4 times the fit error."""
    return bool(drop_db >= max(KNEE_STEP_DB, KNEE_STEP_RATIO * residual_rms_db))


def _zero_crossings(y: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    """Times (ms, linear interpolation) and directions (+1 rising, -1 falling) of the sign changes."""
    neg = np.signbit(y)
    idx = np.nonzero(neg[1:] != neg[:-1])[0]
    step = y[idx + 1] - y[idx]
    frac = np.where(step != 0, -y[idx] / np.where(step == 0, 1.0, step), 0.5)
    return (idx + frac) * 1000.0 / sr, np.where(step > 0, 1.0, -1.0)


def _pattern_columns(direction: np.ndarray, period: int) -> list[np.ndarray]:
    """Offset columns of a crossing pattern that repeats every ``period`` crossings.

    A constant and the rising/falling sign span the offsets of a pattern of period 2 (crossings
    alternate in direction); each further index ``j`` of a longer period adds the indicator of
    ``k mod period == j``.
    """
    k = np.arange(len(direction))
    return [np.ones_like(direction), direction] + [
        (k % period == j).astype(np.float64) for j in range(2, period)
    ]


def _phase_kink_sse(
    t: np.ndarray, direction: np.ndarray, grid: np.ndarray, order: int, scale_ms: float, period: int = 2
) -> tuple[np.ndarray, float]:
    """Squared phase error of the "sweep until T, steady after" model for each ``T`` in ``grid``.

    Successive zero crossings of a sine are half a cycle apart, so crossing ``k`` has phase
    ``k * pi`` whatever its level. A steady tone is a straight line in time; a sweep that ends at
    ``T`` adds a smooth term in ``h = max(T - t, 0)`` that starts with ``h ** 2`` (the frequency is
    continuous, its slope is not). A body of fixed shape crosses zero at the same points of every
    cycle, so its crossings are a pattern that repeats every ``period`` crossings (2 for a body
    with two crossings per cycle, 4 when a louder second harmonic adds two more): one offset per
    position in the pattern absorbs the uneven spacing (see :func:`_pattern_columns`). Returns the
    error per candidate and the error of the straight line alone.
    """
    phase = np.pi * np.arange(len(t))
    base = np.column_stack([t / scale_ms, *_pattern_columns(direction, period)])
    coef, *_ = np.linalg.lstsq(base, phase, rcond=None)
    sse_line = float(np.sum((phase - base @ coef) ** 2))
    sse = np.empty(len(grid))
    for i, cand in enumerate(grid):
        h = np.maximum(cand - t, 0.0) / scale_ms
        basis = np.column_stack([base] + [h**p for p in range(2, 2 + order)])
        coef, *_ = np.linalg.lstsq(basis, phase, rcond=None)
        sse[i] = float(np.sum((phase - basis @ coef) ** 2))
    return sse, sse_line


class SweepEnd(NamedTuple):
    """Result of :func:`sweep_end`."""

    time_ms: float
    clarity_rad: float
    fit_rms_rad: float
    clear: bool
    width_ms: float = float("nan")
    settle_ms: float = float("nan")


def sweep_end(x: np.ndarray, sr: int, onset: int, t_lo_ms: float, t_hi_ms: float) -> SweepEnd:
    """End of the pitch sweep from the phase of the zero crossings.

    The phase of the zero crossings of the body is fitted with "smooth sweep until ``T``, steady
    tone after ``T``" (see :func:`_phase_kink_sse`): a coarse scan over the whole range, then a
    fine scan on the crossings from 60 ms before to 120 ms after the coarse answer. The answer
    only counts when a kink explains the phase clearly better than a smooth curve with as many
    terms (see :func:`_is_clear`) and when the minimum of the fine scan is sharp (every break that
    fits within 3 sigma lies within 5 ms of the answer, see :func:`_fit_sweep_end`): a steady
    tone, a sweep that is still running at the end of the range and a noisy track are all reported
    as not clear.

    The crossings do not depend on the level, so a level step, a faint envelope knee or none at
    all leave the answer where it is. The raw signal is tried first, because it has the most exact
    crossings. A raw track that is clean (fitted to within 0.01 rad near the answer and over the
    whole range) settles the question either way. Otherwise the scan is repeated on the body
    centred on the level its tail oscillates about (an offset that :func:`sanitise` could not
    measure moves the crossings of a quiet tail, see :func:`_tail_offset`), then on the limited
    track: the body hard-limited to its sign and only then low-passed at 300 Hz with zero phase
    (see :func:`hard_limit`). Noise, harmonics and the ringing of a resampler at a level step add
    crossings to the raw signal; a filter applied to the raw signal would remove them but smear a
    loud punch across a level step and move the next crossing by milliseconds, while the limiter
    has thrown the level away before the filter sees it. The limited track is used up to where a
    tone still holds the limiter (see :func:`capture_end_ms`): after that the crossings are those
    of the noise floor. It needs a kink three times as large, because the ringing of the filter
    after the onset bends the phase of a steady tone by up to 0.015 rad.

    Each view is read as a crossing pattern of 2 per cycle first, then of 4 and 6 (a louder second
    or third harmonic, see :func:`_phase_kink_sse`), the longer ones only on crossings that do not
    already repeat every 2. When no answer is clear, ``settle_ms`` carries the time the track
    settles within one semitone of its end (see :func:`settle_time`), from the shortest pattern
    and first view that hold.

    Parameters
    ----------
    x : np.ndarray
        Mono signal (finite samples).
    sr : int
        Sample rate in Hz.
    onset : int
        Onset sample.
    t_lo_ms, t_hi_ms : float
        Range searched, in ms after the onset.

    Returns
    -------
    SweepEnd
        ``time_ms``: the sweep end; ``clarity_rad``: the RMS phase error that the kink removes
        against a smooth curve with the same number of terms (0 for a steady tone, 0 or less for a
        sweep that is still running at the end of the range); ``fit_rms_rad``: the RMS error left;
        ``width_ms``: how far from the answer a break can lie and still fit within 3 sigma;
        ``clear``: whether the answer counts; ``settle_ms``: see above (NaN when clear). The time
        is NaN (clarity 0, not clear) when there are too few crossings.
    """
    best = SweepEnd(float("nan"), 0.0, float("nan"), False)
    seg = np.asarray(x[onset : onset + int((t_hi_ms + 30.0) * sr / 1000)], dtype=np.float64)
    if len(seg) < int(0.05 * sr) or not np.any(seg):
        return best
    best_period, settle = SWEEP_PERIODS[0], float("nan")
    for period in SWEEP_PERIODS:
        for body, min_clarity, t_end_ms in _sweep_views(seg, sr, t_lo_ms, t_hi_ms, period):
            t, direction = _zero_crossings(body, sr)
            keep = (t >= t_lo_ms) & (t <= t_end_ms)
            if keep.sum() > t_end_ms - t_lo_ms:
                continue  # more than 500 crossings per second on average: not the track of a kick body
            tk, dk = t[keep], direction[keep]
            if period > 2 and pattern_holds(tk, dk, 2):
                continue  # these crossings already repeat every 2: a longer pattern adds only terms
            when, clarity, fit_rms, track_rms, width = _fit_sweep_end(tk, dk, period)
            clear = _is_clear(when, clarity, fit_rms, min_clarity) and width <= SWEEP_MAX_WIDTH_MS
            # a stray pair of crossings shifts a longer pattern by half its length (a pattern of 2
            # stays aligned), and the sweep terms near the answer can absorb that: the whole track
            # must fit
            clear = clear and (period == 2 or track_rms <= SWEEP_FIT_RAD)
            # clean near the answer and over the whole range: a glitch elsewhere (a pair of crossings
            # added by noise or by the ringing of a resampler) sends the coarse scan to the wrong place
            clean = np.isfinite(when) and max(fit_rms, track_rms) <= SWEEP_CLEAR_RAD
            if not clear and not np.isfinite(settle):
                settle = settle_time(tk, dk, period)  # the shortest pattern and first view that hold
            found = SweepEnd(when, clarity, fit_rms, clear, width)
            if found.clear:
                return found
            if body is seg and clean:
                return found._replace(settle_ms=settle)
            # a longer pattern has more offsets and always fits a little better: it must halve the error
            gain = 1.0 if period == best_period else SWEEP_PERIOD_GAIN
            if np.isfinite(when) and (not np.isfinite(best.time_ms) or fit_rms < gain * best.fit_rms_rad):
                best, best_period = found, period
    return best._replace(settle_ms=settle)


def _end_pattern_rms(t: np.ndarray, direction: np.ndarray, period: int) -> float:
    """RMS phase error of a slowly gliding tone with a crossing pattern of ``period`` on ``t``.

    Fitted on the crossings of the last 120 ms: offset per pattern position, slope and curvature.
    A body whose pattern is longer than ``period`` leaves a large error (0.36 rad for a second
    harmonic 6 dB above the fundamental read with a pattern of 2), the right one about none.
    """
    if len(t) == 0:
        return float("inf")
    end = t >= t[-1] - 2.0 * SETTLE_END_MS
    if end.sum() < 2 * period + 4:
        return float("inf")
    te = t[end] - t[end].mean()
    basis = np.column_stack([te, te**2, *_pattern_columns(direction[end], period)])
    phase = np.pi * np.arange(int(end.sum()))
    coef, *_ = np.linalg.lstsq(basis, phase, rcond=None)
    return float(np.sqrt(np.mean((phase - basis @ coef) ** 2)))


def pattern_holds(t: np.ndarray, direction: np.ndarray, period: int) -> bool:
    """Whether the crossings at the end of a track repeat every ``period`` (D-274).

    A wrong pattern leaves a phase error of 0.2 to 0.4 rad that a pattern twice as long removes
    (0.36 rad to none for a second harmonic 6 dB above the fundamental read with a pattern of 2).
    Noise jitters the crossings of a quiet tail by a few hundredths of a radian, and a longer
    pattern does not remove that. So a pattern holds when its error is at most 0.03 rad, or at most
    0.1 rad and not halved by the pattern of twice its length.
    """
    rms = _end_pattern_rms(t, direction, period)
    if rms <= SETTLE_PATTERN_RAD:
        return True
    return bool(rms <= SWEEP_FIT_RAD and rms < _end_pattern_rms(t, direction, 2 * period) / SWEEP_PERIOD_GAIN)


def settle_time(t: np.ndarray, direction: np.ndarray, period: int) -> float:
    """Time at which a falling crossing track settles within one semitone of its end.

    A body of fixed shape repeats its crossing pattern every ``period`` crossings, so the time one
    pattern takes is a whole number of cycles whatever the shape, and its ratio to the same span at
    the end of the track is the ratio of the frequencies. The end frequency is the median over the
    last 60 ms; the spans are median-filtered over three patterns. The settle time is where the
    frequency last comes down through one semitone above the end (interpolated between pattern
    centres), as ``pitch_settle_ms`` defines it for the pitch track. This is the boundary of a
    sweep that ends without a kink (an exponential fall), which :func:`sweep_end` cannot place; it
    needs no level and so does not move with a tremolo.

    The track is only used when ``period`` is its pattern (see :func:`pattern_holds`) and when it
    has no stray crossing: a pair of crossings added by noise cuts the spans
    that contain it by a fraction of a cycle, while a sweep changes them smoothly, so no span may
    differ from the running median of its neighbours by more than 10 percent.

    Parameters
    ----------
    t : np.ndarray
        Crossing times in ms (ascending).
    direction : np.ndarray
        Their directions (+1 rising, -1 falling).
    period : int
        Crossings per repeat of the pattern.

    Returns
    -------
    float
        Settle time in ms, or NaN when the track is not clean, falls by less than two semitones,
        does not start above that, or has not settled 60 ms before its end.
    """
    if len(t) < 3 * period + 3 or not pattern_holds(t, direction, period):
        return float("nan")
    raw = t[period:] - t[:-period]
    mid = 0.5 * (t[period:] + t[:-period])
    if not np.all(raw > 0):
        return float("nan")
    span = median_filter(raw, size=3 * period, mode="nearest")
    if np.abs(np.log(raw / span)).max() > SETTLE_STRAY_REL:
        return float("nan")
    end = mid >= mid[-1] - SETTLE_END_MS
    if end.sum() < 3:
        return float("nan")
    semis = 12.0 * np.log2(np.median(span[end]) / span)
    if semis[0] < SETTLE_MIN_DROP:
        return float("nan")
    above = np.nonzero(semis > SETTLE_SEMITONES)[0]
    i = int(above[-1])
    if i + 1 >= len(mid) or mid[i + 1] > mid[-1] - SETTLE_END_MS:
        return float("nan")
    frac = (semis[i] - SETTLE_SEMITONES) / (semis[i] - semis[i + 1])
    return float(mid[i] + frac * (mid[i + 1] - mid[i]))


def _tail_offset(seg: np.ndarray, sr: int) -> float:
    """Level about which the end of ``seg`` oscillates: its mean over whole cycles.

    A body ``a(t) * w(phase) + c`` crosses the level ``c`` at the same phases whatever ``a(t)``
    does, and crosses any other level at phases that move when the level changes. ``c`` is read
    where the body is quietest, at the end: cycles are delimited by the rising crossings of the
    mid-range level of the last 150 ms, and the mean over whole cycles of a tone is its offset.
    """
    tail = seg[-int(OFFSET_TAIL_MS * sr / 1000) :]
    if len(tail) < 3:
        return 0.0
    above = tail > 0.5 * (tail.max() + tail.min())
    rising = np.nonzero(above[1:] & ~above[:-1])[0] + 1
    if len(rising) < 3:
        return 0.0
    return float(tail[rising[0] : rising[-1]].mean())


def hard_limit(y: np.ndarray) -> np.ndarray:
    """Hard-limited copy of ``y``: +1 or -1 by sign, 0 on digital silence.

    The limiter throws the level away and keeps the zero crossings, so nothing downstream of it
    can leak a loud stretch into a quiet one. Each sign change is area-sampled (the sample whose
    cell contains the interpolated crossing gets the mean of the two signs over that cell), which
    keeps the crossing time to a fraction of a sample once the output is low-passed. A run of two
    or more samples that are exactly zero is silence and stays 0.

    Parameters
    ----------
    y : np.ndarray
        Signal (finite samples).

    Returns
    -------
    np.ndarray
        Float64 array of the same length with values in [-1, 1].
    """
    y = np.asarray(y, dtype=np.float64)
    neg = np.signbit(y)
    out = np.where(neg, -1.0, 1.0)
    idx = np.nonzero(neg[1:] != neg[:-1])[0]
    if len(idx):
        step = y[idx + 1] - y[idx]
        frac = np.where(step != 0, -y[idx] / np.where(step == 0, 1.0, step), 0.5)
        before = np.where(neg[idx], -1.0, 1.0)
        np.add.at(out, np.where(frac < 0.5, idx, idx + 1), before * (2.0 * frac - 1.0))
    zero = y == 0.0
    if zero.any():
        out[zero & (np.concatenate([[False], zero[:-1]]) | np.concatenate([zero[1:], [False]]))] = 0.0
    return out


def limited_track(y: np.ndarray, sr: int, cutoff_hz: float = SWEEP_BAND_HZ[1]) -> np.ndarray:
    """``y`` hard-limited (see :func:`hard_limit`), then low-passed at 300 Hz with zero phase.

    The limited signal is padded with silence, not with a mirror image of itself, so the filter
    starts and ends at rest and the track carries no edge transient.

    Parameters
    ----------
    y : np.ndarray
        Body of the kick (finite samples).
    sr : int
        Sample rate in Hz.
    cutoff_hz : float
        Low-pass corner. A body with four crossings per cycle needs its second harmonic, so
        :func:`sweep_end` raises the corner with the length of the crossing pattern.

    Returns
    -------
    np.ndarray
        Track of the same length: about full scale where a tone holds the limiter, about a tenth
        of it on noise.
    """
    if len(y) == 0:
        return np.zeros(0)
    pad = int(SWEEP_CAPTURE_WIN_MS * sr / 1000)
    low = butter(4, min(cutoff_hz, 0.45 * sr), btype="low", fs=sr, output="sos")
    return sosfiltfilt(low, np.pad(hard_limit(y), pad), padtype=None)[pad:-pad]


def capture_end_ms(track: np.ndarray, sr: int, t_lo_ms: float, t_hi_ms: float) -> float:
    """Time until which a :func:`limited_track` is held by a tone.

    A limiter that is captured by a tone puts out a wave of nearly full scale; fed with noise it
    puts out noise, of which the low-pass keeps about a tenth. The spread (standard deviation over
    a 50 ms window) of the track therefore tells where the tone sinks into the noise floor, with
    no reference to the level of either. The crossings after the last held stretch are noise.

    Parameters
    ----------
    track : np.ndarray
        Output of :func:`limited_track`, starting at the onset.
    sr : int
        Sample rate in Hz.
    t_lo_ms, t_hi_ms : float
        Range searched for the sweep end, in ms after the onset.

    Returns
    -------
    float
        End of the last stretch with a spread of at least 0.7, clipped to the range (``t_lo_ms``
        when the limiter is never held).
    """
    win = max(int(SWEEP_CAPTURE_WIN_MS * sr / 1000), 2)
    mean = uniform_filter1d(track, size=win, mode="constant")
    spread = np.sqrt(np.maximum(uniform_filter1d(track**2, size=win, mode="constant") - mean**2, 0.0))
    held = np.nonzero(spread >= SWEEP_CAPTURE_MIN)[0]
    if len(held) == 0:
        return t_lo_ms
    return float(np.clip((int(held[-1]) + 1) * 1000.0 / sr, t_lo_ms, t_hi_ms))


def _sweep_views(
    seg: np.ndarray, sr: int, t_lo_ms: float, t_hi_ms: float, period: int = 2
) -> Iterator[tuple[np.ndarray, float, float]]:
    """Versions of the body tried in turn by :func:`sweep_end`: ``(body, clarity needed, range end)``.

    The raw body; the body centred on :func:`_tail_offset` when that offset is not negligible;
    the :func:`limited_track` of the (centred) body, over the range in which a tone holds the
    limiter (see :func:`capture_end_ms`), low-passed at 300 Hz times half the pattern length.
    """
    yield seg, SWEEP_CLEAR_RAD, t_hi_ms
    offset = _tail_offset(seg, sr)
    centred = seg
    if abs(offset) > DC_FLAT_REL * np.abs(seg).max():
        centred = seg - offset
        yield centred, SWEEP_CLEAR_RAD, t_hi_ms
    track = limited_track(centred, sr, SWEEP_BAND_HZ[1] * period / 2)
    yield track, SWEEP_CLEAR_FILTERED_RAD, capture_end_ms(track, sr, t_lo_ms, t_hi_ms)


def _is_clear(time_ms: float, clarity_rad: float, fit_rms_rad: float, min_clarity_rad: float) -> bool:
    """Whether a fitted sweep end is a real kink in a clean phase track.

    The track must be clean (RMS error of the kink model at most 0.1 rad) and the kink must remove
    at least ``min_clarity_rad`` of RMS error against the smooth curve, and at least five times
    the error it leaves.
    """
    if not np.isfinite(time_ms) or fit_rms_rad > SWEEP_FIT_RAD:
        return False
    return bool(clarity_rad >= max(min_clarity_rad, SWEEP_CLEAR_RATIO * fit_rms_rad))


def _fit_sweep_end(
    t: np.ndarray, direction: np.ndarray, period: int = 2
) -> tuple[float, float, float, float, float]:
    """Coarse then fine scan of the kink model.

    Returns ``(time_ms, clarity_rad, fit_rms_rad, track_rms_rad, width_ms)``. ``fit_rms_rad`` is
    the error of the fine model on the crossings around the answer, ``track_rms_rad`` the error of
    the coarse model on all of them. ``width_ms`` says how sharp the minimum of the fine scan is:
    the distance from the answer to the furthest break whose squared error is within the 3 sigma
    band of the smallest one (``1 + 9 / degrees of freedom`` times it). With phase noise the
    flexible sweep model fits a break one cycle late nearly as well, and the width is then about
    a cycle; a clean kink has a width under a millisecond. A stray crossing far from the sweep end
    can send the coarse scan tens of milliseconds away, so a fine answer within 5 ms of an edge of
    its scan is scanned again around itself (up to three scans); a minimum still on the first or
    last break has an infinite width: the true minimum lies outside. ``period`` is the length of the
    crossing pattern (see :func:`_phase_kink_sse`).
    """
    none = (float("nan"), 0.0, float("nan"), float("nan"), float("inf"))
    if len(t) < SWEEP_MIN_CROSSINGS:
        return none
    grid = np.arange(t[3], t[-4], SWEEP_COARSE_STEP_MS)
    if len(grid) == 0:
        return none
    sse, _ = _phase_kink_sse(t, direction, grid, SWEEP_COARSE_ORDER, 100.0, period)
    coarse = float(grid[int(np.argmin(sse))])
    track_rms = float(np.sqrt(sse.min() / len(t)))
    centre = coarse
    for _ in range(SWEEP_FINE_RECENTRE):
        local = (t >= centre - SWEEP_FINE_PRE_MS) & (t <= centre + SWEEP_FINE_POST_MS)
        tl, dl = t[local], direction[local]
        if len(tl) < SWEEP_MIN_CROSSINGS:
            return none
        fine = np.arange(
            max(centre - SWEEP_FINE_SPAN_MS, tl[2]), min(centre + SWEEP_FINE_SPAN_MS, tl[-3]), 0.5
        )
        if len(fine) == 0:
            return none
        sse, _ = _phase_kink_sse(tl, dl, fine, SWEEP_FINE_ORDER, 50.0, period)
        k = int(np.argmin(sse))
        near_edge = min(fine[k] - fine[0], fine[-1] - fine[k]) < SWEEP_MAX_WIDTH_MS
        if not near_edge or abs(fine[k] - centre) < 0.5:
            break
        centre = float(fine[k])  # the coarse scan was misled: scan again around the fine answer (D-274)
    fit_rms = float(np.sqrt(sse[k] / len(tl)))
    # pattern offsets, slope, sweep terms and the break
    dof = max(len(tl) - (2 + period + SWEEP_FINE_ORDER), 1)
    width = float(np.abs(fine[sse <= sse[k] * (1.0 + SWEEP_BAND_F / dof)] - fine[k]).max())
    if k in (0, len(fine) - 1):
        width = float("inf")  # the minimum lies beyond the fine scan: the coarse scan was misled (D-272)
    # the same number of terms without a kink: a sweep that is still running, or a steady tone
    u = (tl - tl.mean()) / 50.0
    smooth = np.column_stack(
        [u, *_pattern_columns(dl, period)] + [u**p for p in range(2, 2 + SWEEP_FINE_ORDER)]
    )
    phase = np.pi * np.arange(len(tl))
    coef, *_ = np.linalg.lstsq(smooth, phase, rcond=None)
    smooth_rms = float(np.sqrt(np.mean((phase - smooth @ coef) ** 2)))
    return float(fine[k]), smooth_rms - fit_rms, fit_rms, track_rms, width


def segment(x: np.ndarray, sr: int) -> Segments:
    """Segment a mono kick.

    The attack is the time until the high-band flux falls below 20 % of its peak; the tok length
    comes from the high-band envelope (see :func:`_tok`). The punch/tail boundary is the end of
    the pitch sweep when the phase track shows a clear one (see :func:`sweep_end`): the punch is
    the part that sweeps, and the phase is the only cue that does not depend on the level. Without
    a clear sweep end it is the envelope corner when it has a clear one: a level drop of at least
    0.5 dB (the end of a gated punch layer, see :func:`level_drop`) or else a decay that slows down
    (broken-stick fit on a 1 ms grid, see :func:`_broken_stick`), within the first 60 % of the
    analysed range. Without either, a sweep that falls without a kink ends where its crossing track
    settles within one semitone (see :func:`settle_time`; a fitted break up to 1.1 times that time
    is taken instead). Without any of these it averages the flux criterion (smoothed flux stays
    below 15 % of its maximum) and the Kneedle knee, or takes the earlier of the two when they are
    more than 40 ms apart.

    The gate is measured on the tail: hold time (within 6 dB of the tail maximum), release (from
    there down 40 dB or to the end) and the linearity of the dB decay. Non-finite samples and a
    constant offset are removed first (see :func:`sanitise`); sample indices are unchanged.
    """
    x = sanitise(x, sr)
    onset = find_onset(x)
    ms = sr / 1000.0
    env_hop = int(5 * ms)
    env = frame_rms_db(x, env_hop, 2 * env_hop)
    env_t = np.arange(len(env)) * 5.0 + 5.0 - onset / ms  # window centre relative to the onset
    peak_db = float(env.max())
    above = np.nonzero(env > peak_db + USEFUL_REL_DB)[0]
    useful_ms = float(max(env_t[above[-1]], 1.0)) if len(above) else 1.0
    truncated = bool(len(x) and env[-1] > peak_db - 40.0)

    hop1 = int(ms)
    flux = spectral_flux(x, sr, onset, hop1, TOK_FFT, TOK_BAND)
    flux_t = flux_times_ms(len(flux), hop1, TOK_FFT, sr)
    early = (flux_t >= -TOK_FFT / ms) & (flux_t <= 10.0)
    fpk = int(np.argmax(np.where(early, flux, -1)))
    below = np.nonzero((flux < TOK_FLUX_REL * flux[fpk]) & (np.arange(len(flux)) > fpk) & (flux_t > 0))[0]
    attack_ms = float(np.clip(flux_t[below[0]] if len(below) else TOK_MAX_MS, TOK_MIN_MS, TOK_MAX_MS))
    tok = _tok(x, sr, onset)
    # the boundary search starts after the tok of the 12 dB rule, as before D-277: the boundary
    # grid was accepted with it, and on real kicks the adaptive end moved 51 of 198 boundaries
    tok_ms = tok.split_ms

    lim = min(BOUNDARY_MAX_MS, useful_ms)
    hop5 = int(5 * ms)
    bflux = uniform_filter1d(
        spectral_flux(
            x, sr, onset, hop5, BODY_FFT, BODY_BAND, mel_bands=BODY_MELS, smooth_frames=BODY_SMOOTH
        ),
        size=3,
    )
    bflux_t = flux_times_ms(len(bflux), hop5, BODY_FFT, sr)
    region = (bflux_t > tok_ms) & (bflux_t <= lim)
    if region.sum() > 2:
        ref = bflux[region].max()
        idx = np.nonzero(region)[0]
        loud = idx[bflux[idx] >= BOUNDARY_FLUX_REL * ref]
        b_flux = float(bflux_t[loud[-1]]) if len(loud) else tok_ms
    else:
        b_flux = tok_ms
    pk = int(np.argmax(env))
    knee_sel = (env_t >= env_t[pk]) & (env_t <= lim)
    b_knee = _kneedle(env_t[knee_sel], env[knee_sel]) if knee_sel.sum() > 2 else tok_ms
    knee_env = frame_rms_db(x[onset:], hop1, int(KNEE_WIN_MS * ms))  # 1 ms hop for a knee to about 1 ms
    knee_t = np.arange(len(knee_env)) * 1.0 + KNEE_WIN_MS / 2
    fine_sel = (knee_t >= env_t[pk]) & (knee_t <= lim)
    knee_clarity = 0.0
    if fine_sel.sum() > 6:
        fine_knee, knee_clarity = _broken_stick(knee_t[fine_sel], knee_env[fine_sel])
        if knee_clarity >= KNEE_CLEAR_DB and fine_knee <= KNEE_MAX_REL * lim:
            b_knee = fine_knee
        else:
            knee_clarity = 0.0
    step_t, step_env, share = drop_envelope(x, sr, onset)
    step_sel = (step_t >= max(KNEE_STEP_MIN_MS, tok_ms + KNEE_STEP_WIN_MS / 2)) & (step_t <= lim)
    drop_t, drop_db, drop_rms = level_drop(step_t[step_sel], step_env[step_sel], share, KNEE_MAX_REL * lim)
    knee_source = "knee"
    if is_clear_drop(drop_db, drop_rms):
        b_knee, knee_clarity = drop_t, max(knee_clarity, KNEE_CLEAR_DB)  # a drop is the sharper corner
        knee_source = "level_drop"
    sweep = sweep_end(x, sr, onset, tok_ms + SWEEP_MARGIN_MS, lim)
    if sweep.clear:
        combined, source = sweep.time_ms, "sweep_end"  # does not depend on the size of the level change
    elif knee_clarity >= KNEE_CLEAR_DB:
        # a clear envelope corner beats a flux that is blind to a low pitch sweep ending
        combined, source = b_knee, knee_source
    elif np.isfinite(sweep.settle_ms):
        # a sweep that is not clear: an exponential fall has no kink and its fitted break lands at
        # 1.2 times the settle time or later; a ramp whose kink noise has blurred ends just after
        # its settle time (a fall of D semitones linear in semitones: D / (D - 1) times it)
        near = sweep.settle_ms <= sweep.time_ms <= SETTLE_KINK_RATIO * sweep.settle_ms
        combined, source = (sweep.time_ms if near else sweep.settle_ms), "settle"
    elif abs(b_flux - b_knee) <= BOUNDARY_AGREE_MS:
        combined, source = 0.5 * (b_flux + b_knee), "flux_knee"
    else:
        combined, source = min(b_flux, b_knee), "flux_knee"
    boundary = float(np.clip(combined, tok_ms, max(tok_ms, useful_ms)))

    # the gate is read on the tail, and on at least the last GATE_MIN_TAIL_MS when the boundary
    # lands on the cut itself (a kick with no hold after its sweep, D-278)
    tail = (env_t >= min(boundary, useful_ms - GATE_MIN_TAIL_MS)) & (env_t <= useful_ms)
    hold_ms = release_ms = 0.0
    slope = 0.0
    r2 = float("nan")
    gate_type = "unknown"
    if tail.sum() >= 3:
        tt, te = env_t[tail], env[tail]
        tmax = te.max()
        imax = int(np.argmax(te))
        hold_idx = np.nonzero(te >= tmax - HOLD_DROP_DB)[0]
        hold_end = tt[hold_idx[-1]]
        hold_ms = float(hold_end)
        after = np.nonzero((tt > hold_end) & (te <= tmax - HOLD_DROP_DB - RELEASE_DROP_DB))[0]
        rel_end = tt[after[0]] if len(after) else tt[-1]
        drop = (tmax - HOLD_DROP_DB) - (te[after[0]] if len(after) else te[-1])
        release_ms = float(max(rel_end - hold_end, 5.0))
        slope = float(max(drop, 0.0) / release_ms)
        fine = release_from_samples(x, sr, onset, hold_end, rel_end)
        if np.isfinite(fine):
            release_ms = fine  # the 10 ms frames cap the slope near 1 dB/ms (D-278)
            slope = (RELEASE_DROP_DB) / release_ms
        if truncated:
            slope = max(slope, HARD_CUT_DB_PER_MS * 10)
        fit_t, fit_e = tt[imax:], te[imax:]
        if len(fit_t) >= 3:
            coef = np.polyfit(fit_t, fit_e, 1)
            resid = fit_e - np.polyval(coef, fit_t)
            var = np.var(fit_e)
            r2 = float(1 - np.var(resid) / var) if var > 1e-9 else 1.0
        tail_len = max(useful_ms - boundary, 1.0)
        if slope >= HARD_CUT_DB_PER_MS or truncated:
            gate_type = "hard_cut"
        elif r2 >= NATURAL_R2 and (hold_ms - boundary) / tail_len < NATURAL_HOLD_RATIO:
            gate_type = "natural_decay"
        else:
            gate_type = "gated_fade"
    return Segments(
        onset=onset,
        peak_db=peak_db,
        tok_ms=tok.ms,
        tok_contrast_db=tok.contrast_db,
        tok_step_db=tok.step_db,
        tok_status=tok.status,
        tok_region_ms=tok.region_ms,
        attack_ms=attack_ms,
        boundary_ms=boundary,
        boundary_flux_ms=b_flux,
        boundary_knee_ms=b_knee,
        boundary_source=source,
        useful_ms=useful_ms,
        hold_ms=hold_ms,
        release_ms=release_ms,
        release_slope_db_ms=slope,
        tail_decay_r2=r2,
        gate_type=gate_type,
        truncated=truncated,
    )
