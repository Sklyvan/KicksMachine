"""``kicklab extract-mix``: estimate kicks from the drops of private song sources.

Hard dance drops put a kick on every beat, so a synchronous average over many beat-aligned hits
keeps the kick and attenuates everything that is not locked to it (leads, vocals, noise):
uncorrelated content falls by ``10 log10(N)`` dB over ``N`` hits.

Steps per track:

1. Low-band (30 to 200 Hz) onset envelope on a 5 ms grid; the beat period is the autocorrelation
   lag (inside the style's BPM range) whose first four multiples score highest, preferring the
   shortest lag within 90 percent of the best (a kick on every beat, not every other beat).
2. A beat grid (phase fitted to the onset envelope, refined by least squares) is laid over the
   track; each beat takes the strongest onset within ``GRID_SEARCH`` of a period, and a beat holds
   a kick if that onset reaches ``HIT_REL`` of the 90th percentile. Runs of kick beats (single
   gaps allowed) form candidate drops. A drop needs ``MIN_RUN_HITS`` hits and a low-band level
   within ``DROP_LEVEL_DB`` of the loudest run; hits ``HIT_LEVEL_DB`` below the run median are dropped.
3. One-beat windows around each hit are aligned by cross-correlation against a running template
   (two passes), the onset is set at the steepest rise of the average, the part before it is
   faded out (the previous tail) and so is the last 5 ms (the next kick).
4. Hits are grouped by their tail note (strongest low peak, rounded to a semitone) because tails
   are often repitched per chord; each group with at least ``MIN_GROUP_HITS`` hits gives a
   synchronous average, a median and a few single hits.
5. Quality per estimate: the residual energy of the hits around the average relative to the
   average (dB; lower is cleaner), the number of hits, and the expected residual of the average
   (residual minus ``10 log10(N)``).

Estimates go to ``<private>/external_kicks/`` and their features (the usual ``analyze`` set,
``source = "mix"``) to ``<private>/external_features.parquet``.
"""

from __future__ import annotations

import json
import logging
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd
from scipy.signal import correlate

from kicklab.config import private_dir

LOG = logging.getLogger("kicklab.mixextract")

SR = 48000
HOP = 240  # 5 ms
NFFT = 1024
LOW_BAND = (30.0, 200.0)
MIN_RUN_HITS = 12  # same as the acceptance gate: sparse downtempo drops are short
MAX_GAP_BEATS = 2
GRID_SEARCH = 0.08  # search half-width around each predicted beat, in periods
HIT_REL = 0.35  # a beat holds a kick if its onset reaches this share of the 90th percentile
DROP_LEVEL_DB = 6.0
HIT_LEVEL_DB = 10.0
MIN_GROUP_HITS = 8
ALIGN_MS = 10.0
PRE_MS = 5.0
FADE_MS = 1.0
END_FADE_MS = 5.0
N_SINGLE_HITS = 3
TAIL_FROM_MS = 80.0
TAIL_FMIN, TAIL_FMAX = 30.0, 250.0
MIX_WEIGHT = 0.5  # one mix estimate counts half a library file
ACCEPT_AVG_RESIDUAL_DB = -12.0  # estimates used in the targets: average residual at most this
ACCEPT_HITS = 12
# BPM search ranges (BRIEF 4); the default covers every style.
STYLE_BPM = {
    "barrel": (140, 175),
    "klaplong": (140, 175),
    "downtempo": (70, 145),
    "krach": (125, 225),
    "hardtek": (150, 210),
    "hardtekk": (150, 210),
}
DEFAULT_BPM = (95, 330)


@dataclass
class Estimate:
    """One averaged kick from a group of aligned hits."""

    drop: int
    group: int
    note_midi: float
    bpm: float
    average: np.ndarray
    median: np.ndarray
    singles: list[np.ndarray]
    n_hits: int
    residual_db: float
    meta: dict[str, Any] = field(default_factory=dict)

    @property
    def average_residual_db(self) -> float:
        """Expected residual of the average (uncorrelated content falls with the hit count)."""
        return self.residual_db - 10 * np.log10(max(self.n_hits, 1))


# --------------------------------------------------------------------------- grid


def low_band_envelope(x: np.ndarray, sr: int = SR) -> tuple[np.ndarray, np.ndarray]:
    """Low-band level (dB) and its positive difference (onset envelope) on a 5 ms grid."""
    n = 1 + max(0, len(x) - NFFT) // HOP
    idx = np.arange(NFFT)[None, :] + HOP * np.arange(n)[:, None]
    freqs = np.fft.rfftfreq(NFFT, 1 / sr)
    band = (freqs >= LOW_BAND[0]) & (freqs <= LOW_BAND[1])
    level = np.empty(n)
    win = np.hanning(NFFT)
    for start in range(0, n, 2048):  # blocks keep memory small on long songs
        sel = idx[start : start + 2048]
        spec = np.abs(np.fft.rfft(x[sel] * win, axis=1)[:, band]) ** 2
        level[start : start + 2048] = 10 * np.log10(spec.sum(axis=1) + 1e-12)
    onset = np.maximum(np.diff(level, prepend=level[0]), 0.0)
    return level, onset


