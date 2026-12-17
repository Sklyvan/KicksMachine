"""Acceptance tests of P2-ANA-026: clustering outliers as anonymised ids, and no embeddings in ``fit``."""

from __future__ import annotations

import re
from pathlib import Path

import numpy as np
import pandas as pd
import pytest

from kicklab import clusters
from kicklab.anon import make_id
from kicklab.config import REPO_ROOT
from kicklab.targets import CORE_FEATURES, core_matrix
from kicklab.tests.conftest import Layout
from kicklab.tests.test_acc_scattering import imported_modules, string_imports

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
    "torchopenl3",
    "laion_clap",
    "msclap",
    "clap",
    "transformers",
    "tensorflow",
    "visqol",
    "pyvisqol",
)


REACH = frozenset({"kicklab.embed", "kicklab.clusters"})  # no fit import may lead here either


def module_name(path: Path) -> str:
    """Dotted name of a file below a ``kicklab`` package folder, for resolving its relative imports.

    The innermost folder named like the package is the top (the real one or a temporary copy). An
    ``__init__.py`` keeps its ``__init__`` part, so that the package of the name is the folder the
    file lies in: ``from . import x`` in ``kicklab/fit/__init__.py`` is ``kicklab.fit.x``.
    """
    parts = path.resolve().with_suffix("").parts
    top = len(parts) - 1 - parts[::-1].index(PACKAGE.name)
    return ".".join(parts[top:])


def all_imports(path: Path) -> set[str]:
    """Absolute names of everything ``path`` imports, by any form (the checker of P2-ANA-023).

    ``import a.b``, ``from a import b`` (both ``a`` and ``a.b``), relative imports of any level
    resolved against the module's package, and ``importlib.import_module("a")`` or
    ``__import__("a")`` with a string constant, also through an alias, an assigned name, ``getattr`` or
    ``partial`` (``string_imports``); at the top level, in functions and in ``if`` blocks.
    """
    return imported_modules(path.read_text(encoding="utf-8"), module_name(path))


def banned_imports(path: Path) -> list[str]:
    """Banned modules imported anywhere in ``path`` (sorted; see :func:`all_imports` for the forms)."""
    return sorted(n for n in all_imports(path) if any(n == b or n.startswith(b + ".") for b in BANNED))


def unresolved_dynamic_imports(path: Path) -> list[int]:
    """Lines of string imports whose target a static check cannot know.

    An importer (``import_module``, ``__import__``, under any alias or assignment, see
    :func:`kicklab.tests.test_acc_scattering.string_imports`) called with anything but one absolute
    string constant: a computed name, or a name relative to a ``package`` argument; also an importer used
    as a value (in a list, passed to ``map``) and ``getattr(importlib, computed)``. Such a call could
    import a banned module unseen, so fit code may not contain one. ``exec`` and ``eval`` of source text
    cannot be seen by a static check at all and are not covered.
    """
    sites = string_imports(path.read_text(encoding="utf-8"))
    return sorted(s.line for s in sites if s.name is None or s.name.startswith("."))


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
    """Names below the kicklab package imported by ``path``, by any form of :func:`all_imports`.

    ``from kicklab.a import b`` gives ``kicklab.a`` and ``kicklab.a.b``: ``b`` may be a module.
    """
    return {m for m in all_imports(path) if m == PACKAGE.name or m.startswith(PACKAGE.name + ".")}


def module_file(module: str, root: Path = PACKAGE) -> Path | None:
    """File of a dotted kicklab name below the package folder ``root``: a module, a package, or None."""
    base = root.joinpath(*module.split(".")[1:])
    for candidate in (base.with_suffix(".py"), base / "__init__.py"):
        if candidate.is_file():
            return candidate
    return None


def closure(module: str, seen: set[str] | None = None, root: Path = PACKAGE) -> set[str]:
    """Every kicklab module reachable from ``module`` through imports (static).

    Importing ``kicklab.a.b`` runs ``kicklab/__init__.py`` and ``kicklab/a/__init__.py`` first, so the
    parent packages of every module are followed too. Names that are no module (a function imported
    from a module) have no file and end the walk.
    """
    seen = seen if seen is not None else set()
    parts = module.split(".")
    for depth in range(1, len(parts) + 1):
        name = ".".join(parts[:depth])
        path = module_file(name, root)
        if name in seen or path is None:
            continue
        seen.add(name)
        for dep in kicklab_imports(path):
            closure(dep, seen, root)
    return seen


