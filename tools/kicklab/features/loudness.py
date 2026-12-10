"""Loudness (BS.1770 integrated, short-term and momentary LUFS), true peak and RMS envelope."""

from __future__ import annotations

import numpy as np
import pyloudnorm as pyln
from scipy.signal import resample_poly

DB_FLOOR = -150.0
SHORT_TERM_S = 3.0
MOMENTARY_S = 0.4
LOUDNESS_HOP_S = 0.1
TRUE_PEAK_OVERSAMPLE = 4
ENV_FINE_HOP_MS = 1.0
ENV_FINE_SPAN_MS = 50.0
ENV_COARSE_HOP_MS = 5.0


def db(x: np.ndarray | float, floor: float = DB_FLOOR) -> np.ndarray:
    """Amplitude to dB with a floor."""
    return np.maximum(20.0 * np.log10(np.maximum(np.abs(x), 1e-30)), floor)


def power_db(x: np.ndarray | float, floor: float = DB_FLOOR) -> np.ndarray:
    """Power to dB with a floor."""
    return np.maximum(10.0 * np.log10(np.maximum(x, 1e-30)), floor)


def k_weighted(data: np.ndarray, sr: int) -> np.ndarray:
    """Apply the BS.1770 K-weighting filters to ``(frames, channels)`` data."""
    meter = pyln.Meter(sr)
    out = np.array(data, dtype=np.float64, copy=True)
    for filt in meter._filters.values():  # pyloudnorm exposes the stage filters only here
        for ch in range(out.shape[1]):  # apply_filter works on 1-D signals (time axis)
            out[:, ch] = filt.apply_filter(out[:, ch])
    return out


def _window_loudness(kw: np.ndarray, sr: int, window_s: float) -> np.ndarray:
    """Loudness of every ``window_s`` window (hop 100 ms, zero padded at both ends)."""
    win = round(window_s * sr)
    hop = round(LOUDNESS_HOP_S * sr)
    power = (kw**2).sum(axis=1)  # channel weights are 1.0 for L, R and mono
    padded = np.concatenate([np.zeros(win - hop), power, np.zeros(win)])
    csum = np.concatenate([[0.0], np.cumsum(padded)])
    starts = np.arange(0, len(padded) - win + 1, hop)
    mean_sq = (csum[starts + win] - csum[starts]) / win
    return -0.691 + power_db(mean_sq)


def loudness_features(data: np.ndarray, sr: int) -> dict[str, float]:
    """Integrated, max short-term (3 s) and max momentary (400 ms) LUFS plus peaks.

    Parameters
    ----------
    data : numpy.ndarray
        ``(frames, channels)`` audio.
    sr : int
        Sample rate.

    The filters are designed for ``sr``, so 44.1, 48 and 96 kHz all read within 0.04 LU of a
    calibrated sine; the analysis path decodes and resamples to 48 kHz first. The 3 s short-term
    window is zero padded, so a file under 3 s reads ``10 log10(3 / duration)`` below its
    integrated level. Non-finite samples count as silence; silence and empty input give
    ``DB_FLOOR`` (-150) in every field.

    Returns
    -------
    dict
        ``lufs_integrated``, ``lufs_short_term_max``, ``lufs_momentary_max``,
        ``true_peak_dbtp``, ``sample_peak_dbfs`` and ``crest_db`` (true peak minus momentary max).
    """
    data = np.nan_to_num(np.asarray(data, dtype=np.float64), nan=0.0, posinf=0.0, neginf=0.0)
    if data.ndim == 1:
        data = data[:, None]
    if data.size == 0:
        return dict.fromkeys(
            (
                "lufs_integrated",
                "lufs_short_term_max",
                "lufs_momentary_max",
                "true_peak_dbtp",
                "sample_peak_dbfs",
            ),
            DB_FLOOR,
        ) | {"crest_db": 0.0}
    min_len = int(MOMENTARY_S * sr) + 1
    padded = np.vstack([data, np.zeros((max(0, min_len - len(data)), data.shape[1]))])
    meter = pyln.Meter(sr)
    with np.errstate(divide="ignore"):
        integrated = float(meter.integrated_loudness(padded))
    kw = k_weighted(padded, sr)
    short = max(float(_window_loudness(kw, sr, SHORT_TERM_S).max()), DB_FLOOR)
    momentary = max(float(_window_loudness(kw, sr, MOMENTARY_S).max()), DB_FLOOR)
    tp = float(db(np.abs(resample_poly(data, TRUE_PEAK_OVERSAMPLE, 1, axis=0)).max()))
    sp = float(db(np.abs(data).max()))
    return {
        "lufs_integrated": integrated if np.isfinite(integrated) else DB_FLOOR,
        "lufs_short_term_max": short,
        "lufs_momentary_max": momentary,
        "true_peak_dbtp": max(tp, sp),
        "sample_peak_dbfs": sp,
        "crest_db": max(tp, sp) - momentary,
    }


