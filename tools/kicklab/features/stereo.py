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
FLOOR_DB = -120.0  # side/mid of an exactly mono signal (finite, so medians and percentiles include it)
MONO_CROSSOVER_HZ = 20000.0  # a mono signal is mono up to the top of the analysed range (20 Hz to 20 kHz)
EMPTY_BAND_DB = -100.0  # a band holding less power than this below the strongest band has no ratio
MONO_REL = 1e-7  # side peak below this fraction of the mid peak counts as exactly mono


def _mono_result() -> dict[str, float]:
    """Features of a mono (or silent) signal: floor side/mid everywhere, crossover at the top."""
    out = {f"stereo_sm_{lo}_{hi}_db": FLOOR_DB for lo, hi in BANDS_HZ}
    out |= {"stereo_is_mono": 1.0, "stereo_sm_db": FLOOR_DB, "stereo_crossover_hz": MONO_CROSSOVER_HZ}
    return out


def stereo_features(data: np.ndarray, sr: int, onset: int, end: int) -> dict[str, float]:
    """Side/mid energy ratio per octave band, overall, and the mono crossover.

    Side is ``(L - R) / 2`` and mid ``(L + R) / 2``. A mono file (one channel, identical channels,
    or silence) gets ``FLOOR_DB`` (-120 dB) in every band and in ``stereo_sm_db``, ``stereo_is_mono``
    1 and a crossover at ``MONO_CROSSOVER_HZ`` (20 kHz, "mono over the whole range"), so statistics
    over a library keep it instead of dropping NaNs. A band of a stereo file with no energy in mid
    or side (more than 100 dB below the strongest band) is NaN: there is nothing to compare.

    The crossover is the frequency where the side/mid ratio of the 1/3-octave bands (only bands
    whose mid energy is within 50 dB of the strongest bin count) first rises through -20 dB,
    interpolated in log frequency between the band centres below and above that point, or the first
    active band centre when it is already wide. A stereo file that is never that wide reports
    ``MONO_CROSSOVER_HZ`` too.
    """
    data = np.nan_to_num(np.asarray(data, dtype=np.float64), nan=0.0, posinf=0.0, neginf=0.0)
    if data.ndim != 2 or data.shape[1] < 2:
        return _mono_result()
    seg = data[max(onset, 0) : max(end, 0), :2]
    if len(seg) == 0:
        return _mono_result()
    mid = 0.5 * (seg[:, 0] + seg[:, 1])
    side = 0.5 * (seg[:, 0] - seg[:, 1])
    if np.max(np.abs(side)) <= MONO_REL * max(np.max(np.abs(mid)), 1e-12):
        return _mono_result()
    hop = FFT // 4
    n = max(1, (len(seg) - FFT) // hop + 1)
    pad = FFT + (n - 1) * hop - len(seg)
    mid, side = np.pad(mid, (0, max(pad, 0))), np.pad(side, (0, max(pad, 0)))
    idx = np.arange(FFT)[None, :] + hop * np.arange(n)[:, None]
    win = np.hanning(FFT)
    pm = (np.abs(np.fft.rfft(mid[idx] * win, axis=1)) ** 2).sum(axis=0)
    ps = (np.abs(np.fft.rfft(side[idx] * win, axis=1)) ** 2).sum(axis=0)
    freqs = np.fft.rfftfreq(FFT, 1 / sr)
    ref = float(pm.max())

    def ratio(lo: float, hi: float) -> float:
        sel = (freqs >= lo) & (freqs < hi)
        mid_p, side_p = float(pm[sel].sum()), float(ps[sel].sum())
        if max(mid_p, side_p) < ref * 10 ** (EMPTY_BAND_DB / 10):
            return float("nan")
        return float(np.clip(10 * np.log10((side_p + 1e-30) / (mid_p + 1e-30)), FLOOR_DB, -FLOOR_DB))

    out: dict[str, float] = {f"stereo_sm_{lo}_{hi}_db": ratio(lo, hi) for lo, hi in BANDS_HZ}
    out["stereo_sm_db"] = ratio(20, 20000)
    out["stereo_is_mono"] = float(out["stereo_sm_db"] < MONO_DB)
    out["stereo_crossover_hz"] = _crossover(freqs, pm, ref, ratio)
    return out


def _crossover(freqs: np.ndarray, pm: np.ndarray, ref: float, ratio) -> float:
    """First rise of the 1/3-octave side/mid ratio through ``WIDE_DB`` (log-frequency interpolation)."""
    prev_c, prev_r = None, None
    centre = THIRD_OCTAVE_START
    while centre < 16000:
        lo, hi = centre * 2 ** (-1 / 6), centre * 2 ** (1 / 6)
        sel = (freqs >= lo) & (freqs < hi)
        if sel.any() and pm[sel].max() >= ref * 10 ** (ACTIVE_DB / 10):
            r = ratio(lo, hi)
            if np.isfinite(r):
                if r > WIDE_DB:
                    if prev_c is None:
                        return float(centre)
                    frac = (WIDE_DB - prev_r) / (r - prev_r)
                    return float(prev_c * (centre / prev_c) ** frac)
                prev_c, prev_r = centre, max(r, MONO_DB)  # a floored band must not drag the estimate
        centre *= 2 ** (1 / 3)
    return MONO_CROSSOVER_HZ
