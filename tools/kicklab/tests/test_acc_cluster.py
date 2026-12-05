"""Acceptance tests of P2-ANA-026: clustering outliers as anonymised ids, and no embeddings in ``fit``."""

from __future__ import annotations

import ast
import re
from pathlib import Path

import numpy as np
import pandas as pd

from kicklab import clusters
from kicklab.anon import make_id
from kicklab.config import REPO_ROOT
from kicklab.targets import CORE_FEATURES, core_matrix
from kicklab.tests.conftest import Layout

PACKAGE = REPO_ROOT / "tools" / "kicklab"
ID_RE = re.compile(r"^ref_[0-9a-f]{10}$")
STYLES = {"zaag": 0, "gabber": 1, "hard_techno": 2}  # three real catalogue ids, three families
PER_STYLE = 40


def _raw(z: np.ndarray) -> dict[str, np.ndarray]:
    """Map latent coordinates to raw feature columns (inverse of the log and lin transforms)."""
    out = {}
    for k, (name, how) in enumerate(CORE_FEATURES):
        if how == "lin":
            out[name] = 20.0 + 5.0 * z[:, k]
        else:  # log and log1p features are positive
            out[name] = np.exp(3.0 + 0.4 * z[:, k])
    return out


def planted_table() -> tuple[pd.DataFrame, dict[str, str]]:
    """Three styles of 40 kicks plus one within-style outlier and one mislabelled kick; the id map."""
    rng = np.random.default_rng(11)
    centres = {s: 3.0 * rng.standard_normal(len(CORE_FEATURES)) for s in STYLES}
    z, labels = [], []
    for style in STYLES:
        z.append(centres[style] + 0.5 * rng.standard_normal((PER_STYLE, len(CORE_FEATURES))))
        labels += [style] * PER_STYLE
    z.append((centres["gabber"] + 6.0)[None, :])  # wild in every feature: within-style outlier
    labels.append("gabber")
    z.append((centres["hard_techno"] + 0.1 * rng.standard_normal(len(CORE_FEATURES)))[None, :])
    labels.append("zaag")  # looks like hard techno, labelled zaag: likely mislabelled
    z_all = np.vstack(z)
    n = len(labels)
    relpaths = [f"Ünï Pack ☆ {i % 7}/Sub Folder {i % 3}/Secret Kick Name {i:03d}.wav" for i in range(n)]
    ids = [make_id(rel, "salt") for rel in relpaths]
    frame = pd.DataFrame(
        {"id": ids, "category": "full_kick", "primary_style": labels, "analysis_weight": 1.0} | _raw(z_all)
    )
    return frame, dict(zip(ids, relpaths, strict=True))


def test_cluster_run_on_fixtures_outputs_outlier_list_with_anonymised_ids_only() -> None:
    """Cluster run on fixtures outputs outlier list with anonymised IDs only (within and across styles)."""
    frame, id_map = planted_table()
    wild, mislabelled = frame["id"].iloc[-2], frame["id"].iloc[-1]
    run = clusters.cluster_run(frame, core_matrix(frame))
    out = run.outliers
    assert list(out.columns) == clusters.OUTLIER_COLUMNS
    assert len(run.labels) == len(frame) and len(set(run.labels)) == clusters.N_CLUSTERS
    # anonymised ids only: every id is a real ref id of the table, nothing else is a path or a name
    assert out["id"].map(lambda i: bool(ID_RE.match(i))).all() and set(out["id"]) <= set(frame["id"])
    text = out.to_csv(index=False)
    assert not re.search(r"Pack|Folder|Secret|Ünï|\.wav|[\\/]", text)
    pieces = {
        p for rel in id_map.values() for p in rel.replace("/", " ").split() if len(p) >= 3 and p.isalnum()
    }
    assert pieces and not any(piece in text for piece in pieces)  # no path component, whole or in part
    # the planted outliers are found, within the style and across styles
    within = out[out["scope"].eq("within_style")]
    across = out[out["scope"].eq("across_styles")]
    assert wild in set(within["id"]) and within.set_index("id").loc[wild, "primary_style"] == "gabber"
    assert mislabelled in set(across["id"])
    row = across.set_index("id").loc[mislabelled]
    assert row["primary_style"] == "zaag" and row["nearest_style"] == "hard_techno"
    assert row["score"] > clusters.MISLABEL_MARGIN
    # and the list is short: the 120 ordinary kicks are not flagged
    ordinary = set(out["id"]) - {wild, mislabelled}
    assert not ordinary, ordinary  # measured: 0 of the 120 ordinary kicks, 4 rows for the 2 planted ones
    assert out.sort_values(["scope", "score"], ascending=[True, False]).index.tolist() == list(
        range(len(out))
    )
    again = clusters.cluster_run(frame, core_matrix(frame))
    assert again.outliers.equals(out) and (again.labels == run.labels).all()  # deterministic


