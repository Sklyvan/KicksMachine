"""Spectrum over time, harmonic structure and resonance features (BRIEF 5.4 and 5.5)."""

from __future__ import annotations

import itertools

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
PERSIST_HALF_OCT = 1 / 12
PERSIST_APART_OCT = 1 / 4
BELL_MIN_PARTIALS = 6
BELL_FIT_SPAN = 3
BELL_CANDIDATE_DB = 2.0
BELL_RING = 5
BELL_MAX_TRIES = 6
BELL_MIN_EXPLAINED = 0.5
BELL_Q_GRID = np.geomspace(2.0, 40.0, 14)
BELL_GAIN_GRID_DB = np.arange(3.0, 30.5, 1.0)
BELL_FC_STEPS = 64
BELL_REFITS = 3
HARM_MASK_BINS = 2
RES_MIN_HZ = 80.0
RES_MAX_HZ = 12000.0
COMB_MIN_MS, COMB_MAX_MS = 0.5, 25.0
COMB_BAND = (100.0, 8000.0)
COMB_LIFTER_REL = 0.04
COMB_LIFTER_MS = 0.3
COMB_MIN_RIPPLE_DB = 2.25
COMB_MIN_TAIL_FRAMES = 4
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
            # below 4 bins the window of the fundamental would reach DC: it is cut at the first bin
            lo, hi = max(1, c - half), c + half + 1
            if hi >= len(row):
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


def _bell_db(f: np.ndarray, fc: np.ndarray, gain_db: np.ndarray, q: np.ndarray) -> np.ndarray:
    """Magnitude response in dB at ``f`` of a second-order peaking bell (centre, gain in dB, Q).

    ``|H|^2 = (u^2 + A^2) / (u^2 + A^-2)`` with ``u = Q * (f / fc - fc / f)`` and ``A^2 = 10^(gain / 20)``:
    the analogue prototype of the usual peaking equaliser. The arguments broadcast.
    """
    a2 = 10 ** (gain_db / 20)
    u2 = ((f / fc - fc / f) * q) ** 2
    return 10 * np.log10((u2 + a2) / (u2 + 1 / a2))


def _local_trend(log_f: np.ndarray, level_db: np.ndarray, j: int, skip_core: bool) -> np.ndarray | None:
    """Smooth trend of the partial levels around partial ``j`` (dB, on all partials).

    Least-squares fit of ``a + b * log(f) + c * f`` to the ``BELL_RING`` partials on either side of
    ``j``: a power law times an exponential in frequency. It holds the two shapes a kick's partial
    envelope takes, exactly: ``1 / h`` (saw, square, hard clipping: a line in log frequency) and an
    exponential fall (soft clipping: a line in frequency). A polynomial in log frequency does not
    (it is 3 to 5 dB off on the low partials of a soft clipper). With ``skip_core`` the partial
    itself and its two neighbours are left out of the fit, so a bell that lifts them does not lift
    the trend.

    Returns
    -------
    numpy.ndarray or None
        The trend, or ``None`` when fewer than five partials or only one side of ``j`` support it.
    """
    idx = np.arange(max(0, j - BELL_RING), min(len(level_db), j + BELL_RING + 1))
    if skip_core:
        idx = idx[np.abs(idx - j) > 1]
    if len(idx) < 5 or idx[0] >= j or idx[-1] <= j:
        return None
    basis = np.column_stack([np.ones(len(log_f)), log_f - log_f[j], 2.0 ** (log_f - log_f[j])])
    coef, *_ = np.linalg.lstsq(basis[idx], level_db[idx], rcond=None)
    return basis @ coef