def fit_violations(root: Path = PACKAGE) -> list[str]:
    """Every breach of the rule in the fit code below the package folder ``root``, as ``file: what``.

    A breach is a banned import in a fit module, a string import that cannot be resolved, or an
    import of a kicklab module from which ``embed`` or ``clusters`` can be reached.
    """
    found = []
    for path in fit_files(root):
        rel = path.relative_to(root).as_posix()
        found += [f"{rel}: imports {name}" for name in banned_imports(path)]
        found += [f"{rel}: unresolved string import on line {n}" for n in unresolved_dynamic_imports(path)]
        for dep in sorted(kicklab_imports(path)):
            if dep not in REACH and module_file(dep, root) is not None:
                found += [f"{rel}: {dep} reaches {hit}" for hit in sorted(closure(dep, None, root) & REACH)]
    return found


def test_no_embedding_or_visqol_import_in_kicklab_fit() -> None:
    """Static test asserts no embedding or ViSQOL import in kicklab/fit.

    P4 adds the fit package; until then there is nothing to scan and no empty package is created for
    the test (D-183). The rule is checked on every ``fit`` package or ``fit*.py`` module that exists.
    """
    for path in fit_files(PACKAGE):
        assert banned_imports(path) == [], f"{path.relative_to(REPO_ROOT)}: {banned_imports(path)}"
        assert unresolved_dynamic_imports(path) == [], path.relative_to(REPO_ROOT)
        for dep in kicklab_imports(path):  # and nothing it imports reaches them either
            assert not closure(dep) & {"kicklab.embed", "kicklab.clusters"}, (path.name, dep)
    assert fit_violations(PACKAGE) == []  # the same three checks as one list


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
        "l.py": "from msclap import CLAP",
        "m.py": "import torchopenl3",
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


# The six forms the first checker missed (relative and string imports), then the same forms in the other
# places the rule covers: the package ``__init__``, a nested module and a top-level ``fit*.py``.
MISSED_FORMS = [
    ("fit/r1.py", "from ..embed import run_embed", "kicklab.embed"),
    ("fit/r2.py", "from .. import embed", "kicklab.embed"),
    ("fit/r3.py", "from .. import clusters", "kicklab.clusters"),
    ("fit/r4.py", "from ..clusters import find_outliers", "kicklab.clusters"),
    ("fit/r5.py", "import importlib\nm = importlib.import_module('kicklab.embed')", "kicklab.embed"),
    ("fit/r6.py", "__import__('torch')", "torch"),
]
MORE_FORMS = [
    ("fit/__init__.py", "from .. import embed", "kicklab.embed"),
    ("fit/__init__.py", "from ..clusters import find_outliers", "kicklab.clusters"),
    ("fit/sub/deep.py", "from ...embed import run_embed", "kicklab.embed"),
    ("fit/sub/deep.py", "from ... import clusters", "kicklab.clusters"),
    ("fit/sub/__init__.py", "from ... import embed as e", "kicklab.embed"),
    ("fit_helpers.py", "from .embed import run_embed", "kicklab.embed"),
    ("fit_helpers.py", "from . import clusters", "kicklab.clusters"),
    (
        "fit/s1.py",
        "from importlib import import_module\nm = import_module('kicklab.clusters')",
        "kicklab.clusters",
    ),
    (
        "fit/s2.py",
        "def f():\n    import importlib\n    return importlib.import_module('torch.nn')",
        "torch.nn",
    ),
    ("fit/s3.py", "mod = __import__('kicklab.embed', fromlist=['run_embed'])", "kicklab.embed"),
    ("fit/s4.py", "import importlib as il\nv = il.import_module('visqol')", "visqol"),
    (
        "fit/s5.py",
        "if True:\n    from ..embed import (\n        run_embed,\n    )",
        "kicklab.embed.run_embed",
    ),
]


def _plant_module(tmp_path: Path, rel: str, source: str) -> tuple[Path, Path]:
    """Write ``source`` at ``rel`` below a temporary ``kicklab`` folder; returns the folder and the file."""
    pkg = tmp_path / "kicklab"
    path = pkg.joinpath(*rel.split("/"))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(source + "\n", encoding="utf-8")
    return pkg, path


