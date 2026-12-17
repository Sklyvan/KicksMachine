"""Time structure: secondary onsets (klaplong, helicopter), tail length in beats, loops (BRIEF 5.6)."""

from __future__ import annotations

import itertools

import numpy as np
from scipy.signal import butter, find_peaks, sosfilt, sosfiltfilt

from kicklab.features.segment import flux_times_ms, frame_rms_db, spectral_flux

ONSET_FFT = 512
ONSET_BAND = (800.0, 16000.0)
ONSET_MELS = 40
RISE_WIN_MS = 10
MIN_GAP_MS = 25.0
REL_HEIGHT = 0.4
RISE_DB = 4.0
HF_WIN_MS = 20
RISE_LOOKBACK_MS = 20.0
BROAD_RISE_DB = 1.0
HIT_REL_DB = -40.0
STRONG_HF_RISE_DB = 10.0  # a high-band rise this big counts even when the broadband level hardly moves
REFINE_BACK_MS = 8.0
REFINE_AHEAD_MS = 12.0
REFINE_SMOOTH_MS = 0.5
REFINE_FRACTION = 0.1
LEVEL_WIN_MS = 12.0
LEVEL_GUARD_MS = 1.0
PRE_WIN_MS = 10.0


def onset_curve(x: np.ndarray, sr: int, start: int = 0) -> tuple[np.ndarray, np.ndarray]:
    """High-band (above 800 Hz) mel flux at 2 ms hop; returns ``(t_ms after start, strength)``.

    Low bands are left out: a low tail's period makes short-window spectra fluctuate.
    """
    hop = int(sr * 0.002)
    flux = spectral_flux(x, sr, start, hop, ONSET_FFT, ONSET_BAND, mel_bands=ONSET_MELS)
    return flux_times_ms(len(flux), hop, ONSET_FFT, sr), flux


def _rise(curve: np.ndarray, ct: np.ndarray, tp: float, ahead: float) -> float:
    """Max of ``curve`` just after ``tp`` minus its min over the preceding lookback window."""
    after = (ct >= tp - 2) & (ct <= tp + ahead)
    before = (ct >= tp - RISE_LOOKBACK_MS) & (ct <= tp - 2)
    if not after.any():
        return -np.inf
    return float(curve[after].max() - (curve[before].min() if before.any() else -150.0))


def _hf_power(x: np.ndarray, sr: int) -> np.ndarray:
    """Squared output of a causal 1 kHz high-pass (no pre-echo, so onsets are not pulled early)."""
    if len(x) < 64:
        return np.asarray(x, dtype=np.float64) ** 2
    sos = butter(4, 1000.0, btype="high", fs=sr, output="sos")
    return sosfilt(sos, np.asarray(x, dtype=np.float64)) ** 2


def _refine_onset(power: np.ndarray, sr: int, guess_ms: float) -> float:
    """Sub-frame onset: first time the smoothed high-band power gets 10 % of the way to its peak.

    The search spans ``guess_ms`` minus 8 ms to plus 12 ms. The reference level is the quietest
    stretch of the 10 ms before the window start (silence at the file start), so a tail underneath
    does not hide the new hit. The same rule runs on every hit, so a constant bias cancels in
    onset differences. Returns ``guess_ms`` when the window holds no rise.
    """
    ms = sr / 1000.0
    w = max(1, round(REFINE_SMOOTH_MS * ms))
    csum = np.concatenate([[0.0], np.cumsum(power)])
    lo = max(0, int((guess_ms - REFINE_BACK_MS) * ms))
    hi = min(len(power), int((guess_ms + REFINE_AHEAD_MS) * ms))
    if hi - lo < 2 * w:
        return guess_ms
    pre_lo = max(0, lo - int(PRE_WIN_MS * ms))
    n = np.arange(pre_lo, hi)
    smooth = (csum[n + 1] - csum[np.maximum(n + 1 - w, 0)]) / np.minimum(n + 1, w)
    split = lo - pre_lo
    pre = float(smooth[:split].min()) if split > 0 else 0.0
    n, smooth = n[split:], smooth[split:]
    top = float(smooth.max())
    if top <= pre * 1.5 or top <= 0:
        return guess_ms
    hit = np.nonzero(smooth >= pre + REFINE_FRACTION * (top - pre))[0]
    return float(n[hit[0]] / ms)


def _hit_energy(power: np.ndarray, sr: int, t_ms: float) -> float:
    """High-band energy over 12 ms from 1 ms before ``t_ms``, minus the tail already there."""
    ms = sr / 1000.0
    a = max(0, int((t_ms - LEVEL_GUARD_MS) * ms))  # the threshold crossing trails the true start
    b = min(len(power), a + int(LEVEL_WIN_MS * ms))
    pre_a = max(0, a - int(PRE_WIN_MS * ms))
    pre_rate = float(power[pre_a:a].mean()) if a > pre_a else 0.0
    return float(power[a:b].sum() - pre_rate * (b - a))