def _bell_models(fh: np.ndarray, j: int) -> tuple[np.ndarray, np.ndarray, np.ndarray, slice]:
    """Candidate bells around partial ``j``, sampled at the partials of its fit span.

    The centre runs between the two neighbours of ``j``; Q and gain run over ``BELL_Q_GRID`` and
    ``BELL_GAIN_GRID_DB``. Q is capped at twice the centre over the local partial spacing: a bell
    narrower than half the spacing would sit between two partials unseen, with a gain the data
    cannot bound.

    Returns
    -------
    tuple
        The centres in Hz, the responses in dB with shape ``(centre, Q, gain, partial)``, the mask
        ``(centre, Q)`` of the bells above the Q cap, and the slice of the ``BELL_FIT_SPAN`` partials
        on either side of ``j``.
    """
    span = slice(max(0, j - BELL_FIT_SPAN), min(len(fh), j + BELL_FIT_SPAN + 1))
    fc = np.geomspace(fh[j - 1], fh[j + 1], BELL_FC_STEPS + 2)[1:-1]
    model = _bell_db(
        fh[span][None, None, None, :],
        fc[:, None, None, None],
        BELL_GAIN_GRID_DB[None, None, :, None],
        BELL_Q_GRID[None, :, None, None],
    )
    spacing = 0.5 * (fh[j + 1] - fh[j - 1])
    too_narrow = BELL_Q_GRID[None, :] > np.maximum(2.0 * fc[:, None] / spacing, BELL_Q_GRID[0])
    return fc, model, too_narrow, span


def _fit_bell(
    models: tuple[np.ndarray, np.ndarray, np.ndarray, slice], res: np.ndarray
) -> tuple[float, float, float, float]:
    """Best bell of ``_bell_models`` for the partial residual ``res`` (least squares on its span).

    Returns
    -------
    tuple
        Centre in Hz, gain in dB, Q, and the share of the squared residual in the span it explains.
    """
    fc, model, too_narrow, span = models
    sse = ((model - res[span]) ** 2).sum(axis=-1)
    sse = np.where(too_narrow[:, :, None], np.inf, sse)
    a, b, c = np.unravel_index(int(np.argmin(sse)), sse.shape)
    explained = 1.0 - float(sse[a, b, c]) / (float((res[span] ** 2).sum()) + 1e-12)
    return float(fc[a]), float(BELL_GAIN_GRID_DB[c]), float(BELL_Q_GRID[b]), explained


def _envelope_bells(
    row: np.ndarray, freqs: np.ndarray, grid: tuple[float, np.ndarray, np.ndarray]
) -> list[tuple[float, float]]:
    """Bells read from the partial envelope of a clean harmonic frame: ``(centre_hz, gain_db)``.

    In a stationary harmonic frame the spectrum only exists at the partials, so a bell shows as a
    bump in the partial levels and nowhere else. A bell between two partials lifts both, and its
    centre is not the strongest partial. Around a partial the levels (main-lobe sums) are modelled as
    a smooth local trend (``_local_trend``) plus a peaking bell (``_bell_models``, ``_fit_bell``):

    1. Candidates are the partials that stand ``BELL_CANDIDATE_DB`` or more above the trend of their
       surroundings (the trend fitted without the partial and its two neighbours), highest first,
       with at least two partials on either side.
    2. A bell is fitted to what stands out, then trend and bell are fitted in turns
       ``BELL_REFITS`` times, the trend to the levels without the bell and the bell to the levels
       without the trend, so the skirts of the bell do not end up in the trend.
    3. The bell is reported when its gain reaches ``HARM_OUTLIER_DB`` (the level an emphasised
       partial must stand out by) and it explains ``BELL_MIN_EXPLAINED`` of the squared residual of
       its span. It is then taken out of the levels before the next candidate is looked for, up to
       ``N_PEAKS_FRAME`` bells and ``BELL_MAX_TRIES`` candidates a frame.
    """
    f0, present, _ = grid
    n = len(present)
    if n < BELL_MIN_PARTIALS:
        return []
    bin_hz = float(freqs[1])
    fh = present * f0
    log_f = np.log2(fh)
    half = max(2, int(0.25 * f0 / bin_hz))
    centre = np.round(fh / bin_hz).astype(int)
    level = 10 * np.log10(np.array([_lobe_power(row, int(c), half) for c in centre]) + 1e-30)
    bells: list[tuple[float, float]] = []
    tried: list[int] = []
    for _ in range(BELL_MAX_TRIES):
        if len(bells) == N_PEAKS_FRAME:
            break
        excess = np.full(n, -np.inf)
        for j in range(2, n - 2):
            trend = _local_trend(log_f, level, j, skip_core=True)
            if trend is not None:
                excess[j] = level[j] - trend[j]
        cand = [
            j
            for j in range(2, n - 2)
            if excess[j] >= BELL_CANDIDATE_DB
            and excess[j] >= excess[j - 1]
            and excess[j] >= excess[j + 1]
            and not any(abs(j - k) <= 1 for k in tried)
        ]
        if not cand:
            break
        j = max(cand, key=lambda k: excess[k])
        tried.append(j)
        models = _bell_models(fh, j)
        trend = _local_trend(log_f, level, j, skip_core=True)
        fc, gain, q, explained = _fit_bell(models, level - trend)
        for _ in range(BELL_REFITS):
            trend = _local_trend(log_f, level - _bell_db(fh, fc, gain, q), j, skip_core=False)
            fc, gain, q, explained = _fit_bell(models, level - trend)
        if gain >= HARM_OUTLIER_DB and explained >= BELL_MIN_EXPLAINED:
            level = level - _bell_db(fh, fc, gain, q)
            if PEAK_MIN_HZ <= fc <= PEAK_MAX_HZ:
                bells.append((fc, gain))
    return bells


