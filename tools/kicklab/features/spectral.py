"""Spectrum over time, harmonic structure and resonance features (BRIEF 5.4 and 5.5)."""

from __future__ import annotations

import numpy as np
from scipy.ndimage import median_filter
from scipy.signal import find_peaks

from kicklab.features.pitch import HOP_MS, midi_to_hz

STFT_FFT = 2048
STFT_HOP_MS = 5.0
HARM_FFT = 8192
HARM_HOP_MS = 20.0
MAX_HARM_HZ = 8000.0
N_HARM_PROFILE = 16
ROLLOFF = 0.85
PEAK_FFT = 4096
PEAK_HOP_MS = 25.0
PEAK_MIN_HZ = 150.0
PEAK_MAX_HZ = 12000.0
PEAK_PROMINENCE_DB = 6.0
N_PEAKS_FRAME = 3
COMB_EVIDENCE_DB = 12.0
COMB_MIN_HARMONICS = 4
COMB_MAX_HZ = 2000.0
HARM_OUTLIER_DB = 4.0
MIN_PERSIST_FRAMES = 2
HARM_MASK_BINS = 2
RES_MIN_HZ = 80.0
RES_MAX_HZ = 12000.0
COMB_MIN_MS, COMB_MAX_MS = 0.5, 25.0
COMB_BAND = (100.0, 8000.0)
MEL_BANDS = 48
MEL_FMIN, MEL_FMAX = 30.0, 16000.0
MEL_HOP_MS = 10.0
MEL_SPAN_MS = 1000.0
MEL_FFT = 2048
ENERGY_GATE_DB = -50.0


