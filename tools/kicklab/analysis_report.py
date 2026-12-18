"""``kicklab report``: generated tables and plots of ``docs/02_analysis_report.md`` (public).

Only the part between ``<!-- auto:begin -->`` and ``<!-- auto:end -->`` is generated; the hand-written
findings around it are kept. Everything shown is aggregated or anonymised: style names, statistics
and ``ref_`` ids. Plots carry no file or pack names.
"""

from __future__ import annotations

import io
import logging
import warnings
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd

from kicklab.analyze import LOOP_CATEGORIES
from kicklab.config import REPO_ROOT, TARGETS_DIR, private_dir
from kicklab.features.spectral import MEL_BANDS, MEL_FMAX, MEL_FMIN, MEL_HOP_MS
from kicklab.targets_io import is_stub, load_all

LOG = logging.getLogger("kicklab.report")

REPORT = REPO_ROOT / "docs" / "02_analysis_report.md"
IMG_DIR = REPO_ROOT / "docs" / "img" / "analysis"
BEGIN, END = "<!-- auto:begin -->", "<!-- auto:end -->"
MIN_PLOT_FILES = 5
# Per-style section heading, image path (relative to docs/) and alt text: the report tests read them.
STYLE_HEADING = "#### {name}"
STYLE_IMAGE = "img/analysis/{name}.png"
STYLE_IMAGE_ALT = "{name}: tracked pitch curves and average spectrogram"
SHARED_IMAGES = ("overview", "clusters")
MAX_CURVES = 80
FIT_MAX_ERR = 50.0
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
BLUE_LIGHT, BLUE, BLUE_DARK, BLUE_BAND = "#84b9f3", "#257de0", "#1757ac", "#cce3fd"

# Columns of the per-style overview table: (feature, header, format, transform)
OVERVIEW = [
    ("pitch_tail_midi", "tail note", "note", None),
    ("pitch_first_ms", "tracked from ms", "{:.0f}", None),
    ("pitch_first_above_tail_st", "first frame above tail st", "{:.1f}", None),
    ("seg_useful_ms", "length ms", "{:.0f}", None),
    ("seg_tok_ms", "tok ms", "{:.0f}", None),
    ("spec_centroid_tail_hz", "tail centroid Hz", "{:.0f}", None),
    ("harm_odd_even_db", "odd/even dB", "{:+.1f}", None),
    ("harm_hnr_db", "HNR dB", "{:.0f}", None),
    ("am_depth_db", "AM dB", "{:.1f}", None),
    ("fm_depth_cents", "FM c", "{:.0f}", None),
    ("stereo_sm_60_120_db", "side/mid 60-120 Hz dB", "{:.0f}", None),
    ("stereo_sm_1000_2000_db", "side/mid 1-2 kHz dB", "{:.0f}", None),
]
DETAIL = [
    ("lufs_momentary_max", "momentary LUFS max", "{:.1f}"),
    ("true_peak_dbtp", "true peak dBTP", "{:.1f}"),
    ("crest_db", "true peak minus momentary dB", "{:.1f}"),
    ("seg_tok_ms", "tok length ms", "{:.1f}"),
    ("seg_tok_contrast_db", "tok contrast dB", "{:.1f}"),
    ("seg_boundary_ms", "punch/tail boundary ms", "{:.0f}"),
    ("seg_useful_ms", "useful length ms", "{:.0f}"),
    ("seg_hold_ms", "gate hold ms", "{:.0f}"),
    ("seg_release_ms", "gate release ms", "{:.0f}"),
    ("pitch_first_ms", "pitch tracked from ms", "{:.0f}"),
    ("pitch_first_above_tail_st", "first tracked frame above tail st", "{:.1f}"),
    ("pitch_start_hz", "fitted start Hz (extrapolated to onset)", "{:.0f}"),
    ("pitch_end_hz", "pitch end Hz", "{:.1f}"),
    ("pitch_tau_ms", "pitch time constant ms", "{:.0f}"),
    ("pitch_curvature", "pitch curvature", "{:.2f}"),
    ("pitch_settle_ms", "pitch settle ms (within 1 st)", "{:.0f}"),
    ("pitch_fit_rmse_cents", "pitch fit error cents", "{:.0f}"),
    ("spec_centroid_punch_hz", "punch centroid Hz", "{:.0f}"),
    ("spec_centroid_tail_hz", "tail centroid Hz", "{:.0f}"),
    ("spec_rolloff_tail_hz", "tail rolloff 85 % Hz", "{:.0f}"),
    ("spec_flatness_tail", "tail flatness", "{:.3f}"),
    ("harm_hnr_db", "harmonic to inharmonic dB", "{:.1f}"),
    ("harm_odd_even_db", "odd/even harmonics dB", "{:+.1f}"),
    ("harm_count_minus30db", "harmonics within 30 dB", "{:.0f}"),
    ("bell_1_hz", "strongest bell Hz", "{:.0f}"),
    ("res_peak_1_hz", "strongest residual resonance Hz", "{:.0f}"),
    ("comb_strength", "comb cepstral strength", "{:.1f}"),
    ("comb_delay_ms", "comb delay ms", "{:.2f}"),
    ("retrig_count", "secondary onsets", "{:.1f}"),
    ("am_rate_hz", "tail AM rate Hz", "{:.1f}"),
    ("am_depth_db", "tail AM depth dB", "{:.1f}"),
    ("am_depth_pct", "tail AM depth %", "{:.0f}"),
    ("fm_rate_hz", "tail FM rate Hz", "{:.1f}"),
    ("fm_depth_cents", "tail FM depth cents", "{:.0f}"),
    ("stereo_sm_db", "side/mid dB", "{:.1f}"),
    ("stereo_sm_60_120_db", "side/mid 60 to 120 Hz dB", "{:.1f}"),
    ("stereo_crossover_hz", "mono crossover Hz (side/mid above -20 dB; 20000 = mono)", "{:.0f}"),
    ("key_dev_cents", "tail vs key token cents", "{:+.0f}"),
]


