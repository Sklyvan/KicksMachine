"""``kicklab targets``: anonymised per-style target ranges (BRIEF 5) in ``data/targets/<style>.json``.

Statistics are weighted (a pitched-copy group counts as one sample). Full kicks define the style
targets; kick parts give per-layer targets; loops and rolls give time structure only. Every style of
the keyword YAML gets a file. A style with no full kicks gets a stub (``"no_samples": true``, a reason
code and its BRIEF 4 hypothesis, D-182); a file with samples says ``"no_samples": false``.
Only anonymised ids and statistics are written.

Styles without library kicks can take kick estimates extracted from private song sources
(``kicklab extract-mix``, ``source = "mix"``): they carry half weight, and the features a mix cannot
measure (absolute level, stereo, transient, beat-bounded length, retriggers) are left out. Styles
far from any data are derived from a measured neighbour (tempo rescaling or a texture blend) and
flagged with ``derived_from``.
"""

from __future__ import annotations

import json
import logging
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd
import yaml

from kicklab.analyze import ENV_GRID_MS, LOOP_CATEGORIES, features_dir, load_cache, select_jobs
from kicklab.classify import STYLE_FILE
from kicklab.config import CONFIG_DIR, TARGETS_DIR, private_dir
from kicklab.targets_io import REASON_BRIEF_ONLY, REASON_DERIVED, is_stub

LOG = logging.getLogger("kicklab.targets")

SCHEMA_VERSION = 2  # 2: no_samples marker replaces "samples": 0 on stubs (D-182)
N_MEDOIDS = 5
DROP_TRACKED_ST = 3.0  # first tracked frame at least this far above the tail: the drop is measured
DROP_FEATURES = (
    "pitch_first_ms",
    "pitch_first_above_tail_st",
    "pitch_start_midi",
    "pitch_drop_st",
    "pitch_tau_ms",
    "pitch_curvature",
    "pitch_settle_ms",
    "pitch_fit_rmse_cents",
)
MAX_OUTLIERS = 20
OUTLIER_IQR = 3.0
CURVE_GRID_MS = np.arange(0.0, 600.0, 5.0)
MIN_CURVE_SAMPLES = 3
FULL_CATEGORIES = frozenset({"full_kick"})
LAYERS = {
    "tick": ("kick_part:tick", "kick_part:tok"),
    "punch": ("kick_part:punch",),
    "tail": ("kick_part:tail",),
    "crunch": ("kick_part:crunch",),
    "rumble": ("kick_part:rumble",),
    "fx": ("kick_fx",),
}
META_COLUMNS = frozenset(
    {
        "id",
        "hash",
        "category",
        "error",
        "seconds",
        "feature_version",
        "channels",
        "pitch_trackers",
        "pitch_trackers_used",
        "pitch_warp_mode",
        "bpm_used",
        # mix estimate bookkeeping
        "drop",
        "group",
        "note_midi",
        "n_hits",
        "residual_db",
        "average_residual_db",
        "accepted",
    }
)
LOOP_FEATURES = ("loop_hits", "loop_ioi_ms", "loop_ioi_beats", "loop_gate_ratio", "duration_s")
# Features for medoids and outliers: (name, transform). Robust z-scores, NaN imputed with the median.
CORE_FEATURES: tuple[tuple[str, str], ...] = (
    ("pitch_start_midi", "lin"),
    ("pitch_end_midi", "lin"),
    ("pitch_tau_ms", "log"),
    ("seg_useful_ms", "log"),
    ("seg_hold_ms", "log"),
    ("seg_release_slope_db_ms", "log"),
    ("seg_tok_contrast_db", "lin"),
    ("spec_centroid_punch_hz", "log"),
    ("spec_centroid_tail_hz", "log"),
    ("spec_flatness_tail", "log"),
    ("harm_hnr_db", "lin"),
    ("harm_odd_even_db", "lin"),
    ("am_depth_db", "lin"),
    ("am_depth_pct", "lin"),
    ("fm_depth_cents", "log1p"),
    ("crest_db", "lin"),
    ("bell_1_hz", "log"),
    ("retrig_count", "lin"),
    ("stereo_sm_db", "lin"),
)

# Layers (punch, tok, tail parts) carry a short feature list to keep the target files compact.
LAYER_FEATURES = (
    *tuple(name for name, _ in CORE_FEATURES),
    "pitch_drop_st",
    "pitch_tail_midi",
    "pitch_first_ms",
    "pitch_first_above_tail_st",
    "seg_tok_ms",
    "spec_centroid_tok_hz",
    "lufs_short_term_max",
    "true_peak_dbtp",
    "duration_s",
)

