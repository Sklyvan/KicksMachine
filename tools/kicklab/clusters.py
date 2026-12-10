"""Clustering within and across styles (BRIEF 5.10): handcrafted features plus PANN embeddings.

Used for the report only (separability, clusters versus labels, likely mislabelled files). Never
used in a fitting loss. Public output: statistics and anonymised ids; the private list with paths
goes to ``docs/private/02_mislabel_candidates.md``.
"""

from __future__ import annotations

import logging
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pandas as pd

from kicklab.config import private_dir, private_docs_dir

LOG = logging.getLogger("kicklab.clusters")

MIN_STYLE_FILES = 20
N_CLUSTERS = 10
EMB_DIMS = 32
MISLABEL_MARGIN = 1.0
MIN_OUTLIER_GROUP = 8  # files a style needs before within-style outliers are judged
OUTLIER_IQR = 3.0
MAX_PUBLIC_IDS = 20
FAMILY_COLORS = {
    "hardstyle": "#257de0",
    "rawstyle": "#f47230",
    "hardcore": "#00b894",
    "uptempo": "#6a4ce2",
    "adjacent": "#ec4647",
}


def _family_map() -> dict[str, str]:
    import yaml

    from kicklab.classify import STYLE_FILE

    styles = yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))["styles"]
    return {k: v["family"] for k, v in styles.items()}


def feature_spaces(frame: pd.DataFrame, private: Path) -> dict[str, np.ndarray]:
    """Standardised handcrafted, embedding (PCA) and combined matrices for ``frame`` rows."""
    from sklearn.decomposition import PCA

    from kicklab.targets import core_matrix

    spaces = {"handcrafted": core_matrix(frame)}
    emb_path = private / "embeddings.parquet"
    if emb_path.is_file():
        emb = pd.read_parquet(emb_path).drop_duplicates("id").set_index("id")["embedding"]
        have = frame["id"].isin(emb.index).to_numpy()
        if have.mean() > 0.95:
            mat = np.zeros((len(frame), 2048), dtype=np.float32)
            mat[have] = np.vstack(emb.loc[frame.loc[have, "id"]].to_numpy())
            mat = np.log1p(np.maximum(mat, 0))
            pca = PCA(n_components=EMB_DIMS, random_state=0).fit(mat[have])
            z = pca.transform(mat)
            z = (z - z[have].mean(axis=0)) / (z[have].std(axis=0) + 1e-9)
            z[~have] = 0.0
            spaces["embedding"] = z
            spaces["combined"] = np.hstack([spaces["handcrafted"], z * np.sqrt(z.shape[1] / EMB_DIMS) * 0.6])
    return spaces


def centroid_margins(
    x: np.ndarray, labels: np.ndarray, weights: np.ndarray
) -> tuple[float, np.ndarray, np.ndarray]:
    """Leave-one-out nearest-centroid accuracy, per-row margin and the nearest other label.

    The margin is the distance to the row's own centroid (without the row) minus the distance to the
    best other centroid; the third value is that other label.
    """
    classes = np.unique(labels)
    sums = {c: (x[labels == c] * weights[labels == c, None]).sum(axis=0) for c in classes}
    wsum = {c: weights[labels == c].sum() for c in classes}
    centroids = np.vstack([sums[c] / wsum[c] for c in classes])
    idx = np.searchsorted(classes, labels)
    dist = np.sqrt(((x[:, None, :] - centroids[None, :, :]) ** 2).sum(axis=2))
    own = np.array(
        [(sums[c] - x[i] * weights[i]) / max(wsum[c] - weights[i], 1e-9) for i, c in enumerate(labels)]
    )
    dist[np.arange(len(x)), idx] = np.sqrt(((x - own) ** 2).sum(axis=1))
    pred = dist.argmin(axis=1)
    other = dist.copy()
    other[np.arange(len(x)), idx] = np.inf
    margin = dist[np.arange(len(x)), idx] - other.min(axis=1)
    acc = float(np.average(pred == idx, weights=weights))
    return acc, margin, classes[other.argmin(axis=1)]


def nearest_centroid_accuracy(
    x: np.ndarray, labels: np.ndarray, weights: np.ndarray
) -> tuple[float, np.ndarray]:
    """Leave-one-out nearest-centroid accuracy and the per-row margin (own minus best other distance)."""
    acc, margin, _ = centroid_margins(x, labels, weights)
    return acc, margin


OUTLIER_COLUMNS = ["id", "primary_style", "scope", "score", "nearest_style"]