def test_a_style_with_few_files_gets_no_within_style_verdict_and_one_style_no_cross_verdict() -> None:
    frame, _ = planted_table()
    small = frame[frame["primary_style"].eq("zaag")].head(5)
    assert clusters.find_outliers(small, core_matrix(small)).empty  # too few files, one label only
    two = pd.concat([small, frame[frame["primary_style"].eq("gabber")].head(clusters.MIN_OUTLIER_GROUP)])
    got = clusters.find_outliers(two.reset_index(drop=True), core_matrix(two.reset_index(drop=True)))
    assert set(got["scope"]) <= {"within_style", "across_styles"}
    empty = clusters.find_outliers(frame.iloc[:0], np.zeros((0, len(CORE_FEATURES))))
    assert list(empty.columns) == clusters.OUTLIER_COLUMNS and empty.empty


def test_the_report_section_lists_ids_only_and_the_private_list_holds_the_paths(layout: Layout) -> None:
    frame, id_map = planted_table()
    layout.private.mkdir(parents=True)
    pd.DataFrame({"id": list(id_map), "relpath": list(id_map.values())}).to_parquet(
        layout.private / "id_map.parquet", index=False
    )
    lines = clusters.cluster_section(frame.assign(source="library"), plots=False)
    text = "\n".join(lines)
    assert "Likely mislabelled files" in text and "Outliers within a style" in text
    assert frame["id"].iloc[-1] in text and frame["id"].iloc[-2] in text  # the planted ids, public
    mentioned = set(re.findall(r"ref_[0-9a-f]+", text))
    assert mentioned and mentioned <= set(frame["id"])
    assert not re.search(r"Pack|Folder|Secret|Ünï|\.wav|[\\/]", text)
    private = (layout.docs / "02_mislabel_candidates.md").read_text(encoding="utf-8")
    assert "Secret Kick Name" in private and "within_style" in private and "across_styles" in private
    assert layout.docs.name == "private"


# --------------------------------------------------------------------------- static test: fit

BANNED = (
    "kicklab.embed",
    "kicklab.clusters",
    "torch",
    "torchaudio",
    "torchlibrosa",
    "panns_inference",
    "openl3",
    "laion_clap",
    "clap",
    "transformers",
    "tensorflow",
    "visqol",
    "pyvisqol",
)


def banned_imports(path: Path) -> list[str]:
    """Banned modules imported anywhere in ``path``: top level, in functions, ``from kicklab import x``."""
    found = []
    for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
        names: list[str] = []
        if isinstance(node, ast.Import):
            names = [a.name for a in node.names]
        elif isinstance(node, ast.ImportFrom) and node.module:
            names = [node.module] + [f"{node.module}.{a.name}" for a in node.names]
        for name in names:
            if any(name == b or name.startswith(b + ".") for b in BANNED):
                found.append(name)
    return found


def fit_files(root: Path) -> list[Path]:
    """Every module of a ``fit`` package or named ``fit*.py`` below ``root`` (``tests`` folders excluded)."""
    files = []
    for path in sorted(root.rglob("*.py")):
        rel = path.relative_to(root).parts
        if "tests" in rel or "__pycache__" in rel:
            continue
        if "fit" in rel[:-1] or path.name.startswith("fit"):
            files.append(path)
    return files


def kicklab_imports(path: Path) -> set[str]:
    """Modules of the kicklab package imported by ``path`` (``kicklab.x`` or ``from kicklab import x``)."""
    mods = set()
    for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
        if isinstance(node, ast.Import):
            mods |= {a.name for a in node.names if a.name.startswith("kicklab.")}
        elif isinstance(node, ast.ImportFrom) and node.module and node.module.split(".")[0] == "kicklab":
            if node.module == "kicklab":
                mods |= {f"kicklab.{a.name}" for a in node.names}
            else:
                mods.add(node.module)
    return mods