def _series_run(present: np.ndarray) -> tuple[int, int]:
    """Longest stretch of partials without a gap that starts at one of the first three found.

    The stretch need not start at the very first partial: when the partials are about four bins
    apart, the second or third one can hide under the skirt of its stronger lower neighbour and is
    then not found, while the series above it is complete.

    Returns
    -------
    tuple
        Index into ``present`` of the first partial of the stretch, and the number of partials in it.
    """
    if len(present) < 2:
        return 0, len(present)
    step = max(1, int(np.median(np.diff(present))))
    edges = np.concatenate([[0], np.flatnonzero(np.diff(present) != step) + 1, [len(present)]])
    start, length = 0, 0
    for a, b in itertools.pairwise(edges):
        if a <= 2 and b - a > length:
            start, length = int(a), int(b - a)
    return start, length


def _series_envelope(row: np.ndarray, freqs: np.ndarray, f0: float, first: int, step: int) -> np.ndarray:
    """Spectrum of a harmonic frame without its lines: the strongest peak of each series cell, joined.

    The frequency axis is cut into cells one series spacing wide, centred on the series positions
    ``(first + k * step) * f0`` up to the top of the spectrum. Each cell gives one node: the frequency
    of its strongest bin and that peak's main-lobe power. In a clean series the node is the partial;
    a component between the partials replaces it only when it is the stronger of the two. The nodes
    are joined by straight lines in dB. Unlike the line spectrum itself, this curve has no ripple at
    the series spacing for a fractional-octave median to read as peaks.

    Returns
    -------
    numpy.ndarray
        The envelope in dB on ``freqs``.
    """
    bin_hz = float(freqs[1])
    spacing = step * f0
    node_hz: list[float] = []
    node_db: list[float] = []
    h = first
    while True:
        lo = max(1, int(np.ceil((h * f0 - 0.5 * spacing) / bin_hz)))
        hi = int(np.ceil((h * f0 + 0.5 * spacing) / bin_hz))
        if hi > len(row) - 2:
            break
        if hi > lo:
            i = lo + int(np.argmax(row[lo:hi]))
            node_hz.append(float(freqs[i]))
            node_db.append(10 * np.log10(float(row[max(0, i - 2) : i + 3].sum()) + 1e-30))
        h += step
    if not node_hz:
        return 10 * np.log10(row + 1e-20)
    return np.interp(freqs, node_hz, node_db)