# Mix-extracted estimates: features a synchronous average of kicks inside a mix cannot measure.
# Absolute level (the mix master), stereo (the rest of the mix), the transient (alignment jitter
# smears it, hats sit on it), beat-bounded length and gate (the window ends at the next kick) and
# retriggers or rebounds (beat-locked offbeat percussion survives the average).
MIX_UNRELIABLE_PREFIXES = ("lufs_", "stereo_", "seg_tok_", "seg_release_", "retrig_", "env_rebound_", "key_")
MIX_UNRELIABLE = frozenset(
    {
        "true_peak_dbtp",
        "sample_peak_dbfs",
        "crest_db",
        "seg_peak_db",
        "seg_attack_ms",
        "seg_gate_type",
        "spec_centroid_tok_hz",
        "spec_rolloff_tok_hz",
        "spec_flatness_tok",
        "seg_useful_ms",
        "seg_tail_decay_r2",
        "seg_truncated",
        "duration_s",
        "tail_beats",
        "offbeat_bounce_db",
    }
)
# High-frequency and noise features: hats and leads leak into them, so mix rows count at a lower weight.
MIX_CAUTION_PREFIXES = ("spec_", "bell_", "res_", "comb_")
MIX_CAUTION = frozenset({"harm_hnr_db", "harm_count_minus30db"})
MIX_CAUTION_FACTOR = 0.5

# hardtekk has no data of its own: it reads the hardtek rows.
DATA_ALIASES = {"hardtekk": "hardtek"}
# Faster styles derived from a measured one by tempo rescaling: (base style, BPM range).
TEMPO_DERIVED = {"terrorcore": ("hardcore", (230.0, 260.0)), "speedcore": ("hardcore", (280.0, 320.0))}
# Styles derived as a blend: (body style, texture style, BPM range).
BLEND_DERIVED = {"industrial_hardcore": ("hardcore", "industrial", (150.0, 200.0))}
TEXTURE_PREFIXES = ("harm_", "spec_flatness_", "fm_", "am_", "res_", "bell_", "comb_")
TEXTURE_FEATURES = frozenset({"spec_centroid_tail_hz", "spec_rolloff_tail_hz"})
# Time features stretched by the tempo ratio (beats and rates stay as they are).
TEMPO_SCALED = frozenset(
    {
        "seg_useful_ms",
        "seg_hold_ms",
        "seg_release_ms",
        "seg_boundary_ms",
        "seg_boundary_flux_ms",
        "seg_boundary_knee_ms",
        "pitch_tau_ms",
        "pitch_settle_ms",
        "retrig_first_ms",
        "env_rebound_ms",
        "loop_ioi_ms",
    }
)
TEMPO_INVERSE = frozenset({"seg_release_slope_db_ms"})
BEAT_CLAMPED = frozenset({"seg_useful_ms", "seg_hold_ms"})
DEFAULT_BASE_BPM = 160.0
BRIEF_ONLY_NOTES = {"screech": "Brief-only by request: screech kicks are not measured."}
# BRIEF 4 tempo ranges checked against the measured BPM (file-name tokens; tempo of mix estimates).
BRIEF_BPM = {"mainstream": (165.0, 180.0)}


def mix_factor(column: str) -> float:
    """Weight factor of a mix-extracted row for ``column`` (0 excludes it)."""
    if column in MIX_UNRELIABLE or column.startswith(MIX_UNRELIABLE_PREFIXES):
        return 0.0
    if column in MIX_CAUTION or column.startswith(MIX_CAUTION_PREFIXES):
        return MIX_CAUTION_FACTOR
    return 1.0


def is_mix(frame: pd.DataFrame) -> np.ndarray:
    """Mask of mix-extracted rows."""
    if "source" not in frame:
        return np.zeros(len(frame), dtype=bool)
    return frame["source"].eq("mix").to_numpy()


def column_weights(frame: pd.DataFrame, weights: np.ndarray, column: str) -> np.ndarray:
    """Per-row weights for one feature: mix rows scaled by :func:`mix_factor`."""
    mix = is_mix(frame)
    if not mix.any():
        return weights
    return np.where(mix, weights * mix_factor(column), weights)