def note_name(midi: float | None) -> str:
    """MIDI number to a note name with octave (C4 = 60), rounded to the nearest semitone."""
    if midi is None or not np.isfinite(midi):
        return "n/a"
    m = round(midi)
    return f"{NOTE_NAMES[m % 12]}{m // 12 - 1}"


def fmt(value: float | None, spec: str) -> str:
    """Format a statistic (``note`` gives a note name)."""
    if value is None or (isinstance(value, float) and not np.isfinite(value)):
        return "n/a"
    return note_name(value) if spec == "note" else spec.format(value)


def load_targets(directory: Path = TARGETS_DIR) -> dict[str, dict[str, Any]]:
    """All target documents keyed by style (stubs included: the report describes them)."""
    return load_all(directory)


# --------------------------------------------------------------------------- plots


def _style_axes(ax: Any) -> None:
    ax.grid(True, color=GRID, linewidth=0.6)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color(INK2)
    ax.tick_params(colors=INK2, labelsize=7)
    ax.xaxis.label.set_color(INK)
    ax.yaxis.label.set_color(INK)


def _render_png(fig: Any) -> bytes:
    """PNG bytes of a figure without text chunks (matplotlib adds a "Software" chunk by default)."""
    buf = io.BytesIO()
    fig.savefig(buf, format="png", dpi=90, metadata={"Software": None})
    return buf.getvalue()


def _save(fig: Any, path: Path) -> None:
    """Save a compact PNG (palette-quantised when Pillow is available)."""
    buf = io.BytesIO(_render_png(fig))
    try:
        from PIL import Image

        buf.seek(0)
        Image.open(buf).convert("RGB").quantize(colors=256, method=Image.Quantize.MEDIANCUT).save(
            path, optimize=True
        )
    except ImportError:
        path.write_bytes(buf.getvalue())