def closure(module: str, seen: set[str] | None = None) -> set[str]:
    """Every kicklab module reachable from ``module`` through imports (static)."""
    seen = seen if seen is not None else set()
    path = PACKAGE.joinpath(*module.split(".")[1:]).with_suffix(".py")
    if module in seen or not path.is_file():
        return seen
    seen.add(module)
    for dep in kicklab_imports(path):
        closure(dep, seen)
    return seen


def test_no_embedding_or_visqol_import_in_kicklab_fit() -> None:
    """Static test asserts no embedding or ViSQOL import in kicklab/fit.

    P4 adds the fit package; until then there is nothing to scan and no empty package is created for
    the test (D-183). The rule is checked on every ``fit`` package or ``fit*.py`` module that exists.
    """
    for path in fit_files(PACKAGE):
        assert banned_imports(path) == [], f"{path.relative_to(REPO_ROOT)}: {banned_imports(path)}"
        for dep in kicklab_imports(path):  # and nothing it imports reaches them either
            assert not closure(dep) & {"kicklab.embed", "kicklab.clusters"}, (path.name, dep)


def test_the_checker_catches_planted_imports_and_scopes_the_rule_to_fit(tmp_path: Path) -> None:
    pkg = tmp_path / "kicklab"
    (pkg / "fit").mkdir(parents=True)
    (pkg / "tests").mkdir()
    (pkg / "cli.py").write_text("def run():\n    from kicklab.embed import run_embed\n", encoding="utf-8")
    (pkg / "fit_helpers.py").write_text("import kicklab.clusters\n", encoding="utf-8")
    (pkg / "tests" / "fit_test_data.py").write_text("import torch\n", encoding="utf-8")
    plants = {
        "a.py": "import kicklab.embed",
        "b.py": "from kicklab.embed import run_embed",
        "c.py": "from kicklab import clusters",
        "d.py": "import torch.nn as nn",
        "e.py": "from openl3 import get_audio_embedding",
        "f.py": "import laion_clap",
        "g.py": "from panns_inference import AudioTagging",
        "h.py": "def f():\n    import visqol\n",
        "i.py": "from kicklab.clusters import find_outliers",
        "j.py": "import torchaudio, numpy",
        "k.py": "import transformers",
    }
    for name, source in plants.items():
        (pkg / "fit" / name).write_text(source + "\n", encoding="utf-8")
        assert banned_imports(pkg / "fit" / name), name  # every planted import is caught
    (pkg / "fit" / "ok.py").write_text(
        "import numpy as np\nfrom kicklab.targets_io import load_target\nfrom kicklab import audio\n",
        encoding="utf-8",
    )
    assert banned_imports(pkg / "fit" / "ok.py") == []
    scoped = {p.name for p in fit_files(pkg)}
    assert scoped == {*plants, "ok.py", "fit_helpers.py"}  # the fit package and fit*.py, not cli or tests
    assert "cli.py" not in scoped and "fit_test_data.py" not in scoped
    # cli code outside fit may import them: the rule is about fit only
    assert banned_imports(pkg / "cli.py") == ["kicklab.embed", "kicklab.embed.run_embed"]
    assert banned_imports(PACKAGE / "cli.py") == ["kicklab.embed", "kicklab.embed.run_embed"]
    assert PACKAGE / "cli.py" not in fit_files(PACKAGE) and PACKAGE / "embed.py" not in fit_files(PACKAGE)
    # a clean fit module may use the shared target reader, whose import closure stays clean
    assert not closure("kicklab.targets_io") & {"kicklab.embed", "kicklab.clusters"}
    assert not closure("kicklab.targets") & {"kicklab.embed", "kicklab.clusters"}
    # the closure sees lazy imports too: a fit module importing the report generator would be caught
    assert "kicklab.clusters" in closure("kicklab.analysis_report")
    assert banned_imports(PACKAGE / "analysis_report.py") == [
        "kicklab.clusters",
        "kicklab.clusters.cluster_section",
    ]
