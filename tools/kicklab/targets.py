"""``kicklab targets``: anonymised per-style target ranges (BRIEF 5) in ``data/targets/<style>.json``.

Statistics are weighted (a pitched-copy group counts as one sample). Full kicks define the style
targets; kick parts give per-layer targets; loops and rolls give time structure only. Every style of
the keyword YAML gets a file, with ``"samples": 0`` and its BRIEF 4 hypothesis when nothing matched.
Only anonymised ids and statistics are written.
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

LOG = logging.getLogger("kicklab.targets")

SCHEMA_VERSION = 1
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
        "weighted_n": _r(float(weights[ok].sum()), 2),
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
        if arr is None:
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
    """Robust stats for every column with at least one finite value."""
    out = {}
    for col in columns:
        if col not in frame:
            continue
        vals = pd.to_numeric(frame[col], errors="coerce").to_numpy(dtype=float)
        if np.isfinite(vals).any():
            out[col] = robust_stats(vals, weights)
    return out


def categorical_block(frame: pd.DataFrame, weights: np.ndarray, column: str) -> dict[str, float]:
    """Weighted share of each value of a categorical feature."""
    if column not in frame or not len(frame):
        return {}
    shares = pd.Series(weights, index=frame.index).groupby(frame[column]).sum()
    return {str(k): round(float(v / shares.sum()), 3) for k, v in shares.items()}


def pitch_curve_arrays(frame: pd.DataFrame) -> pd.Series:
    """Per-file pitch curve with the fitted end note appended (for :func:`median_curve`)."""
    if "pitch_midi_arr" not in frame:
        return pd.Series([None] * len(frame), index=frame.index)
    return pd.Series(
        [
            None if a is None else np.append(np.asarray(a, dtype=float), e)
            for a, e in zip(frame["pitch_midi_arr"], frame["pitch_end_midi"], strict=True)
        ],
        index=frame.index,
    )


REFIT_VERSION = 1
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


def refit_pitch(feats: pd.DataFrame, private: Path) -> pd.DataFrame:
    """Recompute the pitch envelope fit from the cached per-frame curves (cached by id and version).

    Lets the fit rules evolve without decoding the library again.
    """
    from kicklab.features.pitch import HOP_MS, fit_envelope

    path = private / "pitch_refit.parquet"
    cache = pd.read_parquet(path) if path.is_file() else pd.DataFrame(columns=["id", "refit_version"])
    cache = cache[cache["refit_version"].eq(REFIT_VERSION)] if len(cache) else cache
    todo = feats.loc[
        ~feats["id"].isin(set(cache["id"])) & feats["pitch_midi_arr"].notna(), ["id", "pitch_midi_arr"]
    ]
    rows = []
    for ident, arr in zip(todo["id"], todo["pitch_midi_arr"], strict=True):
        m = np.asarray(arr, dtype=float)
        fit = fit_envelope(np.arange(len(m)) * HOP_MS, m)
        rows.append({"id": ident, "refit_version": REFIT_VERSION} | {c: fit[c] for c in FIT_COLUMNS})
    if rows:
        cache = pd.concat([cache, pd.DataFrame(rows)], ignore_index=True)
        cache.to_parquet(path, index=False)
        LOG.info("re-fitted %d pitch envelopes", len(rows))
    fits = cache.drop(columns="refit_version").set_index("id")
    out = feats.drop(columns=[c for c in FIT_COLUMNS if c in feats]).merge(
        fits, left_on="id", right_index=True, how="left"
    )
    return out


def build_frame(private: Path) -> pd.DataFrame:
    """Join the feature cache with the classification (style, weights) on anonymised ids."""
    classified = pd.read_parquet(private / "classified.parquet")
    selected = select_jobs(classified)[["id", "primary_style", "styles", "analysis_weight", "bpm", "key"]]
    feats = load_cache(private)
    feats = refit_pitch(feats[feats["error"].eq("")], private)
    feats["pitch_first_above_tail_st"] = first_above_tail(feats)
    return feats.merge(selected, on="id", how="inner")


def first_above_tail(frame: pd.DataFrame) -> np.ndarray:
    """Model-free drop: pitch at the first tracked frame minus the tail pitch, in semitones."""
    out = np.full(len(frame), np.nan)
    if "pitch_midi_arr" not in frame or "pitch_tail_midi" not in frame:
        return out
    for i, (arr, tail) in enumerate(zip(frame["pitch_midi_arr"], frame["pitch_tail_midi"], strict=True)):
        if arr is None or not np.isfinite(tail):
            continue
        a = np.asarray(arr, dtype=float)
        ok = np.flatnonzero(np.isfinite(a))
        if len(ok):
            out[i] = a[ok[0]] - tail
    return out


def style_target(name: str, family: str, frame: pd.DataFrame, columns: list[str]) -> dict[str, Any]:
    """Target document of one style (all categories of that primary style)."""
    full = frame[frame["category"].isin(FULL_CATEGORIES)]
    w = full["analysis_weight"].to_numpy(dtype=float)
    doc: dict[str, Any] = {
        "schema_version": SCHEMA_VERSION,
        "style": name,
        "family": family,
        "hypothesis": HYPOTHESES.get(name, ""),
        "samples": round(float(w.sum()), 2),
        "files": len(full),
        "verified_by_data": bool(len(full) >= 10),
    }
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


def _median_array(arrays: pd.Series | None, weights: np.ndarray) -> list[float | None]:
    if arrays is None:
        return []
    rows = [(np.asarray(a, dtype=float), w) for a, w in zip(arrays, weights, strict=True) if a is not None]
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
    counts = {}
    for name, spec in styles.items():
        doc = style_target(name, spec["family"], frame[frame["primary_style"].eq(name)], columns)
        (out_dir / f"{name}.json").write_text(
            json.dumps(doc, indent=1, allow_nan=False) + "\n", encoding="utf-8"
        )
        counts[name] = doc["files"]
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