def style_figure(name: str, frame: pd.DataFrame, path: Path, seed: int = 0) -> None:
    """Overlaid tracked pitch curves (semitones above the tail note) and the average spectrogram."""
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import LinearSegmentedColormap

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(9.0, 3.0), gridspec_kw={"width_ratios": [1, 1.15]})
    rng = np.random.default_rng(seed)
    grid = np.arange(0, 600, 5.0)
    mat = measured_curves(frame, grid)
    pick = rng.choice(len(mat), size=min(MAX_CURVES, len(mat)), replace=False) if len(mat) else []
    for i in pick:
        ax1.plot(grid, mat[i], color=BLUE_LIGHT, linewidth=0.6, alpha=0.5)
    if len(mat) >= 3:
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", RuntimeWarning)
            q25, med, q75 = (np.nanpercentile(mat, q, axis=0) for q in (25, 50, 75))
            enough = np.isfinite(mat).sum(axis=0) >= max(
                5, 0.2 * len(mat)
            )  # median only where most curves exist
            q25, med, q75 = (np.where(enough, v, np.nan) for v in (q25, med, q75))
        ax1.fill_between(grid, q25, q75, color=BLUE_BAND, alpha=0.6, linewidth=0)
        ax1.plot(grid, med, color=BLUE_DARK, linewidth=2.0)
    ax1.set_xlim(0, 600)
    ax1.set_ylim(-4, 40)
    ax1.set_xlabel("ms after onset", fontsize=8)
    ax1.set_ylabel("tracked pitch, st above tail note", fontsize=8)
    _style_axes(ax1)

    imgs, ws = [], []
    for raw, w in zip(frame["mel_img"], frame["analysis_weight"], strict=True):
        if isinstance(raw, bytes | bytearray) and len(raw) == 100 * MEL_BANDS:
            imgs.append(np.frombuffer(raw, dtype=np.uint8).reshape(100, MEL_BANDS) / 2.0 - 96.0)
            ws.append(w)
    if imgs:
        avg = np.average(np.stack(imgs), axis=0, weights=np.asarray(ws))
        cmap = LinearSegmentedColormap.from_list("seq_blue", ["#ffffff", BLUE_BAND, BLUE, "#0e3d7e"])
        hz_edges = _mel_edges_hz()
        t_edges = np.arange(101) * MEL_HOP_MS
        mesh = ax2.pcolormesh(t_edges, hz_edges, avg.T, cmap=cmap, vmin=-72, vmax=0, shading="flat")
        ax2.set_yscale("log")
        ticks = [50, 100, 200, 500, 1000, 2000, 5000, 10000]
        ax2.set_yticks(ticks, [f"{f // 1000}k" if f >= 1000 else str(f) for f in ticks])
        ax2.minorticks_off()
        cbar = fig.colorbar(mesh, ax=ax2, pad=0.02)
        cbar.ax.tick_params(labelsize=7, colors=INK2)
        cbar.set_label("dB re. image max", fontsize=7, color=INK)
    ax2.set_xlabel("ms after onset", fontsize=8)
    ax2.set_ylabel("Hz", fontsize=8)
    for side in ("top", "right"):
        ax2.spines[side].set_visible(False)
    ax2.tick_params(colors=INK2, labelsize=7)
    fig.tight_layout()
    _save(fig, path)
    plt.close(fig)


def measured_curves(frame: pd.DataFrame, grid: np.ndarray) -> np.ndarray:
    """Tracked pitch curves (consensus plus sweep frames) in semitones above each tail note, NaN gaps."""
    rows = []
    for arr, tail in zip(frame["pitch_midi_arr"], frame["pitch_tail_midi"], strict=True):
        if arr is None or not np.isfinite(tail):
            continue
        a = np.asarray(arr, dtype=float)[: len(grid)] - tail
        if np.isfinite(a).sum() >= 3:
            rows.append(np.concatenate([a, np.full(len(grid) - len(a), np.nan)]))
    return np.vstack(rows) if rows else np.zeros((0, len(grid)))


def fitted_envelopes(frame: pd.DataFrame, grid: np.ndarray, max_err_cents: float = FIT_MAX_ERR) -> np.ndarray:
    """Fitted pitch envelopes in semitones above the end note (fits under ``max_err_cents`` only)."""
    from kicklab.features.pitch import envelope_model

    cols = ["pitch_drop_st", "pitch_tau_ms", "pitch_curvature", "pitch_fit_rmse_cents"]
    ok = frame[cols].notna().all(axis=1) & (frame["pitch_fit_rmse_cents"] <= max_err_cents)
    rows = [
        envelope_model(grid, 0.0, r.pitch_drop_st, r.pitch_tau_ms, r.pitch_curvature)
        for r in frame.loc[ok, cols].itertuples(index=False)
    ]
    return np.vstack(rows) if rows else np.zeros((0, len(grid)))