HYPOTHESES: dict[str, str] = yaml.safe_load(
    (CONFIG_DIR / "style_hypotheses.yaml").read_text(encoding="utf-8")
)


def weighted_quantiles(values: np.ndarray, weights: np.ndarray, qs: list[float]) -> list[float]:
    """Weighted quantiles (linear interpolation of the weighted CDF at bin centres)."""
    ok = np.isfinite(values) & (weights > 0)
    v, w = values[ok], weights[ok]
    if not len(v):
        return [float("nan")] * len(qs)
    order = np.argsort(v)
    v, w = v[order], w[order]
    cdf = (np.cumsum(w) - 0.5 * w) / w.sum()
    return [float(np.interp(q, cdf, v)) for q in qs]


def robust_stats(values: np.ndarray, weights: np.ndarray) -> dict[str, Any]:
    """Median, IQR, 5th to 95th percentile, count and weighted count of a feature."""
    ok = np.isfinite(values) & (weights > 0)
    p05, q25, med, q75, p95 = weighted_quantiles(values, weights, [0.05, 0.25, 0.5, 0.75, 0.95])
    return {
        "median": _r(med),
        "iqr": [_r(q25), _r(q75)],
        "p05_p95": [_r(p05), _r(p95)],
        "n": int(ok.sum()),
        "weighted_n": round(float(weights[ok].sum()), 2),  # decimals, not significant digits (11.5, not 12)
    }


def _r(x: float, digits: int = 4) -> float | None:
    if x is None or not np.isfinite(x):
        return None
    return float(f"{x:.{digits}g}") if abs(x) < 1e4 else round(float(x), 1)


def scalar_columns(frame: pd.DataFrame) -> list[str]:
    """Numeric per-file feature columns (no arrays, no bookkeeping)."""
    cols = []
    for col in frame.columns:
        if col in META_COLUMNS or col.endswith("_arr") or col == "mel_img":
            continue
        if pd.api.types.is_numeric_dtype(frame[col]) or pd.api.types.is_bool_dtype(frame[col]):
            cols.append(col)
    return sorted(cols)


def core_matrix(frame: pd.DataFrame) -> np.ndarray:
    """Robust z-scores of the core features (median imputed, clipped to +-5)."""
    cols = []
    for name, how in CORE_FEATURES:
        v = frame[name].astype(float).to_numpy() if name in frame else np.full(len(frame), np.nan)
        if how == "log":
            v = np.log(np.where(v > 0, v, np.nan))
        elif how == "log1p":
            v = np.log1p(np.where(v >= 0, v, np.nan))
        cols.append(v)
    mat = np.column_stack(cols) if cols else np.zeros((len(frame), 0))
    med = np.nanmedian(mat, axis=0)
    q75, q25 = np.nanpercentile(mat, 75, axis=0), np.nanpercentile(mat, 25, axis=0)
    scale = np.where((q75 - q25) > 1e-9, (q75 - q25) / 1.349, 1.0)
    z = (mat - med) / scale
    return np.clip(np.nan_to_num(z, nan=0.0), -5, 5)


def medoids_and_outliers(frame: pd.DataFrame, weights: np.ndarray) -> tuple[list[str], list[str]]:
    """Ids of the weighted medoids (smallest weighted distance sum) and of the outliers.

    Outliers have a distance to the style's coordinate-wise median above Q3 + 3 IQR of those
    distances (at most ``MAX_OUTLIERS``, farthest first).
    """
    if len(frame) == 0:
        return [], []
    z = core_matrix(frame)
    ids = frame["id"].to_numpy()
    sums = np.zeros(len(z))
    for start in range(0, len(z), 512):
        block = z[start : start + 512]
        d = np.sqrt(((block[:, None, :] - z[None, :, :]) ** 2).sum(axis=2))
        sums[start : start + 512] = d @ weights
    medoids = [str(i) for i in ids[np.argsort(sums)[:N_MEDOIDS]]]
    centre = np.median(z, axis=0)
    dist = np.sqrt(((z - centre) ** 2).sum(axis=1))
    q25, q75 = np.percentile(dist, [25, 75])
    far = np.flatnonzero(dist > q75 + OUTLIER_IQR * (q75 - q25))
    far = far[np.argsort(dist[far])[::-1]][:MAX_OUTLIERS]
    return medoids, [str(i) for i in ids[far]]