def estimate_period(onset: np.ndarray, bpm_range: tuple[float, float]) -> float:
    """Beat period in frames from the onset envelope (multi-lag autocorrelation score)."""
    o = onset - onset.mean()
    n = len(o)
    nfft = 1 << int(np.ceil(np.log2(2 * n)))
    spec = np.fft.rfft(o, nfft)
    ac = np.fft.irfft(spec * np.conj(spec), nfft)[:n]
    ac /= ac[0] + 1e-12
    fps = 1000.0 / (HOP * 1000.0 / SR)
    lo = 60.0 / bpm_range[1] * fps
    hi = 60.0 / bpm_range[0] * fps
    lags = np.arange(lo, hi, 0.05)
    lags = lags[4 * lags < n - 1]
    scores = np.array([np.mean([np.interp(k * lag, np.arange(n), ac) for k in (1, 2, 3, 4)]) for lag in lags])
    if not len(scores):
        return float("nan")
    good = np.flatnonzero(scores >= 0.9 * scores.max())
    # smallest good lag, refined to its local maximum
    first = good[0]
    end = first
    while end + 1 < len(scores) and scores[end + 1] >= scores[end]:
        end += 1
    return float(lags[end])


def grid_hits(onset: np.ndarray, period: float) -> tuple[np.ndarray, np.ndarray]:
    """Kick onsets on a constant beat grid: ``(frames, strengths)`` for every beat of the track.

    The grid phase maximises the summed onset envelope at the beat positions; each beat then takes
    the strongest onset within ``GRID_SEARCH`` of a period around its predicted position, and the
    phase and period are refined twice by a least-squares fit on the strong beats. Off-beat
    onsets (second hits, claps, bass notes) therefore never replace the kick.
    """
    n = len(onset)
    phases = np.arange(0.0, period, 0.5)
    k = np.arange(int(n / period))
    scores = [onset[np.clip(np.round(ph + k * period).astype(int), 0, n - 1)].sum() for ph in phases]
    phase = float(phases[int(np.argmax(scores))])
    half = max(1, int(GRID_SEARCH * period))
    frames = np.zeros(len(k), dtype=int)
    strength = np.zeros(len(k))
    for _ in range(3):
        pred = np.round(phase + k * period).astype(int)
        for i, c in enumerate(pred):
            a, b = max(0, c - half), min(n, c + half + 1)
            if a >= b:
                continue
            j = a + int(np.argmax(onset[a:b]))
            frames[i], strength[i] = j, onset[j]
        strong = strength >= np.percentile(strength, 50)
        if strong.sum() >= 4:
            period, phase = (float(v) for v in np.polyfit(k[strong], frames[strong], 1))
    return frames, strength


def runs_on_grid(strength: np.ndarray) -> list[np.ndarray]:
    """Beat indices of runs of kick beats (strong onsets), allowing single missing beats."""
    ref = np.percentile(strength, 90) if len(strength) else 0.0
    is_kick = strength >= HIT_REL * ref
    runs: list[list[int]] = []
    last = -10
    for i in np.flatnonzero(is_kick):
        if runs and i - last <= MAX_GAP_BEATS:
            runs[-1].append(int(i))
        else:
            runs.append([int(i)])
        last = i
    return [np.asarray(r) for r in runs]