def _mel_edges_hz() -> np.ndarray:
    """Band edges in Hz of the mel image (half-way between centres, clamped to the range)."""
    import librosa

    centres = librosa.mel_frequencies(n_mels=MEL_BANDS + 2, fmin=MEL_FMIN, fmax=MEL_FMAX)[1:-1]
    mids = np.sqrt(centres[:-1] * centres[1:])
    return np.concatenate([[MEL_FMIN], mids, [MEL_FMAX]])


def overview_figure(frame: pd.DataFrame, styles: list[str], path: Path) -> None:
    """Tail note, useful length and tail centroid per style (box plots, one panel each)."""
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, axes = plt.subplots(1, 3, figsize=(10.5, 0.28 * len(styles) + 1.2), sharey=True)
    panels = [
        ("pitch_tail_midi", "tail note (MIDI, 29 = F1, 36 = C2)", None),
        ("seg_useful_ms", "useful length ms", "log"),
        ("spec_centroid_tail_hz", "tail spectral centroid Hz", "log"),
    ]
    for ax, (col, label, scale) in zip(axes, panels, strict=True):
        data = [frame.loc[frame["primary_style"].eq(s), col].dropna().to_numpy() for s in styles]
        ax.boxplot(
            data,
            vert=False,
            widths=0.6,
            showfliers=False,
            patch_artist=True,
            boxprops={"facecolor": BLUE_BAND, "edgecolor": BLUE_DARK, "linewidth": 0.8},
            medianprops={"color": BLUE_DARK, "linewidth": 1.6},
            whiskerprops={"color": INK2, "linewidth": 0.8},
            capprops={"color": INK2, "linewidth": 0.8},
        )
        if scale:
            ax.set_xscale(scale)
        ax.set_xlabel(label, fontsize=8)
        _style_axes(ax)
    axes[0].set_yticks(range(1, len(styles) + 1), styles, fontsize=7)
    axes[0].invert_yaxis()
    fig.tight_layout()
    _save(fig, path)
    plt.close(fig)


# --------------------------------------------------------------------------- markdown


def _stat(doc: dict[str, Any], feature: str) -> float | None:
    return (doc.get("features", {}).get(feature) or {}).get("median")


def overview_table(targets: dict[str, dict[str, Any]], order: list[str]) -> list[str]:
    """One row per style with samples: counts and medians of the headline features."""
    head = ["style", "full kicks", "weighted", "parts", "loops", "hard cut"] + [
        h for _, h, _, _ in OVERVIEW[:3]
    ]
    head += ["drop tracked", "drop settle ms"] + [h for _, h, _, _ in OVERVIEW[3:]]
    lines = ["| " + " | ".join(head) + " |", "|" + "---|" * len(head)]
    for name in order:
        doc = targets[name]
        if not doc.get("files"):
            continue
        parts = sum(v["files"] for v in doc.get("layers", {}).values())
        loops = doc.get("time_structure", {}).get("files", 0)
        cut = doc.get("gate_type_share", {}).get("hard_cut")
        row = [name, str(doc["files"]), f"{doc['samples']:.0f}", str(parts), str(loops), fmt(cut, "{:.0%}")]
        row += [fmt(_stat(doc, f), spec) for f, _, spec, _ in OVERVIEW[:3]]
        settle = ((doc.get("pitch_drop_when_tracked") or {}).get("pitch_settle_ms") or {}).get("median")
        row += [fmt(doc.get("pitch_drop_tracked_share"), "{:.0%}"), fmt(settle, "{:.0f}")]
        row += [fmt(_stat(doc, f), spec) for f, _, spec, _ in OVERVIEW[3:]]
        lines.append("| " + " | ".join(row) + " |")
    return [*lines, ""]