def median_curve(
    arrays: pd.Series | None, weights: np.ndarray, src_grid: np.ndarray, rel: str
) -> dict[str, list]:
    """Weighted median, 25th and 75th percentile of per-file curves on ``CURVE_GRID_MS``.

    ``rel="end"`` expresses pitch curves in semitones above each file's fitted end note (given in
    the array's last element); ``rel="peak"`` expresses envelopes in dB below each file's maximum.
    """
    rows, ws = [], []
    for arr, w in zip(arrays if arrays is not None else [None] * len(weights), weights, strict=True):
        if np.ndim(arr) == 0:  # None or NaN (rows without the array)
            continue
        a = np.asarray(arr, dtype=float)
        if rel == "end":
            ref, a = a[-1], a[:-1]
            grid = np.arange(len(a)) * 5.0
            if not np.isfinite(ref) or np.isfinite(a).sum() < 3:
                continue
            a = a - ref
        else:
            grid = src_grid[: len(a)]
            if not np.isfinite(a).any():
                continue
            a = a - np.nanmax(a)
        rows.append(np.interp(CURVE_GRID_MS, grid, a, left=np.nan, right=np.nan))
        ws.append(w)
    out: dict[str, list] = {
        "t_ms": [float(t) for t in CURVE_GRID_MS],
        "median": [],
        "q25": [],
        "q75": [],
        "n": [],
    }
    if len(rows) < MIN_CURVE_SAMPLES:
        return out | {"t_ms": []}
    mat, wv = np.vstack(rows), np.asarray(ws)
    for j in range(mat.shape[1]):
        q25, med, q75 = weighted_quantiles(mat[:, j], wv, [0.25, 0.5, 0.75])
        out["median"].append(_r(med))
        out["q25"].append(_r(q25))
        out["q75"].append(_r(q75))
        out["n"].append(int(np.isfinite(mat[:, j]).sum()))
    return out


def feature_block(frame: pd.DataFrame, weights: np.ndarray, columns: list[str]) -> dict[str, Any]:
    """Robust stats for every column with a finite, weighted value (mix rows per :func:`mix_factor`)."""
    out = {}
    for col in columns:
        if col not in frame:
            continue
        vals = pd.to_numeric(frame[col], errors="coerce").to_numpy(dtype=float)
        cw = column_weights(frame, weights, col)
        if (np.isfinite(vals) & (cw > 0)).any():
            out[col] = robust_stats(vals, cw)
    return out


def categorical_block(frame: pd.DataFrame, weights: np.ndarray, column: str) -> dict[str, float]:
    """Weighted share of each value of a categorical feature."""
    if column not in frame or not len(frame):
        return {}
    weights = column_weights(frame, weights, column)
    if weights.sum() <= 0:
        return {}
    shares = pd.Series(weights, index=frame.index).groupby(frame[column]).sum()
    return {str(k): round(float(v / shares.sum()), 3) for k, v in shares.items() if v > 0}


def pitch_curve_arrays(frame: pd.DataFrame) -> pd.Series:
    """Per-file pitch curve with the fitted end note appended (for :func:`median_curve`)."""
    if "pitch_midi_arr" not in frame:
        return pd.Series([None] * len(frame), index=frame.index)
    return pd.Series(
        [
            None if np.ndim(a) == 0 else np.append(np.asarray(a, dtype=float), e)
            for a, e in zip(frame["pitch_midi_arr"], frame["pitch_end_midi"], strict=True)
        ],
        index=frame.index,
    )


REFIT_VERSION = 2
FIT_COLUMNS = (
    "pitch_fit_ok",
    "pitch_start_midi",
    "pitch_end_midi",
    "pitch_start_hz",
    "pitch_end_hz",
    "pitch_drop_st",
    "pitch_tau_ms",
    "pitch_curvature",
    "pitch_settle_ms",
    "pitch_fit_rmse_cents",
)


def curve_fingerprint(m: np.ndarray) -> str:
    """Short fingerprint of a pitch curve (length, voiced frames, sum)."""
    ok = np.isfinite(m)
    return f"{len(m)}:{int(ok.sum())}:{float(m[ok].sum()):.3f}"


