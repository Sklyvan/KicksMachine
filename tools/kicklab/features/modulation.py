"""Tail modulation: AM and FM rate and depth, envelope rebound and offbeat bounce (BRIEF 5.7)."""

from __future__ import annotations

import numpy as np
from scipy.signal import butter, hilbert, sosfiltfilt

MIN_TAIL_MS = 80.0
ENV_HOP_MS = 1.0
AM_MIN_HZ = 4.0
AM_MAX_HZ = 120.0
FM_MIN_HZ = 4.0
FM_MAX_HZ = 120.0
FM_BAND_REL = 0.45
FM_MAX_REL = 0.4
MIN_CYCLES = 2.0


def _detrend(t: np.ndarray, y: np.ndarray, order: int = 3) -> np.ndarray:
    return y - np.polyval(np.polyfit(t, y, order), t)


def dominant_modulation(t_s: np.ndarray, y: np.ndarray, fmin: float, fmax: float) -> tuple[float, float]:
    """Rate (Hz) and peak amplitude of the strongest sinusoid in ``y`` between ``fmin`` and ``fmax``.

    A zero-padded Hann periodogram picks the rate, then a least-squares sine fit at that rate
    gives the amplitude. Rates need at least two cycles inside the span.
    """
    span = t_s[-1] - t_s[0]
    fmin = max(fmin, MIN_CYCLES / max(span, 1e-9))
    if fmin >= fmax or len(y) < 16:
        return float("nan"), float("nan")
    dt = float(np.median(np.diff(t_s)))
    n = 1 << int(np.ceil(np.log2(len(y) * 8)))
    spec = np.abs(np.fft.rfft(y * np.hanning(len(y)), n=n))
    freqs = np.fft.rfftfreq(n, dt)
    sel = (freqs >= fmin) & (freqs <= min(fmax, 0.45 / dt))
    if not sel.any():
        return float("nan"), float("nan")
    rate = float(freqs[sel][int(np.argmax(spec[sel]))])
    basis = np.column_stack(
        [np.sin(2 * np.pi * rate * t_s), np.cos(2 * np.pi * rate * t_s), np.ones_like(t_s)]
    )
    coef, *_ = np.linalg.lstsq(basis, y, rcond=None)
    return rate, float(np.hypot(coef[0], coef[1]))


def _fundamental_analytic(
    x: np.ndarray, sr: int, a: int, b: int, f0_hz: float
) -> tuple[np.ndarray, np.ndarray, np.ndarray] | None:
    """Envelope (dB) and instantaneous frequency (Hz) of the band around f0, 1 ms hop, in ``[a, b)``."""
    lo_hz, hi_hz = f0_hz * (1 - FM_BAND_REL), f0_hz * (1 + FM_BAND_REL)
    sos = butter(4, [lo_hz, hi_hz], btype="band", fs=sr, output="sos")
    pad = int(0.05 * sr)
    first = max(0, a - pad)
    analytic = hilbert(sosfiltfilt(sos, x[first : b + pad]))
    phase = np.unwrap(np.angle(analytic))
    inst = np.diff(phase, append=phase[-1]) * sr / (2 * np.pi)
    amp = np.abs(analytic)
    sl = slice(a - first, a - first + (b - a))
    inst, amp = inst[sl], amp[sl]
    hop = int(sr * ENV_HOP_MS / 1000)
    n = len(inst) // hop
    if n < 16:
        return None
    inst = inst[: n * hop].reshape(n, hop).mean(axis=1)
    env = 20 * np.log10(amp[: n * hop].reshape(n, hop).mean(axis=1) + 1e-12)
    t = (a + np.arange(n) * hop + hop / 2) / sr
    return t, env, inst