def detail_table(doc: dict[str, Any]) -> list[str]:
    """Median, IQR and 5th to 95th percentile of the detail features of one style."""
    lines = ["| feature | median | IQR | 5 to 95 % | n |", "|---|---|---|---|---|"]
    for feat, label, spec in DETAIL:
        st = doc.get("features", {}).get(feat)
        if not st or st["median"] is None:
            continue
        iqr = " to ".join(fmt(v, spec) for v in st["iqr"])
        rng = " to ".join(fmt(v, spec) for v in st["p05_p95"])
        lines.append(f"| {label} | {fmt(st['median'], spec)} | {iqr} | {rng} | {st['n']} |")
    return [*lines, ""]


def drop_sentence(doc: dict[str, Any]) -> list[str]:
    """One line on the kicks whose pitch drop is tracked (first tracked frame 3+ st above the tail)."""
    share = doc.get("pitch_drop_tracked_share")
    drops = doc.get("pitch_drop_when_tracked") or {}
    if share is None:
        return []
    if not drops:
        return [f"Pitch drop tracked in {share:.0%} of the full kicks (too few for statistics).", ""]

    def m(feature: str, spec: str) -> str:
        return fmt((drops.get(feature) or {}).get("median"), spec)

    n = (drops.get("pitch_tau_ms") or {}).get("n", 0)
    return [
        f"Pitch drop tracked in {share:.0%} of the full kicks ({n} with a valid fit). Medians of those: "
        f"tracked from {m('pitch_first_ms', '{:.0f}')} ms at {m('pitch_first_above_tail_st', '{:.1f}')} st "
        f"above the tail, fitted start {m('pitch_start_midi', 'note')}, time constant "
        f"{m('pitch_tau_ms', '{:.0f}')} ms, curvature {m('pitch_curvature', '{:.2f}')}, within 1 st of the "
        f"tail after {m('pitch_settle_ms', '{:.0f}')} ms.",
        "",
    ]


def mix_table(targets: dict[str, dict[str, Any]], order: list[str]) -> list[str]:
    """Styles measured from kicks extracted from private song drops (synchronous averages)."""
    head = [
        "style",
        "tracks",
        "drops",
        "estimates",
        "hits averaged",
        "average residual dB",
        "BPM",
        "tail note",
        "first frame above tail st",
        "drop tracked",
        "pitch drop st (tracked)",
        "tau ms (tracked)",
        "settle ms (tracked)",
        "hold ms",
        "tail centroid Hz",
    ]
    lines = ["| " + " | ".join(head) + " |", "|" + "---|" * len(head)]
    for name in order:
        doc = targets[name]
        mix = doc.get("mix")
        if not mix or doc.get("data_from"):
            continue
        drops = doc.get("pitch_drop_when_tracked") or {}

        def d(feature: str, spec: str, drops: dict[str, Any] = drops) -> str:
            return fmt((drops.get(feature) or {}).get("median"), spec)

        row = [
            name,
            str(mix["tracks"]),
            str(mix["drops"]),
            str(mix["estimates"]),
            str(mix["hits_averaged"]),
            fmt((mix.get("average_residual_db") or {}).get("median"), "{:.1f}"),
            fmt((mix.get("bpm") or {}).get("median"), "{:.0f}"),
            fmt(_stat(doc, "pitch_tail_midi"), "note"),
            fmt(_stat(doc, "pitch_first_above_tail_st"), "{:.1f}"),
            fmt(doc.get("pitch_drop_tracked_share"), "{:.0%}"),
            d("pitch_drop_st", "{:.1f}"),
            d("pitch_tau_ms", "{:.0f}"),
            d("pitch_settle_ms", "{:.0f}"),
            fmt(_stat(doc, "seg_hold_ms"), "{:.0f}"),
            fmt(_stat(doc, "spec_centroid_tail_hz"), "{:.0f}"),
        ]
        lines.append("| " + " | ".join(row) + " |")
    if len(lines) == 2:
        return []
    return [
        "### Mix-extracted styles",
        "",
        "Kick estimates from the drops of private song sources: beat-aligned synchronous averages (one per "
        "drop and tail note), accepted when the expected residual of the average is -12 dB or lower and at "
        "least 12 hits were averaged. They count at half weight; level, stereo, transient, beat-bounded "
        "length, gate and retrigger features are excluded and high-frequency features are down-weighted. "
        "Tracked-drop columns need at least 3 estimates with a tracked drop.",
        "",
        *lines,
        "",
    ]


