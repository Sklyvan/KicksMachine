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
AM_MAX_REL = 0.6
MIN_CYCLES = 1.5
TREND_ORDER = 2
RATE_STEP_HZ = 0.05


def _detrend(t: np.ndarray, y: np.ndarray, order: int = 3) -> np.ndarray:
    return y - np.polyval(np.polyfit(t, y, order), t)


def dominant_modulation(
    t_s: np.ndarray, y: np.ndarray, fmin: float, fmax: float, order: int = TREND_ORDER
) -> tuple[float, float]:
    """Rate (Hz) and peak amplitude of the strongest sinusoid in ``y`` between ``fmin`` and ``fmax``.

    The slow trend (a polynomial of degree ``order``) and the sinusoid are fitted jointly by least
    squares on a fine rate grid (``RATE_STEP_HZ``): detrending first would remove part of a sinusoid
    that has only one or two cycles in the span (33 % of the amplitude of a 5 Hz sine in 370 ms).
    The rate is the grid point that explains the most variance, refined by a parabola. Rates need at
    least ``MIN_CYCLES`` cycles inside the span.

    Returns
    -------
    tuple
        ``(rate_hz, peak_amplitude)``; NaN when the span is too short or the range is empty.
    """
    nan = float("nan")
    t = np.asarray(t_s, dtype=np.float64)
    y = np.asarray(y, dtype=np.float64)
    ok = np.isfinite(t) & np.isfinite(y)
    t, y = t[ok], y[ok]
    if len(y) < 16:
        return nan, nan
    span = t[-1] - t[0]
    dt = float(np.median(np.diff(t)))
    fmin = max(fmin, MIN_CYCLES / max(span, 1e-9))
    fmax = min(fmax, 0.45 / dt)
    if fmin >= fmax:
        return nan, nan
    u = 2.0 * (t - t[0]) / span - 1.0
    q, _ = np.linalg.qr(np.vander(u, order + 1, increasing=True))
    y0 = y - q @ (q.T @ y)
    grid = np.arange(fmin, fmax + RATE_STEP_HZ, RATE_STEP_HZ)
    phase = 2 * np.pi * np.outer(t - t[0], grid)
    s, c = np.sin(phase), np.cos(phase)
    s -= q @ (q.T @ s)
    c -= q @ (q.T @ c)
    ss, cc, sc = (s * s).sum(0), (c * c).sum(0), (s * c).sum(0)
    sy, cy = s.T @ y0, c.T @ y0
    det = np.maximum(ss * cc - sc * sc, 1e-18)
    a = (cc * sy - sc * cy) / det
    b = (ss * cy - sc * sy) / det
    gain = a * sy + b * cy  # explained sum of squares at each rate
    k = int(np.argmax(gain))
    shift = 0.0
    if 0 < k < len(grid) - 1:
        den = gain[k - 1] - 2 * gain[k] + gain[k + 1]
        shift = float(np.clip(0.5 * (gain[k - 1] - gain[k + 1]) / den, -1, 1)) if den < 0 else 0.0
    rate = float(grid[k] + shift * RATE_STEP_HZ)
    basis = np.column_stack([np.sin(2 * np.pi * rate * (t - t[0])), np.cos(2 * np.pi * rate * (t - t[0])), q])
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


def _index_table() -> tuple[np.ndarray, np.ndarray]:
    """Fundamental amplitude (dB) of ``20 log10(1 + m cos)`` for a grid of modulation indices ``m``."""
    m = np.linspace(0.0, 0.98, 197)
    theta = 2 * np.pi * np.arange(256) / 256
    amp = np.array([2 * np.abs(np.fft.rfft(20 * np.log10(1 + mi * np.cos(theta)))[1]) / 256 for mi in m])
    return m, amp


_INDEX_M, _INDEX_DB = _index_table()


def am_index_from_db_amplitude(amp_db: float) -> float:
    """Index ``m`` of ``mean * (1 + m cos)`` whose dB envelope has this fundamental amplitude."""
    return float(np.interp(amp_db, _INDEX_DB, _INDEX_M))


