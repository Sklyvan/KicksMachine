"""Clustering within and across styles (BRIEF 5.10): handcrafted features plus PANN embeddings.

Used for the report only (separability, clusters versus labels, likely mislabelled files). Never
used in a fitting loss. Public output: statistics and anonymised ids; the private list with paths
goes to ``docs/private/02_mislabel_candidates.md``.
"""

from __future__ import annotations

import logging
from pathlib import Path

import numpy as np
import pandas as pd

from kicklab.config import private_dir, private_docs_dir

LOG = logging.getLogger("kicklab.clusters")

MIN_STYLE_FILES = 20
N_CLUSTERS = 10
EMB_DIMS = 32
MISLABEL_MARGIN = 1.0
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


def nearest_centroid_accuracy(
    x: np.ndarray, labels: np.ndarray, weights: np.ndarray
) -> tuple[float, np.ndarray]:
    """Leave-one-out nearest-centroid accuracy and the per-row margin (own minus best other distance)."""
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
    return acc, margin


def cluster_section(frame: pd.DataFrame, plots: bool) -> list[str]:
    """Markdown lines (and a plot) for the clustering part of the report."""
    from sklearn.cluster import KMeans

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
    margins = {}
    for name, x in spaces.items():
        acc_s, margins[name] = nearest_centroid_accuracy(x, full["primary_style"].to_numpy(), w)
        acc_f, _ = nearest_centroid_accuracy(x, full["family"].to_numpy(), w)
        lines.append(f"| {name} | {acc_s:.0%} | {acc_f:.0%} |")
    lines += [f"| chance | {chance_style:.0%} | {chance_family:.0%} |", ""]

    best = "combined" if "combined" in spaces else "handcrafted"
    km = KMeans(n_clusters=N_CLUSTERS, n_init=10, random_state=0).fit(spaces[best], sample_weight=w)
    full["cluster"] = km.labels_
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

    margin = margins[best]
    suspect = full.loc[margin > MISLABEL_MARGIN, ["id", "primary_style"]].assign(
        margin=margin[margin > MISLABEL_MARGIN]
    )
    suspect = suspect.sort_values("margin", ascending=False)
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
    _write_private_candidates(suspect)
    if plots:
        from kicklab.analysis_report import IMG_DIR

        _scatter(spaces[best], full["family"].to_numpy(), IMG_DIR / "clusters.png")
        lines += ["![PCA of full kicks coloured by family](img/analysis/clusters.png)", ""]
    return lines


def _write_private_candidates(suspect: pd.DataFrame) -> None:
    """Private list with real paths, for review by ear (git-ignored)."""
    ids = pd.read_parquet(private_dir() / "id_map.parquet").set_index("id")["relpath"]
    docs = private_docs_dir()
    docs.mkdir(parents=True, exist_ok=True)
    lines = [
        "# Likely mislabelled kicks (private, never commit)",
        "",
        "| id | label | margin | path |",
        "|---|---|---|---|",
    ]
    lines += [
        f"| {r.id} | {r.primary_style} | {r.margin:.2f} | {ids.get(r.id, '')} |" for r in suspect.itertuples()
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