def derived_table(targets: dict[str, dict[str, Any]], order: list[str]) -> list[str]:
    """Styles whose targets are derived from measured ones."""
    lines = ["| style | derived from | BPM range | tempo scale |", "|---|---|---|---|"]
    for name in order:
        doc = targets[name]
        if doc.get("source") != "derived":
            continue
        base = doc["derived_from"]
        base = " + ".join(base) if isinstance(base, list) else base
        bpm = " to ".join(f"{b:.0f}" for b in doc.get("bpm_range", []))
        lines.append(f"| {name} | {base} | {bpm} | {fmt(doc.get('tempo_scale'), '{:.3f}')} |")
    if len(lines) == 2:
        return []
    return ["### Derived styles", "", *lines, ""]


def tracker_summary(frame: pd.DataFrame) -> list[str]:
    """Pitch tracker agreement over all analysed one-shots (weighted means and medians)."""
    shots = frame[~frame["category"].isin(LOOP_CATEGORIES)]
    full = shots[shots["category"].eq("full_kick")]

    def share(s: pd.Series) -> str:
        return f"{s.notna().mean():.0%}"

    def med(s: pd.Series) -> str:
        return f"{s.median():.2f}" if s.notna().any() else "n/a"

    rows = [
        (
            "files with a fitted pitch envelope",
            share(shots["pitch_start_midi"]),
            share(full["pitch_start_midi"]),
        ),
        (
            "files with a confident tail pitch",
            share(shots["pitch_tail_midi"]),
            share(full["pitch_tail_midi"]),
        ),
        (
            "median share of tail frames where all voiced trackers agree (2+ voiced)",
            med(shots["pitch_agree_rate_tail"]),
            med(full["pitch_agree_rate_tail"]),
        ),
        (
            "frame-weighted agreement (2+ voiced)",
            _frame_weighted(shots, "pitch_agree_rate_tail"),
            _frame_weighted(full, "pitch_agree_rate_tail"),
        ),
        (
            "median share of tail frames accepted (consensus)",
            med(shots["pitch_accept_rate_tail"]),
            med(full["pitch_accept_rate_tail"]),
        ),
        (
            "median share of tail frames where all three agree",
            med(shots["pitch_all3_rate_tail"]),
            med(full["pitch_all3_rate_tail"]),
        ),
        (
            "files where the sweep extension added frames",
            share(shots["pitch_sweep_frames"].where(shots["pitch_sweep_frames"] > 0)),
            share(full["pitch_sweep_frames"].where(full["pitch_sweep_frames"] > 0)),
        ),
        (
            "median first tracked frame (ms after onset)",
            med(shots["pitch_first_ms"]),
            med(full["pitch_first_ms"]),
        ),
        (
            "median pitch fit error (cents)",
            med(shots["pitch_fit_rmse_cents"]),
            med(full["pitch_fit_rmse_cents"]),
        ),
    ]
    lines = ["| measure | all one-shots | full kicks |", "|---|---|---|"]
    lines += [f"| {a} | {b} | {c} |" for a, b, c in rows]
    return [*lines, ""]


def _frame_weighted(frame: pd.DataFrame, col: str) -> str:
    rate, n = frame[col], frame["pitch_tail_frames"]
    ok = rate.notna() & n.notna()
    return f"{(rate[ok] * n[ok]).sum() / max(n[ok].sum(), 1):.2f}" if ok.any() else "n/a"