@pytest.mark.parametrize(("rel", "source", "banned"), MISSED_FORMS + MORE_FORMS)
def test_the_checker_catches_relative_and_string_imports(
    rel: str, source: str, banned: str, tmp_path: Path
) -> None:
    """Relative imports resolve against the module's own package; string imports count as imports."""
    pkg, path = _plant_module(tmp_path, rel, source)
    assert path in fit_files(pkg)  # in the scope of the rule
    assert banned in banned_imports(path), (rel, source, banned_imports(path))


@pytest.mark.parametrize(
    ("rel", "source"),
    [
        ("fit/ok1.py", "from ..targets_io import load_target"),
        ("fit/ok2.py", "from .. import audio, targets_io"),
        ("fit/ok3.py", "from ..features import pitch"),
        ("fit/ok4.py", "from . import loss\nfrom .loss import total"),
        ("fit/ok5.py", "from .embed import x  # kicklab.fit.embed is a module of fit, not kicklab.embed"),
        ("fit/sub/ok6.py", "from .. import loss\nfrom ..clusters import y  # kicklab.fit.clusters"),
        ("fit/__init__.py", "from . import loss\nfrom .. import targets_io"),
        ("fit/ok7.py", "import importlib\nm = importlib.import_module('kicklab.targets_io')"),
        ("fit/ok8.py", "np = __import__('numpy')\nimport scipy.signal"),
        ("fit/ok9.py", "NOTE = 'kicklab.embed and torch are banned here'  # import torch, kicklab.clusters"),
        ("fit/ok10.py", "import kicklab.embedder_notes\nfrom .. import clustersize"),
        ("fit_helpers.py", "from . import targets_io\nfrom .targets import core_matrix"),
    ],
)
def test_the_checker_does_not_flag_legitimate_imports(rel: str, source: str, tmp_path: Path) -> None:
    pkg, path = _plant_module(tmp_path, rel, source)
    assert path in fit_files(pkg)
    assert banned_imports(path) == []
    assert unresolved_dynamic_imports(path) == []


@pytest.mark.parametrize(
    "source",
    [
        "import importlib\nname = 'kicklab.' + 'embed'\nm = importlib.import_module(name)",
        "m = __import__('tor' + 'ch')",
        "import importlib\nm = importlib.import_module(f'kicklab.{which}')",
        "import importlib\nm = importlib.import_module('..embed', __package__)",
        "from importlib import import_module\nm = import_module('.embed', package='kicklab')",
    ],
)
def test_a_dynamic_import_the_checker_cannot_resolve_is_flagged(source: str, tmp_path: Path) -> None:
    """A computed or package-relative string import hides its target: fit code may not use one."""
    _, path = _plant_module(tmp_path, "fit/dyn.py", source)
    assert unresolved_dynamic_imports(path) == [source.count("\n") + 1]  # the line of the call


# Indirect forms of a string import (found by the third PR #19 evaluation and the variants of it): the
# importer is aliased, assigned to a name, fetched with getattr or from a namespace dict, wrapped in
# partial or attrgetter, or called by keyword. Each must still resolve to the module it imports.
ALIASED_FORMS = [
    ("from importlib import import_module as im\nm = im('torch')", "torch"),
    ("from importlib import import_module as im\nm = im('kicklab.embed')", "kicklab.embed"),
    ("import importlib\nm = getattr(importlib, 'import_module')('torch')", "torch"),
    ("import importlib as il\nm = getattr(il, 'import_module', None)('torch')", "torch"),
    ("import importlib as il\nm = il.import_module('torch')", "torch"),
    ("import importlib\nf = importlib.import_module\nm = f('torch')", "torch"),
    ("import importlib\nf = g = importlib.import_module\nm = g('torch')", "torch"),
    ("import importlib\nf = importlib.import_module\ng = f\nm = g('kicklab.clusters')", "kicklab.clusters"),
    ("from importlib import import_module as im\nf = im\ng = f\nm = g('torch')", "torch"),
    ("imp = __import__\nm = imp('torch')", "torch"),
    ("from builtins import __import__ as imp\nm = imp('torch')", "torch"),
    ("import builtins\nm = builtins.__import__('torch')", "torch"),
    ("import builtins as b\nm = b.__import__('torch')", "torch"),
    ("m = getattr(__builtins__, '__import__')('torch')", "torch"),
    ("m = __builtins__.__import__('torch')", "torch"),
    ("m = __builtins__['__import__']('torch')", "torch"),
    ("import importlib\nm = importlib.import_module(name='torch')", "torch"),
    ("import importlib\nm = importlib.__dict__['import_module']('torch')", "torch"),
    ("import importlib\nm = vars(importlib)['import_module']('torch')", "torch"),
    ("import importlib\nm = globals()['__import__']('torch')", "torch"),
    ("import importlib\nm = importlib.import_module.__call__('torch')", "torch"),
    ("import importlib\nm = (f := importlib.import_module)('torch')", "torch"),
    ("import importlib\nf: object = importlib.import_module\nm = f('torch')", "torch"),
    ("import importlib\na, b = importlib.import_module, 1\nm = a('torch')", "torch"),
    (
        "import importlib\nimport functools\nload = functools.partial(importlib.import_module, 'torch')",
        "torch",
    ),
    (
        "from importlib import import_module as im\n"
        "from functools import partial\n"
        "load = partial(im, 'torch')",
        "torch",
    ),
    ("import importlib, operator\nm = operator.attrgetter('import_module')(importlib)('torch')", "torch"),
    (
        "import importlib\ndef load():\n    g = getattr(importlib, 'import_module')\n    return g('torch')",
        "torch",
    ),
    (
        "class Loader:\n    import importlib as il\n    f = il.import_module\n    m = f('torch')",
        "torch",
    ),
]