def am_features(
    x: np.ndarray, sr: int, onset: int, start_ms: float, end_ms: float, f0_hz: float
) -> dict[str, float]:
    """AM of the tail: envelope of the band around f0 (or a 20 ms RMS without pitch), cubic-detrended in dB.

    ``am_depth_db`` is peak-to-peak (twice the fitted sine amplitude in dB). With pitch, rates up
    to ``FM_MAX_REL * f0`` are resolvable, so harmonic beating is not mistaken for AM.
    """
    nan = float("nan")
    out = {"am_rate_hz": nan, "am_depth_db": nan}
    if end_ms - start_ms < MIN_TAIL_MS:
        return out
    a, b = onset + int(start_ms * sr / 1000), onset + int(end_ms * sr / 1000)
    if np.isfinite(f0_hz) and f0_hz > 0:
        res = _fundamental_analytic(x, sr, a, b, f0_hz)
        if res is None:
            return out
        t, env, _ = res
        fmax = min(AM_MAX_HZ, FM_MAX_REL * f0_hz)
    else:
        win, hop = int(0.02 * sr), int(sr * ENV_HOP_MS / 1000)
        csum = np.concatenate([[0.0], np.cumsum(np.asarray(x, dtype=np.float64) ** 2)])
        centres = np.arange(a, b, hop)
        lo, hi = np.clip(centres - win // 2, 0, len(x)), np.clip(centres + win // 2, 0, len(x))
        env = 10 * np.log10((csum[hi] - csum[lo]) / np.maximum(hi - lo, 1) + 1e-20)
        t = centres / sr
        fmax = AM_MAX_HZ
    rate, amp = dominant_modulation(t, _detrend(t, env), AM_MIN_HZ, fmax)
    out.update(am_rate_hz=rate, am_depth_db=2 * amp if np.isfinite(amp) else nan)
    return out


def fm_features(
    x: np.ndarray, sr: int, onset: int, start_ms: float, end_ms: float, f0_hz: float
) -> dict[str, float]:
    """FM of the tail fundamental from the instantaneous frequency of the band around f0.

    ``fm_depth_cents`` is the fitted sine amplitude (peak deviation) in cents. Rates up to
    ``FM_MAX_REL * f0`` are resolvable (faster FM overlaps the neighbouring harmonics).
    """
    nan = float("nan")
    out = {"fm_rate_hz": nan, "fm_depth_cents": nan}
    if end_ms - start_ms < MIN_TAIL_MS or not np.isfinite(f0_hz) or f0_hz <= 0:
        return out
    res = _fundamental_analytic(
        x, sr, onset + int(start_ms * sr / 1000), onset + int(end_ms * sr / 1000), f0_hz
    )
    if res is None:
        return out
    t, _, inst = res
    cents = 1200 * np.log2(np.clip(inst, 1.0, None) / f0_hz)
    rate, amp = dominant_modulation(t, _detrend(t, cents), FM_MIN_HZ, min(FM_MAX_HZ, FM_MAX_REL * f0_hz))
    out.update(fm_rate_hz=rate, fm_depth_cents=amp)
    return out


def rebound_features(
    env_t_ms: np.ndarray, env_db: np.ndarray, start_ms: float, bpm: float | None
) -> dict[str, float]:
    """Envelope rebound after the first dip of the tail, and the offbeat bounce when BPM is known.

    ``env_rebound_db`` is the rise from the first local minimum after ``start_ms`` to the following
    maximum. ``offbeat_bounce_db`` is the mean level around half a beat minus around 0.3 beat.
    """
    nan = float("nan")
    out = {"env_rebound_db": nan, "env_rebound_ms": nan, "offbeat_bounce_db": nan}
    sel = env_t_ms >= start_ms
    t, e = env_t_ms[sel], env_db[sel]
    if len(e) >= 5:
        smooth = np.convolve(e, np.ones(3) / 3, mode="same")
        i_min = int(np.argmin(smooth[: max(2, len(smooth) * 2 // 3)]))
        i_max = i_min + int(np.argmax(smooth[i_min:]))
        out["env_rebound_db"] = float(smooth[i_max] - smooth[i_min])
        out["env_rebound_ms"] = float(t[i_max]) if out["env_rebound_db"] > 1.0 else nan
    if bpm:
        beat = 60000.0 / bpm
        around = lambda c: (env_t_ms >= (c - 0.05) * beat) & (env_t_ms <= (c + 0.05) * beat)  # noqa: E731
        off, mid = around(0.5), around(0.3)
        if off.any() and mid.any() and env_t_ms[-1] >= 0.55 * beat:
            out["offbeat_bounce_db"] = float(env_db[off].mean() - env_db[mid].mean())
    return out