def find_outliers(full: pd.DataFrame, x: np.ndarray, margin_min: float = MISLABEL_MARGIN) -> pd.DataFrame:
    """Outliers within each style and likely mislabelled files across styles, as anonymised ids.

    Parameters
    ----------
    full : pandas.DataFrame
        Full kicks with ``id``, ``primary_style`` and ``analysis_weight``.
    x : numpy.ndarray
        Standardised feature matrix, one row per row of ``full``.
    margin_min : float
        Margin above which a file counts as closer to another style than to its own.

    Returns
    -------
    pandas.DataFrame
        ``id`` (anonymised), ``primary_style``, ``scope`` (``within_style``: distance to the style
        median above Q3 + 3 IQR of the style's distances; ``across_styles``: closer to another style's
        centroid than to its own by more than ``margin_min``), ``score`` (distance or margin) and
        ``nearest_style``. No path or name ever enters this table.
    """
    labels = full["primary_style"].to_numpy()
    ids = full["id"].to_numpy()
    rows: list[dict[str, object]] = []
    for style in np.unique(labels):
        sel = np.flatnonzero(labels == style)
        if len(sel) < MIN_OUTLIER_GROUP:
            continue
        dist = np.sqrt(((x[sel] - np.median(x[sel], axis=0)) ** 2).sum(axis=1))
        q25, q75 = np.percentile(dist, [25, 75])
        for i in np.flatnonzero(dist > q75 + OUTLIER_IQR * (q75 - q25)):
            rows.append(
                {"id": str(ids[sel[i]]), "primary_style": style, "scope": "within_style"}
                | {"score": dist[i], "nearest_style": ""}
            )
    if len(np.unique(labels)) > 1:
        _, margin, other = centroid_margins(x, labels, full["analysis_weight"].to_numpy(dtype=float))
        for i in np.flatnonzero(margin > margin_min):
            rows.append(
                {"id": str(ids[i]), "primary_style": labels[i], "scope": "across_styles"}
                | {"score": margin[i], "nearest_style": str(other[i])}
            )
    out = pd.DataFrame(rows, columns=OUTLIER_COLUMNS)
    return out.sort_values(["scope", "score"], ascending=[True, False], ignore_index=True)


@dataclass(frozen=True)
class ClusterRun:
    """Result of a clustering run: K-means labels and the outlier list (ids only)."""

    labels: np.ndarray
    outliers: pd.DataFrame


def cluster_run(full: pd.DataFrame, x: np.ndarray, n_clusters: int = N_CLUSTERS) -> ClusterRun:
    """Cluster ``x`` (weighted K-means) and list outliers within and across styles."""
    from sklearn.cluster import KMeans

    w = full["analysis_weight"].to_numpy(dtype=float)
    km = KMeans(n_clusters=min(n_clusters, len(full)), n_init=10, random_state=0).fit(x, sample_weight=w)
    return ClusterRun(labels=km.labels_, outliers=find_outliers(full, x))


