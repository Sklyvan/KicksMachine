"""Segmentation: onset, tok length, punch/tail boundary, useful length and gate shape (BRIEF 5.2)."""

from __future__ import annotations

from dataclasses import asdict, dataclass

import numpy as np
from scipy.ndimage import uniform_filter1d
from scipy.signal import butter, sosfiltfilt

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
BOUNDARY_FLUX_REL = 0.15
BOUNDARY_MAX_MS = 500.0
BOUNDARY_AGREE_MS = 40.0
KNEE_CLEAR_DB = 1.5
KNEE_WIN_MS = 10.0
KNEE_MAX_REL = 0.6
HOLD_DROP_DB = 6.0
RELEASE_DROP_DB = 40.0
HARD_CUT_DB_PER_MS = 1.0
NATURAL_R2 = 0.9
NATURAL_HOLD_RATIO = 0.4


@dataclass
class Segments:
    """Segment boundaries in samples (absolute) and milliseconds (relative to the onset)."""

    onset: int
    peak_db: float
    tok_ms: float
    tok_contrast_db: float
    attack_ms: float
    boundary_ms: float
    boundary_flux_ms: float
    boundary_knee_ms: float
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


def frame_rms_db(x: np.ndarray, hop: int, win: int) -> np.ndarray:
    """RMS in dB of frames starting at ``k * hop`` (window ``win``)."""
    csum = np.concatenate([[0.0], np.cumsum(x.astype(np.float64) ** 2)])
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


def _tok(x: np.ndarray, sr: int, onset: int) -> tuple[float, float]:
    """Tok length and prominence from the high band (above 1 kHz) envelope.

    The tok ends when the 1 ms RMS of the high band falls 12 dB below its peak in the first 10 ms
    (30 ms when it never does: no distinct tok). The contrast is that peak minus the median high
    band level between 30 and 60 ms.
    """
    sos = butter(4, TOK_HP_HZ, btype="high", fs=sr, output="sos")
    seg = x[onset : onset + int(0.07 * sr)]
    if len(seg) < int(0.012 * sr):
        return TOK_MAX_MS, float("nan")
    hp = sosfiltfilt(sos, seg)
    hop = int(sr / 1000)
    env = frame_rms_db(hp, hop, 2 * hop)
    t = np.arange(len(env)) + 1.0
    first = t <= 10.0
    k = int(np.argmax(np.where(first, env, -np.inf)))
    drop = np.nonzero((env < env[k] - TOK_DROP_DB) & (t > t[k]))[0]
    tok = float(np.clip(t[drop[0]] if len(drop) else TOK_MAX_MS, TOK_MIN_MS, TOK_MAX_MS))
    late = (t >= 30) & (t <= 60)
    contrast = float(env[k] - np.median(env[late])) if late.any() else float("nan")
    return tok, contrast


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


def segment(x: np.ndarray, sr: int) -> Segments:
    """Segment a mono kick.

    The attack is the time until the high-band flux falls below 20 % of its peak; the tok length
    comes from the high-band envelope (see :func:`_tok`). The punch/tail boundary is the corner of
    the dB envelope when it has a clear one (broken-stick fit on a 1 ms grid, the decay slowing
    down within the first 60 % of the analysed range, see :func:`_broken_stick`). Without one it
    averages the flux criterion (smoothed flux stays below 15 % of its maximum) and the Kneedle
    knee, or takes the earlier of the two when they are more than 40 ms apart. The gate is measured
    on the tail: hold time (within 6 dB of the tail maximum), release (from there down 40 dB or to
    the end) and the linearity of the dB decay.
    """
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
    tok_ms, tok_contrast = _tok(x, sr, onset)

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
    if knee_clarity >= KNEE_CLEAR_DB:
        combined = b_knee  # a clear envelope corner beats a flux that is blind to a low pitch sweep ending
    elif abs(b_flux - b_knee) <= BOUNDARY_AGREE_MS:
        combined = 0.5 * (b_flux + b_knee)
    else:
        combined = min(b_flux, b_knee)
    boundary = float(np.clip(combined, tok_ms, max(tok_ms, useful_ms)))

    tail = (env_t >= boundary) & (env_t <= useful_ms)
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
        tok_ms=tok_ms,
        tok_contrast_db=tok_contrast,
        attack_ms=attack_ms,
        boundary_ms=boundary,
        boundary_flux_ms=b_flux,
        boundary_knee_ms=b_knee,
        useful_ms=useful_ms,
        hold_ms=hold_ms,
        release_ms=release_ms,
        release_slope_db_ms=slope,
        tail_decay_r2=r2,
        gate_type=gate_type,
        truncated=truncated,
    )