def detect_onsets(x: np.ndarray, sr: int, start: int = 0) -> tuple[np.ndarray, np.ndarray]:
    """Onsets (ms after ``start``) with their high-band level rise in dB.

    A flux peak counts when it reaches 40 % of the strongest peak, is at least 25 ms after the
    previous onset, the high band (above 1 kHz, 20 ms RMS, longer than a tail period so per-cycle
    edges of saw tails do not count) rises by at least 4 dB over its minimum in the preceding
    20 ms, and the broadband 10 ms RMS rises by at least 1 dB.
    """
    t, flux = onset_curve(x, sr, start)
    if flux.max() <= 0:
        return np.zeros(0), np.zeros(0)
    peaks, _ = find_peaks(flux, height=REL_HEIGHT * flux.max(), distance=max(1, int(MIN_GAP_MS / 2)))
    hop = int(sr * 0.001)
    seg = np.asarray(x[start:], dtype=np.float64)
    hp = sosfiltfilt(butter(4, 1000.0, btype="high", fs=sr, output="sos"), seg) if len(seg) > 64 else seg
    hf = frame_rms_db(hp, hop, HF_WIN_MS * hop)
    hf_t = np.arange(len(hf)) * 1.0 + HF_WIN_MS / 2
    env = frame_rms_db(seg, hop, RISE_WIN_MS * hop)
    env_t = np.arange(len(env)) * 1.0 + RISE_WIN_MS / 2
    times, rises = [], []
    for p in peaks:
        tp = float(t[p])
        hf_rise = _rise(hf, hf_t, tp, HF_WIN_MS)
        broad_ok = _rise(env, env_t, tp, 12.0) >= BROAD_RISE_DB or hf_rise >= STRONG_HF_RISE_DB
        if hf_rise >= RISE_DB and broad_ok and (not times or tp - times[-1] >= MIN_GAP_MS):
            times.append(float(max(tp, 0.0)))
            rises.append(hf_rise)
    power = _hf_power(seg, sr)
    times = [_refine_onset(power, sr, tm) for tm in times]
    return np.asarray(times), np.asarray(rises)


def secondary_onset_features(
    x: np.ndarray, sr: int, onset: int, useful_ms: float, bpm: float | None
) -> dict[str, float]:
    """Retrigger count, first retrigger offset (ms and beats), level and the tail length in beats.

    The offset is measured from the refined onset of the first hit to the refined onset of the
    next one (same rule on both, see :func:`_refine_onset`). ``retrig_level_db`` is the high-band
    (above 1 kHz) energy of the first retrigger over 12 ms, minus the tail already sounding there,
    relative to the same energy of the first hit: the level of the hit itself, not of the sum
    with the tail underneath. ``retrig_first_beats`` and ``tail_beats`` are NaN without a BPM.
    """
    nan = float("nan")
    seg = np.asarray(x[: onset + int(useful_ms * sr / 1000) + sr // 100], dtype=np.float64)
    times, _ = detect_onsets(seg, sr, onset)
    first = float(times[0]) if len(times) and times[0] < MIN_GAP_MS else 0.0
    later = times[times >= first + MIN_GAP_MS]
    out = {
        "retrig_count": float(len(later)),
        "retrig_first_ms": float(later[0] - first) if len(later) else nan,
        "retrig_rate_hz": float(len(later) / (useful_ms / 1000)) if len(later) and useful_ms > 0 else 0.0,
        "retrig_level_db": nan,
        "retrig_first_beats": nan,
        "tail_beats": float(useful_ms * bpm / 60000.0) if bpm else nan,
    }
    if len(later):
        power = _hf_power(seg[onset:], sr)
        e1, e2 = _hit_energy(power, sr, first), _hit_energy(power, sr, float(later[0]))
        if e1 > 0 and e2 > 0:
            out["retrig_level_db"] = float(10 * np.log10(e2 / e1))
        if bpm:
            out["retrig_first_beats"] = float(out["retrig_first_ms"] * bpm / 60000.0)
    return out


def loop_features(x: np.ndarray, sr: int, bpm: float | None) -> dict[str, float]:
    """Hits, inter-onset intervals (ms and beats) and gate ratio (hit length over IOI) for loops/rolls."""
    nan = float("nan")
    times, _ = detect_onsets(x, sr, 0)
    out = {"loop_hits": float(len(times)), "loop_ioi_ms": nan, "loop_ioi_beats": nan, "loop_gate_ratio": nan}
    if len(times) < 2:
        return out
    ioi = np.diff(times)
    out["loop_ioi_ms"] = float(np.median(ioi))
    if bpm:
        out["loop_ioi_beats"] = float(np.median(ioi) * bpm / 60000.0)
    hop = int(sr * 0.001)
    env = frame_rms_db(x, hop, 2 * hop)
    ratios = []
    for a, b in itertools.pairwise(times):
        seg = env[int(a) : max(int(b) - 2, int(a))]  # frames of 2 ms: leave out the next hit's attack
        if len(seg) < 3:
            continue
        above = np.flatnonzero(seg >= seg.max() + HIT_REL_DB / 2)
        ratios.append((above[-1] + 1) / len(seg))
    out["loop_gate_ratio"] = float(np.median(ratios)) if ratios else nan
    return out