def refit_pitch(feats: pd.DataFrame, private: Path) -> pd.DataFrame:
    """Recompute the pitch envelope fit from the cached per-frame curves.

    Cached by id, version and a fingerprint of the curve (a re-analysed file gets a new fit). Lets
    the fit rules evolve without decoding the library again.
    """
    from kicklab.features.pitch import HOP_MS, fit_envelope

    path = private / "pitch_refit.parquet"
    cache = (
        pd.read_parquet(path) if path.is_file() else pd.DataFrame(columns=["id", "refit_version", "curve_fp"])
    )
    if "curve_fp" not in cache:
        cache["curve_fp"] = None
    cache = cache[cache["refit_version"].eq(REFIT_VERSION)] if len(cache) else cache
    have = dict(zip(cache["id"], cache["curve_fp"], strict=True))
    curves = feats.loc[feats["pitch_midi_arr"].map(np.ndim) > 0, ["id", "pitch_midi_arr"]]
    rows = []
    for ident, arr in zip(curves["id"], curves["pitch_midi_arr"], strict=True):
        m = np.asarray(arr, dtype=float)
        fp = curve_fingerprint(m)
        if have.get(ident) == fp:
            continue
        fit = fit_envelope(np.arange(len(m)) * HOP_MS, m)
        rows.append(
            {"id": ident, "refit_version": REFIT_VERSION, "curve_fp": fp} | {c: fit[c] for c in FIT_COLUMNS}
        )
    if rows:
        cache = pd.concat([cache, pd.DataFrame(rows)], ignore_index=True).drop_duplicates("id", keep="last")
        cache.to_parquet(path, index=False)
        LOG.info("re-fitted %d pitch envelopes", len(rows))
    fits = cache.drop(columns=["refit_version", "curve_fp"]).set_index("id")
    out = feats.drop(columns=[c for c in FIT_COLUMNS if c in feats]).merge(
        fits, left_on="id", right_index=True, how="left"
    )
    return out


def build_frame(private: Path) -> pd.DataFrame:
    """Join the feature cache with the classification (style, weights) on anonymised ids.

    Accepted mix estimates (``kicklab extract-mix``) are appended with ``source = "mix"``.
    """
    from kicklab.mixextract import load_mix_features

    classified = pd.read_parquet(private / "classified.parquet")
    selected = select_jobs(classified)[["id", "primary_style", "styles", "analysis_weight", "bpm", "key"]]
    feats = load_cache(private)
    feats = refit_pitch(feats[feats["error"].eq("")], private)
    frame = feats.merge(selected, on="id", how="inner").assign(source="library")
    mix = load_mix_features(private)
    if len(mix):
        mix = mix[mix["accepted"].astype(bool) & mix["error"].fillna("").eq("")]
        LOG.info("%d accepted mix estimates", len(mix))
        frame = pd.concat([frame, mix.assign(styles=mix["primary_style"])], ignore_index=True)
    frame["pitch_first_above_tail_st"] = first_above_tail(frame)
    return frame


def first_above_tail(frame: pd.DataFrame) -> np.ndarray:
    """Model-free drop: pitch at the first tracked frame minus the tail pitch, in semitones."""
    out = np.full(len(frame), np.nan)
    if "pitch_midi_arr" not in frame or "pitch_tail_midi" not in frame:
        return out
    for i, (arr, tail) in enumerate(zip(frame["pitch_midi_arr"], frame["pitch_tail_midi"], strict=True)):
        if np.ndim(arr) == 0 or not np.isfinite(tail):
            continue
        a = np.asarray(arr, dtype=float)
        ok = np.flatnonzero(np.isfinite(a))
        if len(ok):
            out[i] = a[ok[0]] - tail
    return out


def stub_doc(name: str, family: str, reason: str) -> dict[str, Any]:
    """Head of a target without measured samples (D-182): marker, reason and the hypothesis only."""
    return {
        "schema_version": SCHEMA_VERSION,
        "style": name,
        "family": family,
        "no_samples": True,
        "reason": reason,
        "hypothesis_id": name,
        "hypothesis": HYPOTHESES.get(name, ""),
    }