def rms_envelope(x: np.ndarray, sr: int, onset: int, max_ms: float = 2000.0) -> tuple[np.ndarray, np.ndarray]:
    """RMS envelope aligned to the onset: 1 ms hop for the first 50 ms, then 5 ms hop.

    Each value is the RMS over a window of twice the hop centred on its time. A NaN or inf sample
    counts as zero (a dropout), so it changes only the windows that contain it instead of every
    value after it in the running sum.

    Returns
    -------
    tuple of numpy.ndarray
        Times in ms after the onset and RMS in dBFS.
    """
    end_ms = min(max_ms, (len(x) - onset) * 1000.0 / sr)
    fine = np.arange(0.0, min(ENV_FINE_SPAN_MS, end_ms), ENV_FINE_HOP_MS)
    coarse = np.arange(ENV_FINE_SPAN_MS, end_ms, ENV_COARSE_HOP_MS)
    times = np.concatenate([fine, coarse])
    hops = np.where(times < ENV_FINE_SPAN_MS, ENV_FINE_HOP_MS, ENV_COARSE_HOP_MS)
    finite = np.nan_to_num(np.asarray(x, dtype=np.float64), nan=0.0, posinf=0.0, neginf=0.0)
    csum = np.concatenate([[0.0], np.cumsum(finite**2)])
    centre = onset + times * sr / 1000.0
    half = hops * sr / 1000.0
    lo = np.clip(np.round(centre - half).astype(int), 0, len(x))
    hi = np.clip(np.round(centre + half).astype(int), 0, len(x))
    ms = (csum[hi] - csum[lo]) / np.maximum(hi - lo, 1)
    return times, power_db(ms)


def fit_decay_tau_ms(
    times: np.ndarray,
    env_db: np.ndarray,
    top_db: float = 3.0,
    bottom_db: float = 30.0,
    t_min_ms: float = 0.0,
) -> float:
    """Time constant (ms) of an exponential amplitude decay from an :func:`rms_envelope` curve.

    A straight line is fitted to the dB envelope between ``top_db`` and ``bottom_db`` below its
    peak, after the peak and from ``t_min_ms`` on (amplitude ``exp(-t / tau)`` is a line of
    ``-8.686 / tau`` dB per ms). The window length of the RMS only adds a constant offset to an
    exponential (``sinh(u) / u`` in power), so the slope is not biased by it. What does bias the
    slope is a carrier whose period exceeds the window: the 2 ms windows of the first 50 ms
    resolve carriers from 500 Hz, the 10 ms windows after that from 100 Hz. Below that pass
    ``t_min_ms=50`` and use a decay slow enough to leave 4 points in the fit range.

    Returns
    -------
    float
        ``tau`` in ms, NaN when fewer than 4 points fall in the range or the curve does not fall.
    """
    times = np.asarray(times, dtype=np.float64)
    env_db = np.asarray(env_db, dtype=np.float64)
    ok = np.isfinite(env_db) & (env_db > DB_FLOOR)
    if not ok.any():
        return float("nan")
    peak = env_db[ok].max()
    after = times >= times[ok][int(np.argmax(env_db[ok]))]
    sel = ok & after & (times >= t_min_ms) & (env_db <= peak - top_db) & (env_db >= peak - bottom_db)
    if sel.sum() < 4:
        return float("nan")
    slope = float(np.polyfit(times[sel], env_db[sel], 1)[0])
    return float(-20.0 / np.log(10.0) / slope) if slope < 0 else float("nan")