def cluster_section(frame: pd.DataFrame, plots: bool) -> list[str]:
    """Markdown lines (and a plot) for the clustering part of the report."""
    full = frame[frame["category"].eq("full_kick") & frame["primary_style"].ne("")].reset_index(drop=True)
    counts = full["primary_style"].value_counts()
    keep = counts[counts >= MIN_STYLE_FILES].index
    full = full[full["primary_style"].isin(keep)].reset_index(drop=True)
    if len(full) < 50:
        return []
    families = _family_map()
    full["family"] = full["primary_style"].map(families)
    spaces = feature_spaces(full, private_dir())
    w = full["analysis_weight"].to_numpy(dtype=float)
    lines = ["### Clustering and separability", ""]
    lines += [
        f"Full kicks of the {len(keep)} styles with at least {MIN_STYLE_FILES} files ({len(full)} files). "
        "Leave-one-out nearest-centroid accuracy of the label from each feature space (chance is the "
        "weighted share of the largest class).",
        "",
        "| space | style accuracy | family accuracy |",
        "|---|---|---|",
    ]
    chance_style = float(full.groupby("primary_style")["analysis_weight"].sum().max() / w.sum())
    chance_family = float(full.groupby("family")["analysis_weight"].sum().max() / w.sum())
    for name, x in spaces.items():
        acc_s, _ = nearest_centroid_accuracy(x, full["primary_style"].to_numpy(), w)
        acc_f, _ = nearest_centroid_accuracy(x, full["family"].to_numpy(), w)
        lines.append(f"| {name} | {acc_s:.0%} | {acc_f:.0%} |")
    lines += [f"| chance | {chance_style:.0%} | {chance_family:.0%} |", ""]

    best = "combined" if "combined" in spaces else "handcrafted"
    run = cluster_run(full, spaces[best])
    full["cluster"] = run.labels
    comp = pd.crosstab(
        full["cluster"], full["family"], values=full["analysis_weight"], aggfunc="sum", normalize="index"
    )
    sizes = full.groupby("cluster")["analysis_weight"].sum()
    top_style = full.groupby("cluster").apply(
        lambda g: g.groupby("primary_style")["analysis_weight"].sum().sort_values(ascending=False).head(2),
        include_groups=False,
    )
    lines += [
        f"K-means ({N_CLUSTERS} clusters, {best} space): family share per cluster, two largest styles.",
        "",
        "| cluster | weighted files | " + " | ".join(comp.columns) + " | largest styles |",
        "|---|---|" + "---|" * len(comp.columns) + "---|",
    ]
    for c in comp.index:
        styles = top_style.loc[c]
        top = ", ".join(f"{s} {v / sizes[c]:.0%}" for s, v in styles.items())
        shares = " | ".join(f"{comp.loc[c, f]:.0%}" for f in comp.columns)
        lines.append(f"| {c} | {sizes[c]:.0f} | {shares} | {top} |")
    lines.append("")

    suspect = run.outliers[run.outliers["scope"].eq("across_styles")].rename(columns={"score": "margin"})
    within = run.outliers[run.outliers["scope"].eq("within_style")]
    lines += [
        f"Likely mislabelled files ({best} space: much closer to another style's centroid than to their own, "
        f"margin above {MISLABEL_MARGIN}): {len(suspect)} of {len(full)}. Share per style:",
        "",
        "| style | share flagged |",
        "|---|---|",
    ]
    share = (
        (suspect["primary_style"].value_counts() / full["primary_style"].value_counts())
        .dropna()
        .sort_values(ascending=False)
    )
    lines += [f"| {s} | {v:.0%} |" for s, v in share.head(12).items()]
    lines += ["", f"Strongest candidates (anonymised): {', '.join(suspect['id'].head(MAX_PUBLIC_IDS))}.", ""]
    lines += [
        f"Outliers within a style (distance to the style median above Q3 + {OUTLIER_IQR:g} IQR of that "
        f"style's distances): {len(within)} of {len(full)}. Farthest (anonymised): "
        f"{', '.join(within['id'].head(MAX_PUBLIC_IDS)) or 'none'}.",
        "",
    ]
    _write_private_candidates(run.outliers)
    if plots:
        from kicklab.analysis_report import IMG_DIR

        _scatter(spaces[best], full["family"].to_numpy(), IMG_DIR / "clusters.png")
        lines += ["![PCA of full kicks coloured by family](img/analysis/clusters.png)", ""]
    return lines


def _write_private_candidates(outliers: pd.DataFrame) -> None:
    """Private list with real paths, for review by ear (git-ignored)."""
    ids = pd.read_parquet(private_dir() / "id_map.parquet").set_index("id")["relpath"]
    docs = private_docs_dir()
    docs.mkdir(parents=True, exist_ok=True)
    lines = [
        "# Likely mislabelled kicks (private, never commit)",
        "",
        "| id | label | scope | nearest style | score | path |",
        "|---|---|---|---|---|---|",
    ]
    lines += [
        f"| {r.id} | {r.primary_style} | {r.scope} | {r.nearest_style} | {r.score:.2f} "
        f"| {ids.get(r.id, '')} |"
        for r in outliers.itertuples()
    ]
    (docs / "02_mislabel_candidates.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


def _scatter(x: np.ndarray, families: np.ndarray, path: Path) -> None:
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from sklearn.decomposition import PCA

    from kicklab.analysis_report import INK2, _save, _style_axes

    xy = PCA(n_components=2, random_state=0).fit_transform(x)
    fig, ax = plt.subplots(figsize=(6.0, 4.2))
    rng = np.random.default_rng(0)
    order = rng.permutation(len(xy))
    for fam, color in FAMILY_COLORS.items():
        sel = order[families[order] == fam]
        if len(sel):
            ax.scatter(xy[sel, 0], xy[sel, 1], s=4, color=color, alpha=0.45, linewidths=0, label=fam)
    ax.set_xlabel("PC 1", fontsize=8)
    ax.set_ylabel("PC 2", fontsize=8)
    _style_axes(ax)
    leg = ax.legend(fontsize=7, markerscale=3, frameon=False, labelcolor=INK2)
    for h in leg.legend_handles:
        h.set_alpha(1)
    fig.tight_layout()
    _save(fig, path)
    plt.close(fig)