def style_target(name: str, family: str, frame: pd.DataFrame, columns: list[str]) -> dict[str, Any]:
    """Target document of one style (all categories of that primary style)."""
    full = frame[frame["category"].isin(FULL_CATEGORIES)]
    w = full["analysis_weight"].to_numpy(dtype=float)
    mix = is_mix(full)
    n_lib = int((~mix).sum())
    if not len(full):  # nothing measured: a stub, never "samples": 0 next to empty statistics
        doc: dict[str, Any] = stub_doc(name, family, REASON_BRIEF_ONLY) | {"source": "brief"}
    else:
        doc = {
            "schema_version": SCHEMA_VERSION,
            "style": name,
            "family": family,
            "no_samples": False,
            "hypothesis": HYPOTHESES.get(name, ""),
            "samples": round(float(w.sum()), 2),
            "files": len(full),
            "verified_by_data": bool(n_lib >= 10),
            "source": "library",
        }
    if mix.any():
        doc["source"] = "mix_extracted" if not n_lib else "library+mix_extracted"
        if n_lib < 10:
            doc["verified_by_data"] = "partial"
        doc["mix"] = mix_summary(full[mix], columns)
    bpm_doc = bpm_block(name, full, w)
    if bpm_doc:
        doc |= bpm_doc
    if len(full):
        doc["notes"] = (
            "Pitch fit statistics cover the tracked frames only (from pitch_first_ms). Layered kicks often "
            "hold the tail note from the first trackable frame; pitch_drop_when_tracked summarises the kicks "
            f"whose first tracked frame is at least {DROP_TRACKED_ST:.0f} semitones above the tail."
        )
    if len(full):
        medoids, outliers = medoids_and_outliers(full, w)
        doc["features"] = feature_block(full, w, columns)
        doc["gate_type_share"] = categorical_block(full, w, "seg_gate_type")
        if "pitch_first_above_tail_st" not in full:
            full = full.assign(pitch_first_above_tail_st=first_above_tail(full))
        above = full["pitch_first_above_tail_st"].to_numpy(dtype=float)
        known = np.isfinite(above)
        drops = known & (above >= DROP_TRACKED_ST)
        doc["pitch_drop_tracked_share"] = _r(float(w[drops].sum() / w[known].sum())) if known.any() else None
        if drops.sum() >= 3:
            fits = drops & (full["pitch_fit_ok"].eq(1).to_numpy() if "pitch_fit_ok" in full else True)
            doc["pitch_drop_when_tracked"] = feature_block(full[fits], w[fits], list(DROP_FEATURES))
        doc["pitch_curve_semitones_above_end"] = median_curve(
            pitch_curve_arrays(full), w, np.array([]), "end"
        )
        doc["rms_envelope_db_below_peak"] = median_curve(full.get("env_db_arr"), w, ENV_GRID_MS, "peak")
        doc["harmonic_profile_db"] = _median_array(full.get("harm_profile_arr"), w)
        doc["medoids"] = medoids
        doc["outliers"] = outliers
    layers = {}
    for layer, cats in LAYERS.items():
        part = frame[frame["category"].isin(cats)]
        if len(part):
            pw = part["analysis_weight"].to_numpy(dtype=float)
            medoids, _ = medoids_and_outliers(part, pw)
            layers[layer] = {
                "samples": round(float(pw.sum()), 2),
                "files": len(part),
                "features": feature_block(part, pw, [c for c in columns if c in LAYER_FEATURES]),
                "medoids": medoids,
            }
    if layers:
        doc["layers"] = layers
    loops = frame[frame["category"].isin(LOOP_CATEGORIES)]
    if len(loops):
        lw = loops["analysis_weight"].to_numpy(dtype=float)
        doc["time_structure"] = {
            "samples": round(float(lw.sum()), 2),
            "files": len(loops),
            "features": feature_block(loops, lw, list(LOOP_FEATURES)),
        }
    return doc


def bpm_block(name: str, full: pd.DataFrame, weights: np.ndarray) -> dict[str, Any]:
    """Measured BPM statistics and, where it disagrees with BRIEF 4, a note (the brief is kept)."""
    if "bpm" not in full or not len(full):
        return {}
    bpm = pd.to_numeric(full["bpm"], errors="coerce").to_numpy(dtype=float)
    if not np.isfinite(bpm).any():
        return {}
    st = robust_stats(bpm, weights)
    out: dict[str, Any] = {"bpm": st}
    brief = BRIEF_BPM.get(name)
    if brief and not brief[0] <= st["median"] <= brief[1]:
        ok = np.isfinite(bpm)
        out["bpm_note"] = (
            f"Measured BPM ({bpm[ok].min():.0f} to {bpm[ok].max():.0f}, median {st['median']:.0f}, "
            f"{st['n']} kicks with a BPM) lies outside the BRIEF 4 range of {brief[0]:.0f} to "
            f"{brief[1]:.0f}. The measured range is kept; the brief is unchanged."
        )
    return out


