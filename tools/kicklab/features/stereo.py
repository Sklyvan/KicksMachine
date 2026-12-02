"""Stereo: per-band side/mid ratio and mono crossover frequency (BRIEF 5.8)."""

from __future__ import annotations

import numpy as np

BANDS_HZ = [
    (20, 60),
    (60, 120),
    (120, 250),
    (250, 500),
    (500, 1000),
    (1000, 2000),
    (2000, 4000),
    (4000, 8000),
    (8000, 16000),
]
FFT = 16384
ACTIVE_DB = -50.0
WIDE_DB = -20.0
MONO_DB = -60.0
THIRD_OCTAVE_START = 25.0


def stereo_features(data: np.ndarray, sr: int, onset: int, end: int) -> dict[str, float]:
    """Side/mid energy ratio per octave band, overall, and the mono crossover.

    The crossover is the lowest 1/3-octave band centre (with mid energy within 50 dB of the
    strongest bin) whose side/mid ratio exceeds -20 dB (NaN when mono or never that wide).
    """
    nan = float("nan")
    out: dict[str, float] = {f"stereo_sm_{lo}_{hi}_db": nan for lo, hi in BANDS_HZ}
    out |= {"stereo_is_mono": 1.0, "stereo_sm_db": nan, "stereo_crossover_hz": nan}
    if data.ndim != 2 or data.shape[1] < 2:
        return out
    seg = data[onset:end, :2].astype(np.float64)
    mid = 0.5 * (seg[:, 0] + seg[:, 1])
    side = 0.5 * (seg[:, 0] - seg[:, 1])
    if np.max(np.abs(side)) <= 1e-7 * max(np.max(np.abs(mid)), 1e-12):
        return out
    hop = FFT // 4
    n = max(1, (len(seg) - FFT) // hop + 1)
    pad = FFT + (n - 1) * hop - len(seg)
    mid, side = np.pad(mid, (0, max(pad, 0))), np.pad(side, (0, max(pad, 0)))
    idx = np.arange(FFT)[None, :] + hop * np.arange(n)[:, None]
    win = np.hanning(FFT)
    pm = (np.abs(np.fft.rfft(mid[idx] * win, axis=1)) ** 2).sum(axis=0)
    ps = (np.abs(np.fft.rfft(side[idx] * win, axis=1)) ** 2).sum(axis=0)
    freqs = np.fft.rfftfreq(FFT, 1 / sr)

    def ratio(lo: float, hi: float) -> float:
        sel = (freqs >= lo) & (freqs < hi)
        return float(10 * np.log10((ps[sel].sum() + 1e-30) / (pm[sel].sum() + 1e-30)))

    for lo, hi in BANDS_HZ:
        out[f"stereo_sm_{lo}_{hi}_db"] = ratio(lo, hi)
    out["stereo_sm_db"] = ratio(20, 20000)
    out["stereo_is_mono"] = float(out["stereo_sm_db"] < MONO_DB)
    centre = THIRD_OCTAVE_START
    ref = pm.max()
    while centre < 16000:
        sel = (freqs >= centre * 2 ** (-1 / 6)) & (freqs < centre * 2 ** (1 / 6))
        active = sel.any() and pm[sel].max() >= ref * 10 ** (ACTIVE_DB / 10)
        if active and ratio(centre * 2 ** (-1 / 6), centre * 2 ** (1 / 6)) > WIDE_DB:
            out["stereo_crossover_hz"] = float(centre)
            break
        centre *= 2 ** (1 / 3)
    return out