def find_drops(x: np.ndarray, bpm_range: tuple[float, float]) -> tuple[list[np.ndarray], float]:
    """Hit sample positions per drop and the beat period in samples."""
    level, onset = low_band_envelope(x)
    period = estimate_period(onset, bpm_range)
    if not np.isfinite(period):
        return [], float("nan")
    frames, strength = grid_hits(onset, period)
    runs = [frames[r] for r in runs_on_grid(strength) if len(r) >= MIN_RUN_HITS]
    if not runs:
        return [], period * HOP
    span = max(1, int(0.08 * SR / HOP))
    hit_level = [np.array([level[f : f + span].mean() for f in r]) for r in runs]
    loudest = max(float(np.median(h)) for h in hit_level)
    drops = []
    for r, h in zip(runs, hit_level, strict=True):
        if np.median(h) < loudest - DROP_LEVEL_DB:
            continue
        keep = r[h >= np.median(h) - HIT_LEVEL_DB]
        if len(keep) >= MIN_RUN_HITS:
            drops.append(keep * HOP + NFFT // 2)
    # beat period from the hit times of the drops (least squares on beat indices)
    beats, weights = [], []
    for d in drops:
        idx = np.round((d - d[0]) / (period * HOP))
        if len(np.unique(idx)) > 1:
            beats.append(np.polyfit(idx, d, 1)[0])
            weights.append(len(d))
    period_samples = float(np.average(beats, weights=weights)) if beats else period * HOP
    return drops, period_samples


# --------------------------------------------------------------------------- averaging


def align_hits(x: np.ndarray, hits: np.ndarray, period: float) -> tuple[np.ndarray, int]:
    """Beat-long windows around ``hits`` aligned by cross-correlation; returns (windows, onset index)."""
    m = int(ALIGN_MS * SR / 1000)
    pre = 4 * m
    length = int(period) + pre + m  # covers the pre-roll and one full beat after the onset
    starts = hits.astype(int) - pre
    ok = (starts - 3 * m >= 0) & (starts + length + 3 * m <= len(x))
    starts = starts[ok]
    if len(starts) == 0:
        return np.zeros((0, length)), 0
    shifts = np.zeros(len(starts), dtype=int)
    for _ in range(2):
        segs = np.stack([x[s + d : s + d + length] for s, d in zip(starts, shifts, strict=True)])
        template = segs.mean(axis=0)
        core = template[pre - m : pre - m + int(0.25 * SR)]
        for i, s in enumerate(starts):
            a = s + shifts[i] + pre - 2 * m
            c = correlate(x[a : a + len(core) + 2 * m], core, mode="valid", method="fft")
            shifts[i] = int(np.clip(shifts[i] + int(np.argmax(c)) - m, -2 * m, 2 * m))
    segs = np.stack([x[s + d : s + d + length] for s, d in zip(starts, shifts, strict=True)])
    return segs, _onset_index(segs.mean(axis=0), pre, m)


def _onset_index(avg: np.ndarray, expected: int, m: int) -> int:
    """Steepest rise of the 1 ms envelope near ``expected``, moved back to where the rise starts."""
    w = max(1, SR // 1000)
    env = np.sqrt(np.convolve(avg**2, np.ones(w) / w, mode="same")) + 1e-9
    db = 20 * np.log10(env)
    lo, hi = max(1, expected - 3 * m), min(len(db) - 1, expected + 3 * m)
    rise = np.diff(db[lo - 1 : hi + 1])
    k = lo + int(np.argmax(rise))
    floor = db[max(0, k - 3 * w) : k].min() if k > 0 else db[k]
    while k > lo and db[k - 1] > floor + 1.0:
        k -= 1
    return k


def finish(window: np.ndarray, onset: int, length: int) -> np.ndarray:
    """Cut ``PRE_MS`` before the onset, fade out the previous tail and the end."""
    start = max(0, onset - int(PRE_MS * SR / 1000))
    out = window[start : start + length].copy()
    fade = int(FADE_MS * SR / 1000)
    lead = onset - start
    ramp = 0.5 - 0.5 * np.cos(np.linspace(0, np.pi, fade))
    out[: max(0, lead - fade)] = 0.0
    out[max(0, lead - fade) : lead] *= ramp[: lead - max(0, lead - fade)]
    tail = min(len(out), int(END_FADE_MS * SR / 1000))
    out[len(out) - tail :] *= 0.5 + 0.5 * np.cos(np.linspace(0, np.pi, tail))
    return out


def tail_note(seg: np.ndarray) -> float:
    """Strongest low peak (30 to 250 Hz) of a hit after ``TAIL_FROM_MS``, as fractional MIDI."""
    a = int(TAIL_FROM_MS * SR / 1000)
    part = seg[a:]
    if len(part) < 256:
        return float("nan")
    nfft = 1 << 16
    spec = np.abs(np.fft.rfft(part * np.hanning(len(part)), nfft))
    freqs = np.fft.rfftfreq(nfft, 1 / SR)
    band = (freqs >= TAIL_FMIN) & (freqs <= TAIL_FMAX)
    f = freqs[band][int(np.argmax(spec[band]))]
    return float(69 + 12 * np.log2(f / 440.0))


def estimates_for_drop(x: np.ndarray, hits: np.ndarray, period: float, drop: int) -> list[Estimate]:
    """Group the aligned hits of one drop by tail note and average each large group."""
    segs, onset = align_hits(x, hits, period)
    if len(segs) < MIN_GROUP_HITS:
        return []
    length = int(period)
    shaped = np.stack([finish(s, onset, length) for s in segs])
    notes = np.array([tail_note(s) for s in shaped])
    keys = np.round(notes)
    groups = [g for g in np.unique(keys[np.isfinite(keys)]) if (keys == g).sum() >= MIN_GROUP_HITS]
    if not groups:
        groups = [np.nan]  # no note dominates: one average over all hits
    out = []
    for j, g in enumerate(sorted(groups, key=lambda g: -(keys == g).sum() if np.isfinite(g) else 0)):
        sel = keys == g if np.isfinite(g) else np.ones(len(keys), dtype=bool)
        hits_g = shaped[sel]
        avg = hits_g.mean(axis=0)
        med = np.median(hits_g, axis=0)
        resid = float(np.mean(np.sum((hits_g - avg) ** 2, axis=1)) / (np.sum(avg**2) + 1e-12))
        corr = hits_g @ avg / (np.linalg.norm(hits_g, axis=1) * np.linalg.norm(avg) + 1e-12)
        best = np.argsort(corr)[::-1][:N_SINGLE_HITS]
        out.append(
            Estimate(
                drop=drop,
                group=j + 1,
                note_midi=float(np.nanmedian(notes[sel])),
                bpm=60.0 * SR / period,
                average=avg.astype(np.float32),
                median=med.astype(np.float32),
                singles=[hits_g[i].astype(np.float32) for i in best],
                n_hits=int(sel.sum()),
                residual_db=float(10 * np.log10(resid + 1e-12)),
            )
        )
    return out


def extract_track(x: np.ndarray, bpm_range: tuple[float, float] = DEFAULT_BPM) -> list[Estimate]:
    """All kick estimates of one mono 48 kHz track."""
    drops, period = find_drops(x, bpm_range)
    out: list[Estimate] = []
    for k, hits in enumerate(drops, start=1):
        out += estimates_for_drop(x, hits, period, k)
    return out


# --------------------------------------------------------------------------- CLI


def _features(est: Estimate) -> dict[str, Any]:
    from kicklab.analyze import analyze_signal

    return analyze_signal(est.average[:, None].astype(np.float32), SR, "full_kick", est.bpm, None)


def run_extract() -> int:
    """Extract, write and analyse kick estimates of every downloaded source."""
    import soundfile as sf

    from kicklab.audio import load_audio, to_mono
    from kicklab.external import external_dir, load_manifest

    private = private_dir()
    manifest = load_manifest(private)
    if not manifest:
        LOG.error("no downloaded sources: run `kicklab fetch-external` first")
        return 2
    out_dir = private / "external_kicks"
    out_dir.mkdir(parents=True, exist_ok=True)
    rows, quality = [], []
    for entry in manifest:
        style, n = entry["style"], entry["n"]
        stem = f"ext_{style}_{n}"
        x = to_mono(load_audio(external_dir(private) / entry["file"]))
        ests = extract_track(x, STYLE_BPM.get(style, DEFAULT_BPM))
        LOG.info("%s: %d estimates from %d drops", stem, len(ests), len({e.drop for e in ests}))
        for e in ests:
            name = f"{stem}_d{e.drop}_g{e.group}"
            sf.write(out_dir / f"{name}_avg.wav", e.average, SR, subtype="FLOAT")
            sf.write(out_dir / f"{name}_median.wav", e.median, SR, subtype="FLOAT")
            for i, hit in enumerate(e.singles, start=1):
                sf.write(out_dir / f"{name}_hit{i}.wav", hit, SR, subtype="FLOAT")
            q = {
                "id": f"mix_{style}_{n}_d{e.drop}_g{e.group}",
                "track": stem,
                "style": style,
                "drop": e.drop,
                "group": e.group,
                "bpm": round(e.bpm, 2),
                "note_midi": round(e.note_midi, 2),
                "n_hits": e.n_hits,
                "residual_db": round(e.residual_db, 2),
                "average_residual_db": round(e.average_residual_db, 2),
                "accepted": bool(e.average_residual_db <= ACCEPT_AVG_RESIDUAL_DB and e.n_hits >= ACCEPT_HITS),
            }
            quality.append(q)
            try:
                feats = _features(e)
            except Exception as exc:  # recorded, never fatal
                feats = {"error": type(exc).__name__}  # type only, never the message (D-182)
            rows.append(
                q
                | {"category": "full_kick", "primary_style": style, "source": "mix", "error": ""}
                | {"analysis_weight": MIX_WEIGHT}
                | feats
            )
    pd.DataFrame(rows).to_parquet(private / "external_features.parquet", index=False)
    (out_dir / "quality.json").write_text(json.dumps(quality, indent=1), encoding="utf-8")
    LOG.info("%d kick estimates from %d tracks", len(rows), len(manifest))
    return 0


def load_mix_features(private: Path | None = None) -> pd.DataFrame:
    """Features of the mix estimates (empty frame when none exist)."""
    path = (private or private_dir()) / "external_features.parquet"
    return pd.read_parquet(path) if path.is_file() else pd.DataFrame()