def mix_summary(mix: pd.DataFrame, columns: list[str]) -> dict[str, Any]:
    """Counts and quality of the mix estimates of one style, and the features they do not inform."""
    ones = np.ones(len(mix))

    def stats(col: str) -> dict[str, Any] | None:
        if col not in mix:
            return None
        return robust_stats(pd.to_numeric(mix[col], errors="coerce").to_numpy(dtype=float), ones)

    return {
        "tracks": int(mix["track"].nunique()) if "track" in mix else None,
        "drops": int(mix[["track", "drop"]].drop_duplicates().shape[0]) if "drop" in mix else None,
        "estimates": len(mix),
        "hits_averaged": int(mix["n_hits"].sum()) if "n_hits" in mix else None,
        "average_residual_db": stats("average_residual_db"),
        "bpm": stats("bpm"),
        "weight_per_estimate": _r(float(mix["analysis_weight"].median())),
        "excluded_features": sorted(c for c in columns if mix_factor(c) == 0.0),
        "down_weighted_features": sorted(c for c in columns if 0.0 < mix_factor(c) < 1.0),
        "notes": (
            "Synchronous averages of beat-aligned kicks from song drops. Absolute level, stereo, transient, "
            "beat-bounded length and gate, and retriggers are excluded; high-frequency and noise features "
            f"count at {MIX_CAUTION_FACTOR:g} of the mix weight; the RMS envelope ends at the next beat."
        ),
    }


def base_bpm(frame: pd.DataFrame, style: str) -> float:
    """Weighted median BPM (from file names) of a style's library full kicks."""
    rows = frame[frame["primary_style"].eq(style) & frame["category"].isin(FULL_CATEGORIES) & ~is_mix(frame)]
    if "bpm" not in rows or not len(rows):
        return DEFAULT_BASE_BPM
    bpm = pd.to_numeric(rows["bpm"], errors="coerce").to_numpy(dtype=float)
    med = weighted_quantiles(bpm, rows["analysis_weight"].to_numpy(dtype=float), [0.5])[0]
    return med if np.isfinite(med) else DEFAULT_BASE_BPM


def _scale_stats(st: dict[str, Any], k: float, cap: float | None = None) -> dict[str, Any]:
    def f(v: float | None) -> float | None:
        if v is None:
            return None
        out = v * k
        return _r(min(out, cap) if cap is not None else out)

    return st | {
        "median": f(st["median"]),
        "iqr": [f(v) for v in st["iqr"]],
        "p05_p95": [f(v) for v in st["p05_p95"]],
    }


def scale_features(features: dict[str, Any], scale: float, beat_ms: float) -> dict[str, Any]:
    """Stretch the time features by ``scale`` (slopes by its inverse); clamp lengths to one beat."""
    out = {}
    for col, st in features.items():
        if col in TEMPO_SCALED:
            out[col] = _scale_stats(st, scale, beat_ms if col in BEAT_CLAMPED else None)
        elif col in TEMPO_INVERSE:
            out[col] = _scale_stats(st, 1.0 / scale)
        else:
            out[col] = st
    return out


def _derived_shell(name: str, family: str, base: dict[str, Any]) -> dict[str, Any]:
    keep = ("features", "gate_type_share", "pitch_drop_tracked_share", "pitch_drop_when_tracked")
    doc = stub_doc(name, family, REASON_DERIVED) | {"verified_by_data": False, "source": "derived"}
    return doc | {k: base[k] for k in keep if k in base}


def derive_tempo(
    name: str, family: str, base: dict[str, Any], base_bpm_value: float, bpm_range: tuple[float, float]
) -> dict[str, Any]:
    """Target of a faster style from a measured one: time features and curves scaled by the tempo ratio."""
    centre = 0.5 * (bpm_range[0] + bpm_range[1])
    scale = base_bpm_value / centre
    beat_ms = 60000.0 / centre
    doc = _derived_shell(name, family, base)
    doc |= {
        "derived_from": base["style"],
        "tempo_scale": _r(scale),
        "base_bpm": _r(base_bpm_value),
        "bpm_range": list(bpm_range),
        "notes": (
            f"Derived from {base['style']} ({base['files']} library kicks) by tempo rescaling: time features "
            f"and curve time axes x{scale:.3f}, lengths clamped to one beat ({beat_ms:.0f} ms). Not measured."
        ),
    }
    if "features" in doc:
        doc["features"] = scale_features(doc["features"], scale, beat_ms)
    if "pitch_drop_when_tracked" in doc:
        doc["pitch_drop_when_tracked"] = scale_features(doc["pitch_drop_when_tracked"], scale, beat_ms)
    for key in ("pitch_curve_semitones_above_end", "rms_envelope_db_below_peak"):
        curve = base.get(key)
        if curve:
            doc[key] = curve | {"t_ms": [_r(t * scale) for t in curve["t_ms"]]}
    if "harmonic_profile_db" in base:
        doc["harmonic_profile_db"] = base["harmonic_profile_db"]
    return doc


