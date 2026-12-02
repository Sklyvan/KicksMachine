"""Pitch curve by three-way consensus (BRIEF 5.3).

Trackers, all on a common 5 ms grid starting at the onset:

1. pYIN (librosa) on a 1 kHz low-passed copy resampled to 8 kHz.
2. Subharmonic summation (SHS) on a 16 kHz STFT (128 ms Hann, zero padded), refined by
   interpolated harmonic peaks.
3. PESTO (neural, CPU). PESTO's pitch range starts at 27.5 Hz, too high for kick tails, so the
   signal is presented at a virtual sample rate four times lower (every pitch looks four
   times higher, the model hop is exactly 20 samples) and the result is divided back.
   Above ``PESTO_MAX_HZ`` PESTO abstains.

A frame is accepted when at least two trackers are voiced and every voiced tracker agrees within
50 cents (without PESTO: both classical trackers voiced and within 25 cents). The first 5 to 30 ms
(tok/punch) are never tracked. A stretched-exponential envelope (start, end, time constant,
curvature) is fitted on accepted frames in semitones and extrapolated back to the onset.
"""

from __future__ import annotations

import logging
import warnings
from dataclasses import dataclass
from functools import lru_cache
from typing import Any

import librosa
import numpy as np
import scipy.sparse as sp
import soxr
from scipy.optimize import least_squares
from scipy.signal import butter, sosfiltfilt

LOG = logging.getLogger("kicklab.pitch")

HOP_MS = 5.0
FMIN, FMAX = 30.0, 1000.0
AGREE_CENTS = 50.0
AGREE_CENTS_TWO_WAY = 25.0
SKIP_MIN_MS, SKIP_MAX_MS = 5.0, 30.0
ENERGY_GATE_DB = -50.0
SHORT_FMIN = 70.0
SHORT_PREFER_HZ = 100.0
PYIN_SR = 8000
PYIN_FRAME = 1024
PYIN_LOWPASS_HZ = 1000.0
PYIN_VOICED_PROB = 0.05  # the HMM voicing decision does the work; consensus guards the rest
SHS_SR = 16000
SHS_WIN = 2048
SHS_NFFT = 8192
SHS_FMAX_HARM = 5000.0
SHS_MAX_HARM = 20
SHS_WEIGHT = 0.84
SHS_CENTS_STEP = 5.0
SHS_CONTRAST_DB = 12.0
SHS_CONTRAST_HARM = 10
PESTO_FACTOR = (
    4  # model hop is exactly 20 samples at 16 kHz (5 ms real); sine bias <= ~20 cents, 33 to 400 Hz
)
PESTO_MAX_HZ = 450.0
PESTO_CONF = 0.5
PESTO_MIN_SAMPLES = 4200  # the model reflect-pads 2048 samples on each side
FIT_MIN_FRAMES = 6
FIT_MAX_TAU_MS = 1000.0
FIT_SETTLE_SLACK_MS = 50.0
FIT_END_TOL_ST = 1.0
ZC_LOWPASS_HZ = 1200.0
ZC_HYSTERESIS = 0.1
SWEEP_MAX_STEP_ST = 2.5
SWEEP_MAX_FALL_ST = 0.3
SWEEP_CONFIDENCE = 0.5
SWEEP_ANCHOR_SEARCH = 10
SEMITONE_CENTS = 100.0


def hz_to_midi(f: np.ndarray | float) -> np.ndarray:
    """Frequency to fractional MIDI note (A4 = 69 = 440 Hz); NaN for non-positive input."""
    f = np.asarray(f, dtype=np.float64)
    with np.errstate(divide="ignore", invalid="ignore"):
        return np.where(f > 0, 69.0 + 12.0 * np.log2(f / 440.0), np.nan)


def midi_to_hz(m: np.ndarray | float) -> np.ndarray:
    """Fractional MIDI note to frequency."""
    return 440.0 * 2.0 ** ((np.asarray(m, dtype=np.float64) - 69.0) / 12.0)


