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

    Returns
    -------
    dict
        ``lufs_integrated``, ``lufs_short_term_max``, ``lufs_momentary_max``,
        ``true_peak_dbtp``, ``sample_peak_dbfs`` and ``crest_db`` (true peak minus momentary max).
    """
    data = np.asarray(data, dtype=np.float64)
    if data.ndim == 1:
        data = data[:, None]
    min_len = int(MOMENTARY_S * sr) + 1
    padded = np.vstack([data, np.zeros((max(0, min_len - len(data)), data.shape[1]))])
    meter = pyln.Meter(sr)
    with np.errstate(divide="ignore"):
        integrated = float(meter.integrated_loudness(padded))
    kw = k_weighted(padded, sr)
    short = float(_window_loudness(kw, sr, SHORT_TERM_S).max())
    momentary = float(_window_loudness(kw, sr, MOMENTARY_S).max())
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

    Each value is the RMS over a window of twice the hop centred on its time.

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
    csum = np.concatenate([[0.0], np.cumsum(np.asarray(x, dtype=np.float64) ** 2)])
    centre = onset + times * sr / 1000.0
    half = hops * sr / 1000.0
    lo = np.clip(np.round(centre - half).astype(int), 0, len(x))
    hi = np.clip(np.round(centre + half).astype(int), 0, len(x))
    ms = (csum[hi] - csum[lo]) / np.maximum(hi - lo, 1)
    return times, power_db(ms)