@pytest.mark.parametrize(("source", "banned"), ALIASED_FORMS)
def test_the_checker_follows_aliased_and_indirect_string_imports(
    source: str, banned: str, tmp_path: Path
) -> None:
    """An importer reached through an alias, an assignment, getattr or a namespace is still an importer."""
    _, path = _plant_module(tmp_path, "fit/alias.py", source)
    assert banned in banned_imports(path), (source, banned_imports(path))
    assert unresolved_dynamic_imports(path) == []  # every one of them has a constant target


@pytest.mark.parametrize(
    ("source", "lines"),
    [
        ("from importlib import import_module as im\nm = im(name)", [2]),
        ("from importlib import import_module as im\nm = im('.embed', 'kicklab')", [2]),
        ("import importlib\nf = importlib.import_module\nm = f(name)", [3]),
        ("import importlib\nm = getattr(importlib, name)('torch')", [2]),
        ("import importlib\nm = getattr(importlib, 'import_' + 'module')('torch')", [2]),
        ("import builtins\nm = getattr(builtins, name)('torch')", [2]),
        ("import importlib\nm = importlib.import_module(*args)", [2]),
        ("import importlib\nm = list(map(importlib.import_module, ['torch']))", [2]),
        ("import importlib\ntable = {'a': importlib.import_module}", [2]),
        ("import importlib\nfor f in (importlib.import_module,):\n    f('torch')", [2]),
        ("from importlib import import_module as im\ndef run(f=im):\n    return f('torch')", [2]),
        ("import functools, importlib\nload = functools.partial(importlib.import_module, name)", [2]),
        ("import importlib\nf = lambda n: importlib.import_module(n)", [2]),
        ("imp = __import__\nm = imp(name)", [2]),
    ],
)
def test_an_alias_or_indirect_import_with_no_constant_target_is_flagged(
    source: str, lines: list[int], tmp_path: Path
) -> None:
    """A computed target, or an importer used as a value the checker cannot follow, is a breach."""
    _, path = _plant_module(tmp_path, "fit/dyn2.py", source)
    assert unresolved_dynamic_imports(path) == lines, source


@pytest.mark.parametrize(
    "source",
    [
        "import importlib\nimportlib.reload(sys)",
        "import importlib.metadata\nv = importlib.metadata.version('numpy')",
        "from importlib import resources\nroot = resources.files('kicklab')",
        "import importlib.util\nspec = importlib.util.find_spec('numpy')",
        "import importlib\nm = getattr(importlib, 'reload')",
        "from importlib import import_module as im\nnp = im('numpy')",
        "import importlib\nf = importlib.import_module\nnp = f('numpy')",
        "import importlib\nnp = getattr(importlib, 'import_module')('scipy.signal')",
        "im = Image.open(path)\nim.show()",
        "import functools\nload = functools.partial(print, 'torch')",
        "value = getattr(config, name)\nother = getattr(obj, 'import_modules', None)",
        "import os\nf = os.path.join\ng = f\npath = g('a', 'b')",
        "cfg = {'import_module': 1}\nx = cfg['import_module']",
        "def import_module_name(x):\n    return x\nimport_module_name('torch')",
        "import importlib\nclass A:\n    import_modules = 3\nB = A.import_modules",
        "import importlib\nf = 5\ng = f + 1",
        "mods = ['torch', 'openl3']  # data, not imports\nfor name in mods:\n    print(name)",
    ],
)
def test_the_alias_tracking_does_not_flag_legitimate_code(source: str, tmp_path: Path) -> None:
    _, path = _plant_module(tmp_path, "fit/ctrl.py", source)
    assert banned_imports(path) == [], source
    assert unresolved_dynamic_imports(path) == [], source