def _stationary_frame_peaks(
    row: np.ndarray, freqs: np.ndarray, grid: tuple[float, np.ndarray, np.ndarray], band: np.ndarray
) -> list[tuple[float, float]]:
    """Resonant peaks ``(hz, prominence_db)`` of a frame whose harmonic series ``grid`` has no gap.

    Three readings, none of which can take the series itself for a resonance:

    - the partial envelope of the unbroken run, fitted with a bell (``_envelope_bells``): a bell
      that lifts partials, located between them when it lifts two;
    - the second partial, which has no two partials below it for the fit, by the simpler rule: it
      is a peak when it stands ``HARM_OUTLIER_DB`` above the mean of its two neighbours;
    - the fractional-octave peak search on the line-free envelope (``_series_envelope``), for
      whatever is not a partial of the run: components between the partials that are stronger than
      them, and everything above the run. Peaks on the partials of the run, up to its third from
      last, are left to the two readings above.
    """
    f0, present, _ = grid
    step = max(1, int(np.median(np.diff(present))))
    bin_hz = float(freqs[1])
    env_db = _series_envelope(row, freqs, f0, int(present[0]), step)
    prom = np.where(band, _smooth_db(env_db, freqs, 1 / 12) - _smooth_db(env_db, freqs, 1 / 2), -np.inf)
    idx, _ = find_peaks(prom, height=PEAK_PROMINENCE_DB, distance=3)
    covered = np.zeros(len(freqs), dtype=bool)
    width = max(2.0 * bin_hz, 0.25 * f0)
    for h in present[:-2]:
        covered |= np.abs(freqs - h * f0) <= width
    found = [(float(freqs[p]), float(prom[p])) for p in idx[~covered[idx]]]
    found += _envelope_bells(row, freqs, grid)
    half = max(2, int(0.25 * f0 / bin_hz))
    low = [10 * np.log10(_lobe_power(row, round(h * f0 / bin_hz), half) + 1e-30) for h in present[:3]]
    excess = low[1] - 0.5 * (low[0] + low[2])
    if excess >= HARM_OUTLIER_DB and PEAK_MIN_HZ <= present[1] * f0 <= PEAK_MAX_HZ:
        found.append((float(present[1] * f0), float(excess)))
    return found


def resonant_peaks_over_time(
    x: np.ndarray, sr: int, onset: int, useful_ms: float
) -> tuple[dict[str, float], np.ndarray]:
    """Strongest spectral-envelope peaks every 25 ms (the "hunted" bells).

    The log spectrum is smoothed over 1/12 octave, peaks are measured against a 1/2-octave median
    baseline. A frame with a harmonic series is treated by what the series allows:

    - Unbroken series of ``BELL_MIN_PARTIALS`` partials or more, starting at one of the first three
      partials found (``_series_run``; the stationary tail): the kick's own partials are not
      resonances, and neither is the ripple that a line spectrum leaves in a median smoothing. The
      peaks come from ``_stationary_frame_peaks``: a bell fitted to the partial envelope (so a bell
      between two partials is located between them, not at the stronger one), and the peak search on
      the line-free envelope of the frame.
    - Series with gaps or few partials (the sweep, and a full series whose partials are less than
      about four bins apart, below about 47 Hz at 48 kHz): the partials are masked
      (``_explained_by_harmonics``) except one that stands ``HARM_OUTLIER_DB`` above its neighbours.

    A frequency is reported only when it is a peak in at least ``MIN_PERSIST_FRAMES`` frames.

    A bell whose bandwidth holds no partial of the stationary tail (a narrow bell in the gap of a
    sparse series) lifts the neighbouring partials by less than ``HARM_OUTLIER_DB`` and is then only
    seen through the pitch sweep and the click, in the frames before the tail is stationary.

    Returns
    -------
    tuple
        Summary (``bell_1_hz`` .. ``bell_3_hz`` most persistent peak frequencies with their mean
        prominence) and an array ``(frames, N_PEAKS_FRAME, 3)`` of ``(t_ms, hz, prominence_db)``.
    """
    hop = int(sr * PEAK_HOP_MS / 1000)
    # the frame is 85 ms at any sample rate (PEAK_FFT at 48 kHz): a shorter one does not resolve the partials
    nfft = int(2 ** round(np.log2(PEAK_FFT * sr / 48000.0)))
    power, centres = _frames(x, onset, onset + int(useful_ms * sr / 1000), hop, nfft)
    freqs = np.fft.rfftfreq(nfft, 1 / sr)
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
        grid = _harmonic_grid(row, freqs)
        start, run = _series_run(grid[1]) if grid is not None else (0, 0)
        if grid is not None and run >= BELL_MIN_PARTIALS:
            unbroken = (grid[0], grid[1][start : start + run], grid[2][start : start + run])
            found = _stationary_frame_peaks(row, freqs, unbroken, band)
        else:
            idx, _ = find_peaks(prom, height=PEAK_PROMINENCE_DB, distance=3)
            if grid is not None:  # the frame's own partials are not resonances
                idx = idx[~_explained_by_harmonics(grid, freqs)[idx]]
            found = [(float(freqs[p]), float(prom[p])) for p in idx]
        for j, (hz, prominence) in enumerate(_distinct_peaks(found)[:N_PEAKS_FRAME]):
            table[i, j] = ((centres[i] - onset) * 1000 / sr, hz, prominence)
    return _persistent_peaks(table, "bell"), table