def _frames(x: np.ndarray, start: int, end: int, hop: int, nfft: int) -> tuple[np.ndarray, np.ndarray]:
    """Power spectra of Hann frames centred every ``hop`` samples in ``[start, end)``.

    Returns the power ``(frames, bins)`` and the frame centres in samples.
    """
    centres = np.arange(start, max(end, start + 1), hop)
    pad = np.concatenate([np.zeros(nfft // 2), x, np.zeros(nfft // 2 + 1)])
    idx = centres[:, None] + np.arange(nfft)[None, :]
    idx = np.minimum(idx, len(pad) - 1)
    spec = np.fft.rfft(pad[idx] * np.hanning(nfft), axis=1)
    return (spec.real**2 + spec.imag**2), centres


def _gated(power: np.ndarray) -> np.ndarray:
    energy = power.sum(axis=1)
    return 10 * np.log10(energy + 1e-30) >= 10 * np.log10(energy.max() + 1e-30) + ENERGY_GATE_DB


def _weighted_mean(values: np.ndarray, weights: np.ndarray) -> float:
    ok = np.isfinite(values) & (weights > 0)
    return float(np.average(values[ok], weights=weights[ok])) if ok.any() else float("nan")


def spectrum_over_time(
    x: np.ndarray, sr: int, onset: int, tok_ms: float, boundary_ms: float, useful_ms: float
) -> dict[str, float]:
    """Centroid, 85 % rolloff and flatness, energy-weighted per region (tok, punch, tail)."""
    hop = int(sr * STFT_HOP_MS / 1000)
    end = onset + int(useful_ms * sr / 1000)
    power, centres = _frames(x, onset, end, hop, STFT_FFT)
    freqs = np.fft.rfftfreq(STFT_FFT, 1 / sr)
    total = power.sum(axis=1) + 1e-30
    centroid = (power * freqs).sum(axis=1) / total
    cum = np.cumsum(power, axis=1)
    rolloff = freqs[np.minimum((cum < ROLLOFF * cum[:, -1:]).sum(axis=1), len(freqs) - 1)]
    flatness = np.exp(np.mean(np.log(power + 1e-20), axis=1)) / (np.mean(power, axis=1) + 1e-30)
    t = (centres - onset) * 1000 / sr
    weight = np.where(_gated(power), total, 0.0)
    out: dict[str, float] = {}
    regions = {"tok": (0.0, tok_ms), "punch": (tok_ms, boundary_ms), "tail": (boundary_ms, useful_ms)}
    for name, (a, b) in regions.items():
        sel = (t >= a) & (t < max(b, a + STFT_HOP_MS))
        w = np.where(sel, weight, 0.0)
        out[f"spec_centroid_{name}_hz"] = _weighted_mean(centroid, w)
        out[f"spec_rolloff_{name}_hz"] = _weighted_mean(rolloff, w)
        out[f"spec_flatness_{name}"] = _weighted_mean(flatness, w)
    for probe in (50, 100, 200, 400):
        k = int(probe / STFT_HOP_MS)
        out[f"spec_centroid_{probe}ms_hz"] = (
            float(centroid[k]) if k < len(centroid) and weight[k] > 0 else np.nan
        )
    return out


def _lobe_power(row: np.ndarray, centre: int, half: int) -> float:
    """Power of the strongest peak within ``centre +- half``, summed over its Hann main lobe.

    Summing the main lobe removes the scalloping loss of picking a single bin.
    """
    lo = max(0, centre - half)
    i = lo + int(np.argmax(row[lo : centre + half + 1]))
    return float(row[max(0, i - 2) : i + 3].sum())


def harmonic_features(
    x: np.ndarray, sr: int, onset: int, pitch_midi: np.ndarray, start_ms: float, useful_ms: float
) -> tuple[dict[str, float], np.ndarray]:
    """Harmonic-to-inharmonic ratio, odd/even ratio and the harmonic profile on the tail.

    Uses long frames (170 ms, 20 ms hop) where the consensus pitch is known. For each frame the
    power at harmonic ``h`` is the peak within ``h * f0 +- f0 / 6``; "inharmonic" is the power at
    the mid-points ``(h + 0.5) * f0`` (main-lobe sums on both).

    Returns
    -------
    tuple
        Features (``harm_hnr_db``, ``harm_odd_even_db``, ``harm_energy_ratio``,
        ``harm_count_minus30db``) and the median profile ``P_h / P_1`` in dB for ``h = 1..16``.
    """
    nan = float("nan")
    empty = {
        "harm_hnr_db": nan,
        "harm_odd_even_db": nan,
        "harm_energy_ratio": nan,
        "harm_count_minus30db": nan,
    }
    hop = int(sr * HARM_HOP_MS / 1000)
    a = onset + int(start_ms * sr / 1000)
    b = onset + int(useful_ms * sr / 1000)
    if b - a < hop:
        return empty, np.full(N_HARM_PROFILE, np.nan)
    power, centres = _frames(x, a, b, hop, HARM_FFT)
    bin_hz = sr / HARM_FFT
    t_ms = (centres - onset) * 1000 / sr
    k = np.clip(np.round(t_ms / HOP_MS).astype(int), 0, len(pitch_midi) - 1)
    f0s = midi_to_hz(pitch_midi[k])
    gate = _gated(power)
    hnr, oe, ratio, count, profiles = [], [], [], [], []
    for row, f0, ok in zip(power, f0s, gate, strict=True):
        if not ok or not np.isfinite(f0) or f0 <= 0:
            continue
        n_h = int(min(MAX_HARM_HZ, sr / 2 - f0) // f0)
        if n_h < 2:
            continue
        h = np.arange(1, n_h + 1)
        half = max(1, int(f0 / 6 / bin_hz))
        centre = np.round(h * f0 / bin_hz).astype(int)
        ph = np.array([_lobe_power(row, c, half) for c in centre])
        mid = np.array(
            [row[max(0, int(c) - 2) : int(c) + 3].sum() for c in np.round((h + 0.5) * f0 / bin_hz)]
        )
        band = slice(int(20 / bin_hz), int(MAX_HARM_HZ / bin_hz))
        harm_band = sum(row[max(0, c - half) : c + half + 1].sum() for c in centre)
        hnr.append(10 * np.log10(ph.sum() / (mid.sum() + 1e-30) + 1e-30))
        odd, even = ph[2::2].sum(), ph[1::2].sum()  # odd: h = 3, 5, ...; even: h = 2, 4, ...
        oe.append(10 * np.log10((odd + 1e-30) / (even + 1e-30)))
        ratio.append(harm_band / (row[band].sum() + 1e-30))
        count.append(float((ph >= ph.max() * 1e-3).sum()))
        prof = np.full(N_HARM_PROFILE, np.nan)
        m = min(N_HARM_PROFILE, len(ph))
        prof[:m] = 10 * np.log10(ph[:m] / (ph[0] + 1e-30) + 1e-30)
        profiles.append(prof)
    if not hnr:
        return empty, np.full(N_HARM_PROFILE, np.nan)
    feats = {
        "harm_hnr_db": float(np.median(hnr)),
        "harm_odd_even_db": float(np.median(oe)),
        "harm_energy_ratio": float(np.median(ratio)),
        "harm_count_minus30db": float(np.median(count)),
    }
    return feats, np.nanmedian(np.vstack(profiles), axis=0)


def _smooth_db(spec_db: np.ndarray, freqs: np.ndarray, octave_frac: float) -> np.ndarray:
    """Median-smooth a dB spectrum over a fractional-octave window (log-spaced resampling)."""
    lo = max(freqs[1], 10.0)
    logf = np.geomspace(lo, freqs[-1], 2048)
    on_log = np.interp(logf, freqs, spec_db)
    per_oct = 2048 / np.log2(freqs[-1] / lo)
    smooth = median_filter(on_log, size=max(3, int(per_oct * octave_frac) | 1), mode="nearest")
    return np.interp(freqs, logf, smooth)


def _harmonic_grid(row: np.ndarray, freqs: np.ndarray) -> tuple[float, np.ndarray, np.ndarray] | None:
    """Harmonic series of a frame, or ``None`` when the frame is not a clean harmonic comb.

    The fundamental starts as the strongest bin between 20 and 250 Hz and is refined by a least-squares
    fit of the harmonics found up to ``COMB_MAX_HZ``. A harmonic is an interior local maximum of its
    search window that stands ``COMB_EVIDENCE_DB`` above the lowest bin of the window. The frame is a
    comb with at least ``COMB_MIN_HARMONICS`` harmonics, the first of them among the first three.

    Returns
    -------
    tuple or None
        ``f0`` in Hz, the present harmonic numbers, and their peak levels in dB.
    """
    low = np.flatnonzero((freqs >= 20.0) & (freqs <= 250.0))
    if len(low) == 0:
        return None
    bin_hz = float(freqs[1])
    logp = np.log(row + 1e-30)

    def refine(k: int) -> float:
        """Sub-bin position (Hz) of the local maximum at bin ``k`` (parabola on the log power)."""
        a, b, d = logp[k - 1], logp[k], logp[k + 1]
        curv = a - 2 * b + d
        return (k + (float(np.clip(0.5 * (a - d) / curv, -1, 1)) if curv < 0 else 0.0)) * bin_hz

    k0 = int(low[np.argmax(row[low])])
    if k0 < 1 or k0 >= len(row) - 1:
        return None
    f0 = refine(k0)
    present: list[int] = []
    level: list[float] = []
    for _ in range(4):  # refine f0 from the harmonics themselves (least squares on h * f0)
        half = max(3, round(0.4 * f0 / bin_hz))
        num = den = 0.0
        present, level = [], []
        for h in range(1, int(min(COMB_MAX_HZ / f0, 48)) + 1):
            c = round(h * f0 / bin_hz)
            lo, hi = c - half, c + half + 1
            if lo < 1 or hi >= len(row):
                break
            win = row[lo:hi]
            i = int(np.argmax(win))
            # an interior local maximum standing 10 dB above the valley of its window is a harmonic
            if i in (0, len(win) - 1) or win[i] < 10 ** (COMB_EVIDENCE_DB / 10) * win.min():
                continue
            num += h * refine(lo + i)
            den += h * h
            present.append(h)
            level.append(10 * np.log10(win[i] + 1e-30))
        if den == 0:
            return None
        f0 = num / den
    if len(present) < COMB_MIN_HARMONICS or present[0] > 3:
        return None
    step = max(1, round(float(np.median(np.diff(present)))))
    keep = [j for j, h in enumerate(present) if (h - present[0]) % step == 0]  # drop leakage maxima
    if len(keep) < COMB_MIN_HARMONICS:
        return None
    return f0, np.asarray(present)[keep], np.asarray(level)[keep]


def _explained_by_harmonics(grid: tuple[float, np.ndarray, np.ndarray], freqs: np.ndarray) -> np.ndarray:
    """Boolean mask of the bins a frame's harmonic series explains (its own partials, not resonances).

    Bins within a quarter of ``f0`` of a harmonic position are explained, for every position of the
    series from its first present harmonic to two steps past the last one (the series step is 1 for a full
    series and 2 when the even harmonics are missing). A present harmonic that stands ``HARM_OUTLIER_DB``
    above the mean of its two neighbours in the series is not explained: something (a bell) emphasises it.
    """
    f0, present, level = grid
    mask = np.zeros(len(freqs), dtype=bool)
    step = max(1, int(np.median(np.diff(present))))
    width = max(2.0 * freqs[1], 0.25 * f0)
    outlier: set[int] = set()
    for j in range(1, len(present) - 1):  # level above the mean of its two neighbours in the series
        if level[j] - 0.5 * (level[j - 1] + level[j + 1]) >= HARM_OUTLIER_DB:
            outlier.add(int(present[j]))
    for h in range(int(present[0]), int(present[-1]) + 2 * step + 1, step):
        if h not in outlier:
            mask |= np.abs(freqs - h * f0) <= width
    return mask


def resonant_peaks_over_time(
    x: np.ndarray, sr: int, onset: int, useful_ms: float
) -> tuple[dict[str, float], np.ndarray]:
    """Strongest spectral-envelope peaks every 25 ms (the "hunted" bells).

    The log spectrum is smoothed over 1/12 octave, peaks are measured against a 1/2-octave median
    baseline. In a frame that is a clean harmonic comb the kick's own partials are not resonances
    (``_explained_by_harmonics``): a peak on a harmonic only counts when that harmonic stands
    ``HARM_OUTLIER_DB`` above its neighbours. A frequency is reported only when it is a peak in at least
    ``MIN_PERSIST_FRAMES`` frames. A narrow bell therefore shows when it sits on or near a harmonic, or
    when the pitch sweep or the click excites it; a bell that falls in the gap of a sparse harmonic
    series (odd harmonics of a symmetric clipper at 100 Hz spacing or more, away from the bell by more
    than its half bandwidth) is not observable in the stationary tail.

    Returns
    -------
    tuple
        Summary (``bell_1_hz`` .. ``bell_3_hz`` most persistent peak frequencies with their mean
        prominence) and an array ``(frames, N_PEAKS_FRAME, 3)`` of ``(t_ms, hz, prominence_db)``.
    """
    hop = int(sr * PEAK_HOP_MS / 1000)
    power, centres = _frames(x, onset, onset + int(useful_ms * sr / 1000), hop, PEAK_FFT)
    freqs = np.fft.rfftfreq(PEAK_FFT, 1 / sr)
    gate = _gated(power)
    table = np.full((len(power), N_PEAKS_FRAME, 3), np.nan)
    band = (freqs >= PEAK_MIN_HZ) & (freqs <= PEAK_MAX_HZ)
    for i, (row, ok) in enumerate(zip(power, gate, strict=True)):
        if not ok:
            continue
        sdb = 10 * np.log10(row + 1e-20)
        env = _smooth_db(sdb, freqs, 1 / 12)
        base = _smooth_db(sdb, freqs, 1 / 2)
        prom = np.where(band, env - base, -np.inf)
        idx, _ = find_peaks(prom, height=PEAK_PROMINENCE_DB, distance=3)
        grid = _harmonic_grid(row, freqs)
        if grid is not None:  # the frame's own partials are not resonances
            idx = idx[~_explained_by_harmonics(grid, freqs)[idx]]
        top = idx[np.argsort(prom[idx])[::-1][:N_PEAKS_FRAME]]
        for j, p in enumerate(top):
            table[i, j] = ((centres[i] - onset) * 1000 / sr, freqs[p], prom[p])
    return _persistent_peaks(table, "bell"), table


def _persistent_peaks(table: np.ndarray, prefix: str, n: int = 3) -> dict[str, float]:
    """Most persistent peak frequencies (1/6-octave histogram weighted by prominence).

    A frequency must be a peak in at least ``MIN_PERSIST_FRAMES`` different frames to be reported, so a
    single noisy frame never produces a "resonance".
    """
    out = {f"{prefix}_{i}_hz": float("nan") for i in range(1, n + 1)}
    out |= {f"{prefix}_{i}_prom_db": float("nan") for i in range(1, n + 1)}
    hz = table[..., 1].ravel()
    prom = table[..., 2].ravel()
    ok = np.isfinite(hz)
    out[f"{prefix}_frames_with_peaks"] = float(np.isfinite(table[:, 0, 1]).mean()) if len(table) else 0.0
    if not ok.any():
        return out
    frame = np.repeat(np.arange(table.shape[0]), table.shape[1])[ok]
    pos = np.round(np.log2(hz[ok] / 100.0) * 6).astype(int)
    used: set[int] = set()
    weights: dict[int, float] = {}
    frames_at: dict[int, set[int]] = {}
    for p, w, f in zip(pos, prom[ok], frame, strict=True):
        weights[p] = weights.get(p, 0.0) + w
        frames_at.setdefault(int(p), set()).add(int(f))
    rank = 1
    for p, _ in sorted(weights.items(), key=lambda kv: -kv[1]):
        if rank > n:
            break
        if any(abs(p - q) <= 1 for q in used) or len(frames_at[int(p)]) < MIN_PERSIST_FRAMES:
            continue
        used.add(p)
        sel = pos == p
        out[f"{prefix}_{rank}_hz"] = float(np.exp(np.mean(np.log(hz[ok][sel]))))
        out[f"{prefix}_{rank}_prom_db"] = float(np.mean(prom[ok][sel]))
        rank += 1
    return out


def residual_ltas(
    x: np.ndarray, sr: int, onset: int, pitch_midi: np.ndarray, start_ms: float, useful_ms: float
) -> tuple[np.ndarray, np.ndarray, bool]:
    """Long-term average spectrum of the tail with harmonics removed (dB, ``HARM_FFT`` bins).

    Bins within ``f0 / 6`` of each harmonic are replaced by linear interpolation (in dB) from
    their neighbours, frame by frame, before averaging. Frames without pitch are used as is.

    Returns
    -------
    tuple
        Frequencies, residual LTAS in dB, and whether any harmonic removal happened.
    """
    hop = int(sr * HARM_HOP_MS / 1000)
    a = onset + int(start_ms * sr / 1000)
    b = max(a + 1, onset + int(useful_ms * sr / 1000))
    power, centres = _frames(x, a, b, hop, HARM_FFT)
    freqs = np.fft.rfftfreq(HARM_FFT, 1 / sr)
    bin_hz = freqs[1]
    k = np.clip(np.round((centres - onset) * 1000 / sr / HOP_MS).astype(int), 0, max(len(pitch_midi) - 1, 0))
    f0s = midi_to_hz(pitch_midi[k]) if len(pitch_midi) else np.full(len(centres), np.nan)
    gate = _gated(power)
    acc = np.zeros(len(freqs))
    removed = False
    n = 0
    for row, f0, ok in zip(power, f0s, gate, strict=True):
        if not ok:
            continue
        sdb = 10 * np.log10(row + 1e-20)
        if np.isfinite(f0) and f0 > 0:
            mask = np.zeros(len(freqs), dtype=bool)
            half = max(HARM_MASK_BINS, int(f0 / 6 / bin_hz))  # a Hann main lobe is +-2 bins
            for c in np.round(np.arange(f0, sr / 2, f0) / bin_hz).astype(int):
                mask[max(0, c - half) : c + half + 1] = True
            if (~mask).sum() > 4:
                sdb[mask] = np.interp(np.flatnonzero(mask), np.flatnonzero(~mask), sdb[~mask])
                removed = True
        acc += 10 ** (sdb / 10)
        n += 1
    ltas = 10 * np.log10(acc / max(n, 1) + 1e-20)
    return freqs, ltas, removed


def resonance_features(freqs: np.ndarray, ltas_db: np.ndarray, removed: bool) -> dict[str, float]:
    """Peaks of the residual LTAS (prominence over a 1/3-octave median) between 80 Hz and 12 kHz."""
    base = _smooth_db(ltas_db, freqs, 1 / 3)
    env = _smooth_db(ltas_db, freqs, 1 / 24)
    band = (freqs >= RES_MIN_HZ) & (freqs <= RES_MAX_HZ)
    prom = np.where(band, env - base, -np.inf)
    idx, _ = find_peaks(prom, height=3.0, distance=3)
    top = idx[np.argsort(prom[idx])[::-1][:3]]
    out: dict[str, float] = {
        "res_harmonics_removed": float(removed),
        "res_peak_count_6db": float((prom[idx] >= 6).sum()),
    }
    for i in range(3):
        out[f"res_peak_{i + 1}_hz"] = float(freqs[top[i]]) if i < len(top) else float("nan")
        out[f"res_peak_{i + 1}_prom_db"] = float(prom[top[i]]) if i < len(top) else float("nan")
    return out


def comb_features(freqs: np.ndarray, ltas_db: np.ndarray, f0_hz: float) -> dict[str, float]:
    """Comb-notch spacing from the cepstrum of the (harmonic-removed) log spectrum.

    The log spectrum between 100 Hz and 8 kHz is detrended (1/3-octave median) and Fourier
    transformed along frequency; a comb with delay ``D`` gives a peak at quefrency ``D``.
    """
    nan = float("nan")
    none = {"comb_delay_ms": nan, "comb_spacing_hz": nan, "comb_strength": nan, "comb_delay_x_f0": nan}
    band = (freqs >= COMB_BAND[0]) & (freqs <= COMB_BAND[1])
    if band.sum() < 16:
        return none
    detr = ltas_db - _smooth_db(ltas_db, freqs, 1 / 3)
    seg = detr[band] * np.hanning(band.sum())
    bin_hz = freqs[1]
    nfft = 1 << int(np.ceil(np.log2(len(seg) * 4)))
    ceps = np.abs(np.fft.rfft(seg, n=nfft))
    quef_ms = np.arange(len(ceps)) / (nfft * bin_hz) * 1000
    sel = (quef_ms >= COMB_MIN_MS) & (quef_ms <= COMB_MAX_MS)
    if not sel.any():
        return none
    i = np.flatnonzero(sel)[int(np.argmax(ceps[sel]))]
    strength = float(ceps[i] / (np.median(ceps[sel]) + 1e-12))
    shift = 0.0
    if 0 < i < len(ceps) - 1:  # parabolic interpolation of the peak between quefrency bins
        den = ceps[i - 1] - 2 * ceps[i] + ceps[i + 1]
        shift = float(np.clip(0.5 * (ceps[i - 1] - ceps[i + 1]) / den, -0.5, 0.5)) if den < 0 else 0.0
    delay = float(quef_ms[i] + shift * (quef_ms[1] - quef_ms[0]))
    return {
        "comb_delay_ms": delay,
        "comb_spacing_hz": 1000.0 / delay,
        "comb_strength": strength,
        "comb_delay_x_f0": delay * f0_hz / 1000.0 if np.isfinite(f0_hz) else nan,
    }


def mel_image(x: np.ndarray, sr: int, onset: int) -> np.ndarray:
    """Onset-aligned log-mel image (48 bands, 0 to 1 s at 10 ms) as uint8 (0.5 dB steps, 0 = -96 dB).

    Normalised to the image maximum, so it shows shape, not loudness.
    """
    hop = int(sr * MEL_HOP_MS / 1000)
    n = int(MEL_SPAN_MS / MEL_HOP_MS)
    power, _ = _frames(x, onset, onset + n * hop, hop, MEL_FFT)
    power = power[:n]
    fb = _mel_basis(sr)
    mel = power @ fb.T
    mdb = 10 * np.log10(mel + 1e-20)
    mdb -= mdb.max()
    return np.clip(np.round((mdb + 96.0) * 2), 0, 192).astype(np.uint8)


_MEL_CACHE: dict[int, np.ndarray] = {}


def _mel_basis(sr: int) -> np.ndarray:
    if sr not in _MEL_CACHE:
        import librosa

        _MEL_CACHE[sr] = librosa.filters.mel(
            sr=sr, n_fft=MEL_FFT, n_mels=MEL_BANDS, fmin=MEL_FMIN, fmax=MEL_FMAX
        )
    return _MEL_CACHE[sr]
