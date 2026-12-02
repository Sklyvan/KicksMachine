"""Time structure: secondary onsets (klaplong, helicopter), tail length in beats, loops (BRIEF 5.6)."""

from __future__ import annotations

import itertools

import numpy as np
from scipy.signal import butter, find_peaks, sosfiltfilt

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
        if (
            hf_rise >= RISE_DB
            and _rise(env, env_t, tp, 12.0) >= BROAD_RISE_DB
            and (not times or tp - times[-1] >= MIN_GAP_MS)
        ):
            times.append(float(max(tp, 0.0)))
            rises.append(hf_rise)
    return np.asarray(times), np.asarray(rises)


def secondary_onset_features(
    x: np.ndarray, sr: int, onset: int, useful_ms: float, bpm: float | None
) -> dict[str, float]:
    """Retrigger count, first retrigger offset (ms and beats), level and the tail length in beats."""
    nan = float("nan")
    times, _ = detect_onsets(x[: onset + int(useful_ms * sr / 1000) + sr // 100], sr, onset)
    later = times[times >= MIN_GAP_MS]
    out = {
        "retrig_count": float(len(later)),
        "retrig_first_ms": float(later[0]) if len(later) else nan,
        "retrig_rate_hz": float(len(later) / (useful_ms / 1000)) if len(later) and useful_ms > 0 else 0.0,
        "retrig_level_db": nan,
        "retrig_first_beats": nan,
        "tail_beats": float(useful_ms * bpm / 60000.0) if bpm else nan,
    }
    if len(later):
        hop = int(sr * 0.001)
        env = frame_rms_db(x[onset:], hop, 2 * hop)
        k = int(later[0])
        out["retrig_level_db"] = float(env[k : k + 10].max() - env[:10].max()) if k + 1 < len(env) else nan
        if bpm:
            out["retrig_first_beats"] = float(later[0] * bpm / 60000.0)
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
        seg = env[int(a) : int(b)]
        if len(seg) < 3:
            continue
        above = np.flatnonzero(seg >= seg.max() + HIT_REL_DB / 2)
        ratios.append((above[-1] + 1) / len(seg))
    out["loop_gate_ratio"] = float(np.median(ratios)) if ratios else nan
    return out