def grid(n_frames: int) -> np.ndarray:
    """Frame times in ms after the onset."""
    return np.arange(n_frames) * HOP_MS


# --------------------------------------------------------------------------- pYIN


def track_pyin(x: np.ndarray, sr: int, n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    """pYIN on a 1 kHz low-passed copy; returns ``(f0, voiced probability)`` per grid frame.

    Two passes: a 128 ms frame for the low tail and a 32 ms frame (pitch at least ``SHORT_FMIN``)
    for the faster, higher start of the drop. The short pass wins where it finds at least
    ``SHORT_PREFER_HZ``.
    """
    sos = butter(8, PYIN_LOWPASS_HZ, btype="low", fs=sr, output="sos")
    low = sosfiltfilt(sos, x)
    y = soxr.resample(low.astype(np.float32), sr, PYIN_SR, quality="HQ").astype(np.float64)
    hop = int(PYIN_SR * HOP_MS / 1000)
    y = np.concatenate([y, np.zeros(max(0, n_frames * hop - len(y)))])
    passes = []
    for frame, fmin in ((PYIN_FRAME, FMIN), (PYIN_FRAME // 4, SHORT_FMIN)):
        f0, _, prob = librosa.pyin(
            y,
            fmin=fmin,
            fmax=FMAX,
            sr=PYIN_SR,
            frame_length=frame,
            hop_length=hop,
            center=True,
            fill_na=np.nan,
        )
        f0, prob = _fit_len(f0, n_frames), _fit_len(prob, n_frames, 0.0)
        passes.append((np.where(prob >= PYIN_VOICED_PROB, f0, np.nan), prob))
    return _merge_passes(passes[0], passes[1])


def _merge_passes(
    long: tuple[np.ndarray, np.ndarray], short: tuple[np.ndarray, np.ndarray]
) -> tuple[np.ndarray, np.ndarray]:
    """Prefer the short-window estimate where it is voiced and at least ``SHORT_PREFER_HZ``."""
    use_short = np.isfinite(short[0]) & (np.nan_to_num(short[0]) >= SHORT_PREFER_HZ)
    return np.where(use_short, short[0], long[0]), np.where(use_short, short[1], long[1])


def _fit_len(a: np.ndarray, n: int, fill: float = np.nan) -> np.ndarray:
    a = np.asarray(a, dtype=np.float64)[:n]
    return np.concatenate([a, np.full(n - len(a), fill)])


# --------------------------------------------------------------------------- SHS


@lru_cache(maxsize=2)
def _shs_matrix() -> tuple[sp.csr_matrix, np.ndarray, int]:
    """Sparse interpolation matrix mapping spectrum bins to SHS salience per candidate f0."""
    n_cand = int(np.floor(1200 * np.log2(FMAX / FMIN) / SHS_CENTS_STEP)) + 1
    cands = FMIN * 2.0 ** (np.arange(n_cand) * SHS_CENTS_STEP / 1200)
    bin_hz = SHS_SR / SHS_NFFT
    n_bins = int(SHS_FMAX_HARM / bin_hz) + 2
    rows, cols, vals = [], [], []
    for c, f0 in enumerate(cands):
        harmonics = np.arange(1, min(SHS_MAX_HARM, int(SHS_FMAX_HARM // f0)) + 1)
        pos = harmonics * f0 / bin_hz
        lo = np.floor(pos).astype(int)
        frac = pos - lo
        w = SHS_WEIGHT ** (harmonics - 1)
        rows += [*lo, *(lo + 1)]
        cols += [c] * (2 * len(harmonics))
        vals += [*(w * (1 - frac)), *(w * frac)]
    mat = sp.csr_matrix((vals, (rows, cols)), shape=(n_bins, n_cand))
    return mat, cands, n_bins


def _stft_frames(y: np.ndarray, hop: int, n_frames: int, win: int, nfft: int) -> np.ndarray:
    """Magnitude STFT with frames centred at ``k * hop`` (zero padded), shape ``(n_frames, bins)``."""
    pad = np.concatenate([np.zeros(win // 2), y, np.zeros(win // 2 + n_frames * hop)])
    idx = np.arange(win)[None, :] + hop * np.arange(n_frames)[:, None]
    return np.abs(np.fft.rfft(pad[idx] * np.hanning(win), n=nfft, axis=1))


def track_shs(x: np.ndarray, sr: int, n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    """Subharmonic summation with harmonic-peak refinement (128 ms and 32 ms windows).

    Returns ``(f0, contrast_db)``: a frame is voiced when the power at the harmonics of the
    refined f0 exceeds the power half-way between them by ``SHS_CONTRAST_DB``.
    """
    y = soxr.resample(x.astype(np.float32), sr, SHS_SR, quality="HQ").astype(np.float64)
    hop = int(SHS_SR * HOP_MS / 1000)
    long = _shs_pass(y, hop, n_frames, SHS_WIN, FMIN)
    short = _shs_pass(y, hop, n_frames, SHS_WIN // 4, SHORT_FMIN)
    return _merge_passes(long, short)


def _shs_pass(y: np.ndarray, hop: int, n_frames: int, win: int, fmin: float) -> tuple[np.ndarray, np.ndarray]:
    mag = _stft_frames(y, hop, n_frames, win, SHS_NFFT)
    mat, cands, n_bins = _shs_matrix()
    mag = mag[:, :n_bins]
    comp = np.sqrt(mag / (mag.max(axis=1, keepdims=True) + 1e-12))
    comp -= comp.mean(axis=1, keepdims=True)
    sal = np.asarray(comp @ mat)
    sal[:, cands < fmin] = -np.inf
    best = np.argmax(sal, axis=1)
    f0 = np.full(n_frames, np.nan)
    contrast = np.full(n_frames, -np.inf)
    floor = mag.max() * 1e-4
    for k in range(n_frames):
        if mag[k].max() <= floor:
            continue
        f0[k] = _refine(mag[k], cands[best[k]])
        contrast[k] = harmonic_contrast_db(mag[k] ** 2, f0[k], SHS_SR / SHS_NFFT)
    return np.where(contrast >= SHS_CONTRAST_DB, f0, np.nan), contrast


def harmonic_contrast_db(
    power: np.ndarray, f0: float, bin_hz: float, n_harm: int = SHS_CONTRAST_HARM
) -> float:
    """Power at harmonics ``h * f0`` over power at ``(h + 0.5) * f0`` in dB (noise gives about 0 dB)."""
    if not np.isfinite(f0) or f0 <= 0:
        return -np.inf
    h = np.arange(1, n_harm + 1)
    h = h[(h + 0.5) * f0 / bin_hz < len(power) - 2]
    if len(h) == 0:
        return -np.inf
    on_idx = np.round(h * f0 / bin_hz).astype(int)
    on = np.maximum(np.maximum(power[on_idx - 1], power[on_idx]), power[on_idx + 1]).sum()
    off = np.interp((h + 0.5) * f0 / bin_hz, np.arange(len(power)), power).sum()
    return float(10 * np.log10((on + 1e-30) / (off + 1e-30)))


def _refine(spec: np.ndarray, f0: float, n_harm: int = 8) -> float:
    """Refine an f0 estimate from quadratically interpolated harmonic peaks (weighted by h * amp)."""
    bin_hz = SHS_SR / SHS_NFFT
    logm = np.log(spec + 1e-12)
    est, wsum = 0.0, 0.0
    for h in range(1, n_harm + 1):
        centre = h * f0 / bin_hz
        span = max(2, int(centre * (2 ** (30 / 1200) - 1)))
        lo, hi = int(centre) - span, int(centre) + span + 1
        if lo < 1 or hi >= len(spec) - 1:
            break
        i = lo + int(np.argmax(spec[lo:hi]))
        a, b, c = logm[i - 1], logm[i], logm[i + 1]
        denom = a - 2 * b + c
        delta = 0.5 * (a - c) / denom if denom < 0 else 0.0
        w = h * spec[i]
        est += w * (i + delta) * bin_hz / h
        wsum += w
    return est / wsum if wsum > 0 else f0


# --------------------------------------------------------------------------- PESTO


@lru_cache(maxsize=1)
def _pesto_model() -> Any:
    import pesto  # optional heavy dependency (torch)
    import torch

    torch.set_num_threads(1)
    model = pesto.load_model("mir-1k_g7", step_size=HOP_MS / PESTO_FACTOR, sampling_rate=16000)
    if abs(model.hop_size - HOP_MS / PESTO_FACTOR) > 1e-6:
        raise RuntimeError("PESTO hop is not an integer number of samples")
    model.eval()
    return model


def pesto_available() -> bool:
    """True if PESTO and torch import and the model loads."""
    try:
        _pesto_model()
    except Exception as exc:
        LOG.warning("PESTO unavailable: %s", type(exc).__name__)
        return False
    return True


def track_pesto(x: np.ndarray, sr: int, n_frames: int) -> tuple[np.ndarray, np.ndarray]:
    """PESTO at a virtual pitch shift of ``PESTO_FACTOR``; returns ``(f0, confidence)`` per frame."""
    import torch

    model = _pesto_model()
    virtual_sr = 16000 / PESTO_FACTOR  # real rate that the model will believe is 16 kHz
    y = soxr.resample(x.astype(np.float32), sr, virtual_sr, quality="HQ")
    need = max(int(n_frames * HOP_MS / 1000 * virtual_sr) + 1, PESTO_MIN_SAMPLES)
    y = np.concatenate([y, np.zeros(max(0, need - len(y)), dtype=np.float32)])
    with torch.inference_mode():
        out = model(torch.from_numpy(np.ascontiguousarray(y)), convert_to_freq=True, return_activations=False)
    f0 = _fit_len(out[0].numpy() / PESTO_FACTOR, n_frames)
    conf = _fit_len(out[1].numpy(), n_frames, 0.0)
    f0 = np.where((conf >= PESTO_CONF) & (f0 <= PESTO_MAX_HZ) & (f0 >= FMIN), f0, np.nan)
    return f0, conf


# --------------------------------------------------------------------------- sweep extension


def track_zero_crossings(x: np.ndarray, sr: int, n_frames: int) -> np.ndarray:
    """Instantaneous pitch from successive upward zero crossings (Schmitt trigger, 1.2 kHz low-pass).

    Odd-symmetric distortion keeps the zero crossings of the fundamental, so this follows fast
    pitch drops that window-based trackers smear. Used only to extend the consensus curve
    backwards through the drop (see :func:`extend_sweep`).
    """
    sos = butter(4, ZC_LOWPASS_HZ, btype="low", fs=sr, output="sos")
    y = sosfiltfilt(sos, x - np.mean(x))
    win = max(1, int(0.01 * sr))
    rms = np.sqrt(np.convolve(y**2, np.ones(win) / win, mode="same"))
    thr = ZC_HYSTERESIS * rms
    crossings: list[float] = []
    armed = False
    for i in range(len(y) - 1):
        if y[i] < -thr[i]:
            armed = True
        if armed and y[i] < 0 <= y[i + 1]:
            crossings.append(i + y[i] / (y[i] - y[i + 1]))
            armed = False
    out = np.full(n_frames, np.nan)
    if len(crossings) < 3:
        return out
    c = np.asarray(crossings)
    period = np.diff(c)
    freq = sr / period
    mid_ms = (c[:-1] + period / 2) / sr * 1000
    ok = (freq >= FMIN) & (freq <= FMAX)
    ratio = np.r_[1.0, period[1:] / period[:-1]]
    ok &= (ratio > 0.8) & (ratio < 1.6)
    if ok.sum() < 2:
        return out
    t = grid(n_frames)
    interp = np.interp(t, mid_ms[ok], freq[ok], left=np.nan, right=np.nan)
    gap = np.interp(t, mid_ms[ok], np.r_[np.diff(mid_ms[ok]), 0.0], left=np.inf, right=np.inf)
    return np.where(gap <= 2.5 * 1000 / np.maximum(interp, FMIN), interp, np.nan)


def extend_sweep(midi: np.ndarray, zc_midi: np.ndarray, t: np.ndarray, skip_ms: float) -> np.ndarray:
    """Frames before the first consensus frame accepted from the zero-crossing tracker.

    Walk backwards from the first consensus frame while the zero-crossing pitch is finite, rises
    (going back in time) by at most ``SWEEP_MAX_STEP_ST`` per frame and never falls by more than
    ``SWEEP_MAX_FALL_ST``. The anchor is the first of the earliest ``SWEEP_ANCHOR_SEARCH``
    consensus frames where the zero-crossing pitch agrees within 50 cents.
    """
    out = np.full_like(midi, np.nan)
    tol = AGREE_CENTS / SEMITONE_CENTS
    anchors = [
        k for k in np.flatnonzero(np.isfinite(midi))[:SWEEP_ANCHOR_SEARCH] if abs(zc_midi[k] - midi[k]) <= tol
    ]
    if not anchors:
        return out
    k0 = int(anchors[0])
    prev = midi[k0]
    for k in range(k0 - 1, -1, -1):
        if t[k] < skip_ms:
            break
        if np.isfinite(midi[k]):
            prev = midi[k]
            continue
        if not np.isfinite(zc_midi[k]):
            break
        step = zc_midi[k] - prev
        if step > SWEEP_MAX_STEP_ST or step < -SWEEP_MAX_FALL_ST:
            break
        out[k] = zc_midi[k]
        prev = zc_midi[k]
    return out


# --------------------------------------------------------------------------- consensus and fit


@dataclass
class PitchResult:
    """Per-frame pitch (MIDI, NaN where rejected) and fitted envelope.

    ``midi`` holds the three-way consensus plus the zero-crossing sweep extension before the
    first consensus frame; ``confidence`` is 0.5 on sweep frames and 0 where rejected.
    """

    t_ms: np.ndarray
    midi: np.ndarray
    confidence: np.ndarray
    raw: dict[str, np.ndarray]
    features: dict[str, float]


def consensus(
    estimates: list[np.ndarray], strict_two: bool, precise: int | None = None
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Combine tracker f0 arrays (NaN = unvoiced).

    Agreement decides whether a frame is accepted; the reported value is the estimate of the
    ``precise`` tracker when it is voiced (SHS with harmonic-peak refinement is unbiased on
    pure tones, where pYIN and PESTO read up to about 50 cents sharp), else the median.

    Returns
    -------
    tuple
        Consensus MIDI (NaN if rejected), number of voiced trackers, and a boolean "all trackers
        voiced and agreeing" mask.
    """
    m = np.vstack([hz_to_midi(e) for e in estimates])
    voiced = np.isfinite(m)
    n_voiced = voiced.sum(axis=0)
    spread = np.nanmax(np.where(voiced, m, -np.inf), axis=0) - np.nanmin(np.where(voiced, m, np.inf), axis=0)
    limit = (AGREE_CENTS_TWO_WAY if strict_two else AGREE_CENTS) / SEMITONE_CENTS
    need = len(estimates) if strict_two else 2
    ok = (n_voiced >= need) & (spread <= limit)
    with np.errstate(all="ignore"), warnings.catch_warnings():
        warnings.simplefilter("ignore", RuntimeWarning)
        med = np.nanmedian(np.where(voiced, m, np.nan), axis=0)
    if precise is not None:
        med = np.where(voiced[precise], m[precise], med)
    all_agree = ok & (n_voiced == len(estimates))
    return np.where(ok, med, np.nan), n_voiced, all_agree


def envelope_model(t: np.ndarray, end: float, drop: float, tau: float, curv: float) -> np.ndarray:
    """Stretched exponential pitch envelope in semitones: ``end + drop * exp(-(t / tau) ** curv)``."""
    return end + drop * np.exp(-((np.maximum(t, 0.0) / tau) ** curv))


def fit_envelope(t: np.ndarray, m: np.ndarray) -> dict[str, float]:
    """Fit the stretched exponential on accepted frames and extrapolate to the onset.

    Returns start/end (Hz and MIDI), drop (semitones), time constant (ms), curvature, the time
    to settle within one semitone of the end, and the RMS fit error in cents. A fit is only
    kept (``pitch_fit_ok``) when the end note is identified by the data: the envelope settles
    before the last accepted frame (plus ``FIT_SETTLE_SLACK_MS``) and the end lies within
    ``FIT_END_TOL_ST`` of the median of the last third of the frames.
    """
    sel = np.isfinite(m)
    t, m = t[sel], m[sel]
    nan = float("nan")
    out = {
        "pitch_fit_ok": 0.0,
        "pitch_start_midi": nan,
        "pitch_end_midi": nan,
        "pitch_start_hz": nan,
        "pitch_end_hz": nan,
        "pitch_drop_st": nan,
        "pitch_tau_ms": nan,
        "pitch_curvature": nan,
        "pitch_settle_ms": nan,
        "pitch_fit_rmse_cents": nan,
        "pitch_fit_frames": float(len(t)),
        "pitch_first_ms": float(t[0]) if len(t) else nan,
    }
    if len(t) < FIT_MIN_FRAMES:
        return out
    end0 = float(np.median(m[-max(3, len(m) // 3) :]))
    best = None
    for tau0 in (8.0, 25.0, 80.0):
        drop0 = max(0.5, (m[0] - end0) * float(np.exp(t[0] / tau0)))
        drop0 = min(drop0, 60.0)
        try:
            res = least_squares(
                lambda p: envelope_model(t, *p) - m,
                x0=[end0, drop0, tau0, 1.0],
                bounds=(
                    [max(0.0, float(m.min()) - 2.0), -12.0, 1.0, 0.3],
                    [min(127.0, float(m.max()) + 0.5), 72.0, FIT_MAX_TAU_MS, 3.0],
                ),
                loss="soft_l1",
                f_scale=0.3,
            )
        except ValueError:
            continue
        if best is None or res.cost < best.cost:
            best = res
    if best is None:
        return out
    end, drop, tau, curv = (float(v) for v in best.x)
    resid = envelope_model(t, end, drop, tau, curv) - m
    start = end + drop
    settle = tau * np.log(abs(drop)) ** (1.0 / curv) if abs(drop) > 1.0 else 0.0
    if settle > t[-1] + FIT_SETTLE_SLACK_MS or abs(end - end0) > FIT_END_TOL_ST:
        return out
    out.update(
        pitch_fit_ok=1.0,
        pitch_start_midi=start,
        pitch_end_midi=end,
        pitch_start_hz=float(midi_to_hz(start)),
        pitch_end_hz=float(midi_to_hz(end)),
        pitch_drop_st=drop,
        pitch_tau_ms=tau,
        pitch_curvature=curv,
        pitch_settle_ms=float(settle),
        pitch_fit_rmse_cents=float(np.sqrt(np.mean(resid**2)) * SEMITONE_CENTS),
    )
    return out


def track_pitch(
    x: np.ndarray,
    sr: int,
    onset: int,
    end: int,
    skip_ms: float,
    tail_start_ms: float,
    use_pesto: bool = True,
) -> PitchResult:
    """Run the three trackers between ``onset`` and ``end`` and build the consensus curve.

    Parameters
    ----------
    x : numpy.ndarray
        Mono signal at ``sr``.
    sr : int
        Sample rate (48 kHz).
    onset, end : int
        Analysis span in samples.
    skip_ms : float
        Untracked start (clamped to 5 to 30 ms).
    tail_start_ms : float
        Punch/tail boundary, used to report agreement on the tail.
    use_pesto : bool
        Include the neural tracker (otherwise two trackers and the stricter rule).
    """
    seg = np.asarray(x[onset:end], dtype=np.float64)
    n_frames = max(1, int(len(seg) / sr * 1000 / HOP_MS))
    t = grid(n_frames)
    raw: dict[str, np.ndarray] = {}
    conf: dict[str, np.ndarray] = {}
    raw["pyin"], conf["pyin"] = track_pyin(seg, sr, n_frames)
    raw["shs"], conf["shs"] = track_shs(seg, sr, n_frames)
    if use_pesto:
        raw["pesto"], conf["pesto"] = track_pesto(seg, sr, n_frames)
    hop = int(sr * HOP_MS / 1000)
    centre = np.clip((np.arange(n_frames) * hop), 0, max(len(seg) - 1, 0))
    env = 20 * np.log10(
        np.array([np.sqrt(np.mean(seg[max(0, c - hop) : c + hop] ** 2)) + 1e-12 for c in centre])
    )
    gate = env >= env.max() + ENERGY_GATE_DB
    skip = float(np.clip(skip_ms, SKIP_MIN_MS, SKIP_MAX_MS))
    active = gate & (t >= skip)
    for key in raw:
        raw[key] = np.where(active, raw[key], np.nan)
    midi, n_voiced, all_agree = consensus(list(raw.values()), strict_two=not use_pesto, precise=1)
    tail = active & (t >= tail_start_ms)
    two_plus = tail & (n_voiced >= 2)
    accepted = np.isfinite(midi)
    c_shs = np.clip((conf["shs"] - SHS_CONTRAST_DB) / 24.0 + 0.5, 0, 1)
    parts = [np.nan_to_num(conf["pyin"]), c_shs] + ([np.nan_to_num(conf["pesto"])] if use_pesto else [])
    confidence = np.where(accepted, np.mean(parts, axis=0), 0.0)
    zc = np.where(gate, hz_to_midi(track_zero_crossings(seg, sr, n_frames)), np.nan)
    sweep = extend_sweep(midi, zc, t, skip)
    curve = np.where(np.isfinite(midi), midi, sweep)
    confidence = np.where(np.isfinite(sweep), SWEEP_CONFIDENCE, confidence)
    feats = fit_envelope(t, curve)
    feats["pitch_sweep_frames"] = float(np.isfinite(sweep).sum())
    tail_sel = accepted & (t >= max(tail_start_ms, feats.get("pitch_settle_ms") or 0.0))
    if not tail_sel.any():
        tail_sel = accepted & (t >= tail_start_ms)
    tail_midi = float(np.median(midi[tail_sel])) if tail_sel.any() else float("nan")
    feats.update(
        pitch_tail_midi=tail_midi,
        pitch_tail_hz=float(midi_to_hz(tail_midi)) if np.isfinite(tail_midi) else float("nan"),
        pitch_tail_frames=float(tail.sum()),
        pitch_accept_rate_tail=float(accepted[tail].mean()) if tail.any() else float("nan"),
        pitch_agree_rate_tail=float(accepted[two_plus].mean()) if two_plus.any() else float("nan"),
        pitch_all3_rate_tail=float(all_agree[tail].mean()) if tail.any() and use_pesto else float("nan"),
        pitch_trackers=float(len(raw)),
    )
    for t_probe in (30, 50, 100, 200):
        k = int(t_probe / HOP_MS)
        feats[f"pitch_midi_{t_probe}ms"] = (
            float(midi[k]) if k < n_frames and np.isfinite(midi[k]) else float("nan")
        )
    raw["zc"] = zc
    return PitchResult(t_ms=t, midi=curve, confidence=confidence, raw=raw, features=feats)