def derive_blend(
    name: str, family: str, body: dict[str, Any], texture: dict[str, Any], bpm_range: tuple[float, float]
) -> dict[str, Any]:
    """Target from a body style with the noise and texture features of another style."""
    doc = _derived_shell(name, family, body)
    feats = dict(doc.get("features", {}))
    for col, st in texture.get("features", {}).items():
        if col in TEXTURE_FEATURES or col.startswith(TEXTURE_PREFIXES):
            feats[col] = st
    doc |= {
        "features": feats,
        "derived_from": [body["style"], texture["style"]],
        "bpm_range": list(bpm_range),
        "notes": (
            f"Derived: body, pitch and envelope from {body['style']} ({body['files']} library kicks); "
            "harmonic, noise, modulation and resonance features from "
            f"{texture['style']} ({texture['files']}). Not measured."
        ),
    }
    for key in ("pitch_curve_semitones_above_end", "rms_envelope_db_below_peak"):
        if key in body:
            doc[key] = body[key]
    if "harmonic_profile_db" in texture:
        doc["harmonic_profile_db"] = texture["harmonic_profile_db"]
    return doc


def _median_array(arrays: pd.Series | None, weights: np.ndarray) -> list[float | None]:
    if arrays is None:
        return []
    rows = [(np.asarray(a, dtype=float), w) for a, w in zip(arrays, weights, strict=True) if np.ndim(a) > 0]
    if not rows:
        return []
    mat = np.vstack([r for r, _ in rows])
    wv = np.array([w for _, w in rows])
    return [_r(weighted_quantiles(mat[:, j], wv, [0.5])[0]) for j in range(mat.shape[1])]


def write_targets(frame: pd.DataFrame, out_dir: Path = TARGETS_DIR) -> dict[str, int]:
    """Write one JSON per style of the keyword YAML; returns files per style."""
    styles = yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))["styles"]
    out_dir.mkdir(parents=True, exist_ok=True)
    columns = [c for c in scalar_columns(frame) if c not in {"analysis_weight", "bpm"}]
    has_full = frame["category"].isin(FULL_CATEGORIES)
    docs: dict[str, dict[str, Any]] = {}
    for name, spec in styles.items():
        rows = frame[frame["primary_style"].eq(name)]
        alias = DATA_ALIASES.get(name)
        if alias and not (has_full & frame["primary_style"].eq(name)).any():
            if (has_full & frame["primary_style"].eq(alias)).any():
                rows = frame[frame["primary_style"].eq(alias)]
                docs[name] = style_target(name, spec["family"], rows, columns) | {"data_from": alias}
                continue
        docs[name] = style_target(name, spec["family"], rows, columns)
    for name, (base, bpm_range) in TEMPO_DERIVED.items():
        if name in docs and is_stub(docs[name]) and docs.get(base, {}).get("files"):
            bpm = base_bpm(frame, base)
            docs[name] = derive_tempo(name, styles[name]["family"], docs[base], bpm, bpm_range)
    for name, (body, texture, bpm_range) in BLEND_DERIVED.items():
        measured = docs.get(body, {}).get("files") and docs.get(texture, {}).get("files")
        if name in docs and is_stub(docs[name]) and measured:
            docs[name] = derive_blend(name, styles[name]["family"], docs[body], docs[texture], bpm_range)
    for name, note in BRIEF_ONLY_NOTES.items():
        if name in docs and docs[name]["source"] == "brief":
            docs[name]["notes"] = note
    counts = {}
    for name, doc in docs.items():
        (out_dir / f"{name}.json").write_text(
            json.dumps(doc, indent=1, allow_nan=False) + "\n", encoding="utf-8"
        )
        counts[name] = doc.get("files", 0)
    return counts


def run_targets() -> int:
    """CLI entry: build the joined frame and write every style target."""
    private = private_dir()
    if not features_dir(private).is_dir():
        LOG.error("no feature cache: run `kicklab analyze` first")
        return 2
    frame = build_frame(private)
    counts = write_targets(frame)
    LOG.info("wrote %d target files (%d with samples)", len(counts), sum(v > 0 for v in counts.values()))
    return 0