def build_auto_section(
    targets: dict[str, dict[str, Any]], frame: pd.DataFrame, order: list[str], plots: bool, extra: list[str]
) -> str:
    """Markdown of the generated part of the report."""
    out = [BEGIN, "", "## Generated tables and plots", ""]
    out += ["### Pitch tracker agreement", ""]
    out += tracker_summary(frame[~frame["source"].eq("mix")] if "source" in frame else frame)
    library = [
        s for s in order if targets[s].get("source", "library") in ("library", "library+mix_extracted")
    ]
    out += ["### Style overview (medians of full kicks)", ""]
    out += overview_table(targets, library)
    lib_full = frame[frame["category"].eq("full_kick")]
    if "source" in lib_full:
        lib_full = lib_full[~lib_full["source"].eq("mix")]
    with_plots = [s for s in order if targets[s].get("files", 0) >= MIN_PLOT_FILES]
    if plots:
        IMG_DIR.mkdir(parents=True, exist_ok=True)
        overview_figure(lib_full, [s for s in with_plots if s in library], IMG_DIR / "overview.png")
    out += ["![Tail note, useful length and tail centroid per style](img/analysis/overview.png)", ""]
    out += mix_table(targets, order)
    out += derived_table(targets, order)
    out += extra
    out += ["### Per style", ""]
    for name in order:
        doc = targets[name]
        out += [STYLE_HEADING.format(name=name), ""]
        if doc.get("source") == "derived":
            out += [f"{doc['notes']} Hypothesis: {doc['hypothesis']}", ""]
            out += detail_table(doc)
            continue
        if is_stub(doc) or not doc.get("files"):
            note = f" {doc['notes']}" if doc.get("notes") else ""
            out += [f"No samples.{note} Hypothesis kept from BRIEF 4: {doc['hypothesis']}", ""]
            continue
        if doc.get("data_from"):
            out += [f"Uses the {doc['data_from']} data (see there). Hypothesis: {doc['hypothesis']}", ""]
            continue
        if doc.get("mix") and doc.get("source") == "mix_extracted":
            mix = doc["mix"]
            out += [
                f"{doc['files']} kick estimates from {mix['drops']} drops of {mix['tracks']} private tracks "
                f"({mix['hits_averaged']} hits averaged; mix-extracted, half weight). Hypothesis: "
                f"{doc['hypothesis']}",
                "",
            ]
        else:
            out += [
                f"{doc['files']} full kicks ({doc['samples']:.0f} weighted). Hypothesis: {doc['hypothesis']}",
                "",
            ]
        if name not in with_plots:
            out += [f"No plots: {doc['files']} kick(s), at least {MIN_PLOT_FILES} are needed.", ""]
        else:
            if plots:
                style_figure(
                    name,
                    frame[(frame["primary_style"] == name) & frame["category"].eq("full_kick")],
                    IMG_DIR / f"{name}.png",
                )
            out += [f"![{STYLE_IMAGE_ALT.format(name=name)}]({STYLE_IMAGE.format(name=name)})", ""]
        out += detail_table(doc)
        out += drop_sentence(doc)
        if doc.get("bpm_note"):
            out += [doc["bpm_note"], ""]
        if doc.get("medoids"):
            out += [f"Medoids: {', '.join(doc['medoids'])}. Outliers: {len(doc.get('outliers', []))}.", ""]
    out += [END, ""]
    return "\n".join(out)


def write_report(auto: str, path: Path = REPORT) -> None:
    """Replace the generated block of the report, keeping everything around it."""
    if path.is_file():
        text = path.read_text(encoding="utf-8")
        if BEGIN in text and END in text:
            head, rest = text.split(BEGIN, 1)
            tail = rest.split(END, 1)[1].lstrip("\n")
            path.write_text(head + auto + tail, encoding="utf-8")
            return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("# Analysis report (BRIEF 5)\n\n" + auto, encoding="utf-8")


def run_report(plots: bool = True) -> int:
    """CLI entry: needs the targets and the private feature cache."""
    from kicklab.clusters import cluster_section
    from kicklab.targets import build_frame

    targets = load_targets()
    if not targets:
        LOG.error("no targets: run `kicklab targets` first")
        return 2
    frame = build_frame(private_dir())
    families = ["hardstyle", "rawstyle", "hardcore", "uptempo", "adjacent"]
    order = sorted(
        targets, key=lambda s: (families.index(targets[s]["family"]), -targets[s].get("files", 0), s)
    )
    if plots:
        IMG_DIR.mkdir(parents=True, exist_ok=True)
    library = frame[~frame["source"].eq("mix")] if "source" in frame else frame
    extra = cluster_section(library, plots)
    write_report(build_auto_section(targets, frame, order, plots, extra))
    LOG.info("report written")
    return 0