def test_the_import_closure_follows_relative_and_string_imports_and_packages(tmp_path: Path) -> None:
    """What a fit module imports may not reach ``embed`` or ``clusters`` through any import form."""
    banned = {"kicklab.embed", "kicklab.clusters"}
    sources = {
        "embed.py": "",
        "clusters.py": "",
        "clean.py": "import json\nfrom . import cleaner",
        "cleaner.py": "from .tools import sums",
        "tools/__init__.py": "",
        "tools/sums.py": "from .. import clean",  # a cycle
        "via_relative.py": "from .hop import x",
        "hop.py": "def f():\n    from . import clusters",
        "via_string.py": "import importlib\nm = importlib.import_module('kicklab.embed')",
        "via_package.py": "from kicklab.heavy import thing",
        "heavy/__init__.py": "from .. import embed",
        "heavy/thing.py": "",
        "via_submodule.py": "from .tools2 import deep",
        "tools2/__init__.py": "",
        "tools2/deep.py": "from ..clusters import find_outliers",
        "fit/__init__.py": "",
        "fit/loss.py": "from ..via_relative import x",
    }
    pkg = tmp_path / "kicklab"
    for rel, source in sources.items():
        _plant_module(tmp_path, rel, source)
    assert closure("kicklab.clean", root=pkg) == {
        "kicklab.clean",
        "kicklab.cleaner",
        "kicklab.tools",
        "kicklab.tools.sums",
    }
    assert "kicklab.clusters" in closure("kicklab.via_relative", root=pkg)
    assert "kicklab.embed" in closure("kicklab.via_string", root=pkg)
    assert "kicklab.embed" in closure("kicklab.via_package", root=pkg)  # the package __init__ runs too
    assert "kicklab.embed" in closure("kicklab.heavy.thing", root=pkg)  # parents of a submodule as well
    assert "kicklab.clusters" in closure("kicklab.via_submodule", root=pkg)
    # end to end: the fit module is clean itself, what it imports is not
    assert banned_imports(pkg / "fit" / "loss.py") == []
    assert fit_violations(pkg) == ["fit/loss.py: kicklab.via_relative reaches kicklab.clusters"]
    assert not closure("kicklab.clean", root=pkg) & banned


def test_fit_violations_lists_every_breach_and_nothing_else(tmp_path: Path) -> None:
    """The function the static test runs on the real package, on a temporary package with plants."""
    pkg = tmp_path / "kicklab"
    for rel, source, _ in MISSED_FORMS:
        _plant_module(tmp_path, rel, source)
    _plant_module(tmp_path, "fit/dyn.py", "import importlib\nm = importlib.import_module(name)")
    _plant_module(tmp_path, "fit/ok.py", "from ..targets_io import load_target\nfrom .. import audio")
    _plant_module(tmp_path, "cli.py", "from .embed import run_embed")  # outside fit: allowed
    _plant_module(tmp_path, "tests/fit_data.py", "import torch")  # tests are out of scope
    assert fit_violations(pkg) == [
        "fit/dyn.py: unresolved string import on line 2",
        "fit/r1.py: imports kicklab.embed",
        "fit/r1.py: imports kicklab.embed.run_embed",
        "fit/r2.py: imports kicklab.embed",
        "fit/r3.py: imports kicklab.clusters",
        "fit/r4.py: imports kicklab.clusters",
        "fit/r4.py: imports kicklab.clusters.find_outliers",
        "fit/r5.py: imports kicklab.embed",
        "fit/r6.py: imports torch",
    ]
    assert fit_violations(PACKAGE) == []  # the real package: no fit code yet, nothing to flag (D-183)