def _carrier_envelope(
    x: np.ndarray, sr: int, a: int, b: int, f0_hz: float
) -> tuple[np.ndarray, np.ndarray, float, float] | None:
    """Envelope (dB) of the tail fundamental by sliding one-period demodulation, 1 ms hop, in ``[a, b)``.

    The complex amplitude at the carrier is the least-squares sinusoid fit over a window of exactly one
    carrier period, ``z(n) = (2 / N) sum x(k) exp(-j 2 pi fc k / sr)``. One period nulls the carrier
    image at ``2 fc`` and every harmonic of the carrier, and, unlike a band-pass around ``f0``, keeps the
    AM sidebands at ``fc +- fm``: a modulation of rate ``fm`` is only attenuated by the window's
    ``sinc(fm / fc)``, which is returned so the depth can be corrected. The carrier ``fc`` is the
    strongest spectral line within 8 % of ``f0_hz``.

    Returns
    -------
    tuple or None
        Times (s), envelope (dB), the carrier ``fc`` (Hz) and the window length (s).
    """
    seg = np.asarray(x[a:b], dtype=np.float64)
    if len(seg) < sr // 50:
        return None
    nfft = 1 << int(np.ceil(np.log2(len(seg) * 8)))
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n=nfft))
    freqs = np.fft.rfftfreq(nfft, 1 / sr)
    near = np.flatnonzero((freqs >= 0.92 * f0_hz) & (freqs <= 1.08 * f0_hz))
    fc = float(freqs[near[int(np.argmax(spec[near]))]]) if len(near) else f0_hz
    n_win = max(8, round(sr / fc))
    half = n_win // 2
    lo_i, hi_i = max(a, half), min(b, len(x) - half)
    hop = int(sr * ENV_HOP_MS / 1000)
    if hi_i - lo_i < 16 * hop:
        return None
    first = lo_i - half
    last = hi_i + half
    k = np.arange(first, last)
    z = np.asarray(x[first:last], dtype=np.float64) * np.exp(-2j * np.pi * fc * k / sr)
    cs = np.concatenate([[0.0], np.cumsum(z)])
    idx = np.arange(lo_i, hi_i, hop) - first
    amp = 2.0 * np.abs(cs[idx - half + n_win] - cs[idx - half]) / n_win
    t = (first + idx) / sr
    return t, 20 * np.log10(amp + 1e-12), fc, n_win / sr


def am_features(
    x: np.ndarray, sr: int, onset: int, start_ms: float, end_ms: float, f0_hz: float
) -> dict[str, float]:
    """AM of the tail: rate and depth of the envelope of the fundamental (a 20 ms RMS without pitch).

    With pitch the envelope comes from one-period demodulation at the carrier (see
    ``_carrier_envelope``), so rates up to ``AM_MAX_REL * f0`` are resolvable (25 Hz on a 50 Hz tail:
    the carrier-period window passes it with a gain of 0.64, which is corrected). The log envelope is
    fitted jointly with a cubic trend (``dominant_modulation``).

    Returns
    -------
    dict
        ``am_rate_hz``; ``am_depth_db`` (peak-to-peak, twice the fitted dB sine amplitude) and
        ``am_depth_pct``: the modulation index in percent, the envelope being ``mean * (1 + m sin)``,
        so "30 % depth" is an envelope between 0.7 and 1.3 of its mean, and ``am_depth_db`` =
        ``20 log10((1 + m) / (1 - m))`` its peak-to-peak in dB (5.4 dB for 30 %). Both are corrected
        for the smoothing of the window.

    Notes
    -----
    A carrier with even harmonics (a saw) at exactly ``fm = f0 / 2`` is biased high: the upper
    sideband of the fundamental (``f0 + fm``) and the lower sideband of the second harmonic
    (``2 f0 - fm``) are the same spectral line (+6.4 points for 25 Hz at 30 % on a 50 Hz saw).
    """
    nan = float("nan")
    out = {"am_rate_hz": nan, "am_depth_db": nan, "am_depth_pct": nan}
    if end_ms - start_ms < MIN_TAIL_MS:
        return out
    a, b = onset + int(start_ms * sr / 1000), onset + int(end_ms * sr / 1000)
    a, b = max(a, 0), min(b, len(x))
    if b - a < 16:
        return out
    if np.isfinite(f0_hz) and f0_hz > 0:
        res = _carrier_envelope(x, sr, a, b, f0_hz)
        if res is None:
            return out
        t, env, fc, win_s = res
        fmax = min(AM_MAX_HZ, AM_MAX_REL * fc)
    else:
        win, hop = int(0.02 * sr), int(sr * ENV_HOP_MS / 1000)
        csum = np.concatenate([[0.0], np.cumsum(np.asarray(x, dtype=np.float64) ** 2)])
        centres = np.arange(a, b, hop)
        lo, hi = np.clip(centres - win // 2, 0, len(x)), np.clip(centres + win // 2, 0, len(x))
        env = 10 * np.log10((csum[hi] - csum[lo]) / np.maximum(hi - lo, 1) + 1e-20)
        t = centres / sr
        fmax, win_s = AM_MAX_HZ, win / sr
    rate, amp = dominant_modulation(t, env, AM_MIN_HZ, fmax)
    if not np.isfinite(rate):
        return out
    # the window smooths a modulation of rate fm by sinc(fm * W): invert the dB amplitude to the index
    # the window passed, then undo the smoothing
    index = min(am_index_from_db_amplitude(amp) / max(float(np.abs(np.sinc(rate * win_s))), 0.2), 0.98)
    out.update(
        am_rate_hz=rate,
        am_depth_db=20 * np.log10((1 + index) / (1 - index)),
        am_depth_pct=100.0 * index,
    )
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
    rate, amp = dominant_modulation(t, cents, FM_MIN_HZ, min(FM_MAX_HZ, FM_MAX_REL * f0_hz))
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