def _distinct_peaks(found: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """Peaks of one frame by falling prominence, one for each bump.

    One bump often gives several maxima a few bins apart. Counted separately they would fill the
    ``N_PEAKS_FRAME`` places of the frame with one resonance and push a second one out, so a peak
    within ``PERSIST_HALF_OCT`` of a stronger one that is kept is dropped.
    """
    kept: list[tuple[float, float]] = []
    for hz, prominence in sorted(found, key=lambda peak: -peak[1]):
        if all(abs(np.log2(hz / other)) > PERSIST_HALF_OCT for other, _ in kept):
            kept.append((hz, prominence))
    return kept


def _persistent_peaks(table: np.ndarray, prefix: str, n: int = 3) -> dict[str, float]:
    """Most persistent peak frequencies (clusters 1/6 octave wide, weighted by prominence).

    Peaks from all frames are clustered on a log-frequency axis: the strongest cluster is the set of
    peaks within ``PERSIST_HALF_OCT`` of the peak whose neighbourhood carries the most prominence,
    then the next one among the peaks that are left. The clusters have no fixed edges, so two
    observations of one resonance a few percent apart always count together. A cluster must hold
    peaks from at least ``MIN_PERSIST_FRAMES`` different frames to be reported, so a single noisy
    frame never produces a "resonance", and reported clusters are more than ``PERSIST_APART_OCT``
    apart. The reported frequency is the geometric mean of the cluster.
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
    log_hz = np.log2(hz[ok])
    weight = prom[ok]
    near = np.abs(log_hz[:, None] - log_hz[None, :]) <= PERSIST_HALF_OCT
    left = np.ones(len(log_hz), dtype=bool)
    rank = 1
    while rank <= n and left.any():
        score = np.where(left, (near & left[None, :]) @ weight, -np.inf)
        centre = int(np.argmax(score))
        members = near[centre] & left
        left &= ~members
        if len(set(frame[members].tolist())) < MIN_PERSIST_FRAMES:
            continue
        out[f"{prefix}_{rank}_hz"] = float(2 ** np.mean(log_hz[members]))
        out[f"{prefix}_{rank}_prom_db"] = float(np.mean(weight[members]))
        left &= np.abs(log_hz - log_hz[centre]) > PERSIST_APART_OCT
        rank += 1
    return out


def residual_ltas(
    x: np.ndarray,
    sr: int,
    onset: int,
    pitch_midi: np.ndarray,
    start_ms: float,
    useful_ms: float,
    *,
    tail_only: bool = False,
) -> tuple[np.ndarray, np.ndarray, bool]:
    """Long-term average spectrum of the tail with harmonics removed (dB, ``HARM_FFT`` bins).

    Bins within ``f0 / 6`` of each harmonic are replaced by linear interpolation (in dB) from
    their neighbours, frame by frame, before averaging. Frames without pitch are used as is.

    The frames are centred from ``start_ms`` on, so the first ones reach half a frame back (85 ms at
    48 kHz), over the click and the pitch sweep. In a tail with no noise of its own that transient
    is all the residual holds, and its rippled spectrum can then read as a comb or a resonance.

    With ``tail_only`` the average keeps only the frames whose window begins at ``start_ms`` or
    later (centred half a frame after it), so the click and the sweep are left out. A tail too short
    for ``COMB_MIN_TAIL_FRAMES`` such frames keeps its last ``COMB_MIN_TAIL_FRAMES`` frames, and all
    frames when none of those passes the energy gate. The comb is read from this spectrum; the
    residual peaks are read from the default one.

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
    if tail_only:
        inside = centres >= max(a, min(a + HARM_FFT // 2, b - COMB_MIN_TAIL_FRAMES * hop))
        if (gate & inside).any():
            gate = gate & inside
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

    Two rules keep the kick's own harmonic series from reading as a comb:

    - Quefrencies within ``COMB_LIFTER_REL`` (at least ``COMB_LIFTER_MS``) of ``k / (2 * f0)`` are
      liftered out. What the harmonic removal leaves of a harmonic series is periodic in frequency
      with period ``f0`` (all harmonics) or ``2 * f0`` (odd harmonics only), so it lives exactly there.
    - A comb is reported only when the ripple it explains in the log spectrum has an amplitude of
      ``COMB_MIN_RIPPLE_DB`` or more (the cepstral peak scaled to the amplitude in dB of a cosine
      over the band; a feedforward comb of gain ``g`` gives about ``8.7 * g`` dB). Below that
      ``comb_delay_ms``, ``comb_spacing_hz`` and ``comb_delay_x_f0`` are NaN: no comb.

    ``comb_strength`` (peak over the median of the searched quefrencies) is always reported when the
    band has enough bins; it is a relative figure and is not the detection rule.
    """
    nan = float("nan")
    none = {"comb_delay_ms": nan, "comb_spacing_hz": nan, "comb_strength": nan, "comb_delay_x_f0": nan}
    band = (freqs >= COMB_BAND[0]) & (freqs <= COMB_BAND[1])
    if band.sum() < 16:
        return none
    detr = ltas_db - _smooth_db(ltas_db, freqs, 1 / 3)
    n_band = int(band.sum())
    seg = detr[band] * np.hanning(n_band)
    bin_hz = freqs[1]
    nfft = 1 << int(np.ceil(np.log2(len(seg) * 4)))
    ceps = np.abs(np.fft.rfft(seg, n=nfft))
    quef_ms = np.arange(len(ceps)) / (nfft * bin_hz) * 1000
    sel = (quef_ms >= COMB_MIN_MS) & (quef_ms <= COMB_MAX_MS)
    if np.isfinite(f0_hz) and f0_hz > 0:  # lifter: the harmonic series is not a comb
        period_ms = 1000.0 / (2.0 * f0_hz)
        k = np.round(quef_ms / period_ms)
        near = np.abs(quef_ms - k * period_ms) <= np.maximum(COMB_LIFTER_REL * quef_ms, COMB_LIFTER_MS)
        sel &= ~((k >= 1) & near)
    if not sel.any():
        return none
    i = np.flatnonzero(sel)[int(np.argmax(ceps[sel]))]
    strength = float(ceps[i] / (np.median(ceps[sel]) + 1e-12))
    ripple_db = float(ceps[i]) * 4.0 / n_band  # a cosine of amplitude A under a Hann window sums to A n / 4
    if not np.isfinite(ripple_db) or ripple_db < COMB_MIN_RIPPLE_DB:
        return none | {"comb_strength": strength}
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
