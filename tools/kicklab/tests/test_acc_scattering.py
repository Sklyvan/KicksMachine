"""Acceptance tests for P2-ANA-023 (joint time-frequency scattering experiment, outside the fitting loop).

* The experiment script runs on synthetic fixtures and writes a result table.
* A static test asserts that no fitting, analysis or CLI code imports the scattering module.
"""

from __future__ import annotations

import ast
import csv
import time
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
import pytest

import kicklab
from kicklab.config import REPO_ROOT, private_dir
from kicklab.experiments import scattering

PACKAGE_DIR = Path(kicklab.__file__).resolve().parent
EXPERIMENTS_DIR = PACKAGE_DIR / "experiments"
TESTS_DIR = PACKAGE_DIR / "tests"
SCRIPTS_DIR = REPO_ROOT / "scripts"
FORBIDDEN = "kicklab.experiments"


# --------------------------------------------------------------------------- the static import checker


IMPORTERS = frozenset({"import_module", "__import__"})
_IMPORT_MODULES = frozenset({"importlib", "builtins"})


@dataclass(frozen=True)
class ImportSite:
    """A string import found in a source file: its line and its constant target (None if not constant)."""

    line: int
    name: str | None


@dataclass
class _Names:
    """Names bound to an importer callable (``import_module``, ``__import__``) or to its module."""

    callables: set[str] = field(default_factory=lambda: set(IMPORTERS))
    modules: set[str] = field(default_factory=lambda: {*_IMPORT_MODULES, "__builtins__"})


def _const_str(node: ast.AST | None) -> str | None:
    return node.value if isinstance(node, ast.Constant) and isinstance(node.value, str) else None


def _call_name(func: ast.AST) -> str:
    return func.attr if isinstance(func, ast.Attribute) else getattr(func, "id", "")


def _is_namespace(node: ast.AST, names: _Names) -> bool:
    """``importlib``, ``builtins``, ``X.__dict__``, ``vars(X)`` or ``globals()``: mappings of importers."""
    if isinstance(node, ast.Name):
        return node.id in names.modules
    if isinstance(node, ast.Attribute):
        return node.attr == "__dict__"
    return isinstance(node, ast.Call) and _call_name(node.func) in {"vars", "globals", "locals"}


def _is_importer(node: ast.AST, names: _Names) -> bool:
    """True when ``node`` evaluates to ``import_module`` or ``__import__`` by any form the checker follows.

    A name bound to one (``from importlib import import_module as im``, ``f = importlib.import_module``),
    an attribute (``importlib.import_module``, ``builtins.__import__``, ``f.__call__``), a constant key of
    ``importlib.__dict__``, ``vars(importlib)``, ``globals()`` or ``__builtins__``,
    ``getattr(x, "import_module")``, ``operator.attrgetter("import_module")(x)`` and a walrus of any of these.
    """
    if isinstance(node, ast.Name):
        return node.id in names.callables
    if isinstance(node, ast.Attribute):
        return node.attr in IMPORTERS or (node.attr == "__call__" and _is_importer(node.value, names))
    if isinstance(node, ast.NamedExpr):
        return _is_importer(node.value, names)
    if isinstance(node, ast.Subscript):
        return _const_str(node.slice) in IMPORTERS and _is_namespace(node.value, names)
    if isinstance(node, ast.Call):
        if _call_name(node.func) == "getattr" and len(node.args) >= 2:
            return _const_str(node.args[1]) in IMPORTERS
        inner = node.func
        if isinstance(inner, ast.Call) and _call_name(inner.func) == "attrgetter" and inner.args:
            return _const_str(inner.args[0]) in IMPORTERS
    return False


def _bindings(tree: ast.AST) -> list[tuple[str, ast.AST]]:
    """Every ``name = value`` pair of the file (tuple targets matched element by element, walrus included)."""

    def pairs(target: ast.AST, value: ast.AST) -> list[tuple[str, ast.AST]]:
        if isinstance(target, ast.Name):
            return [(target.id, value)]
        both = isinstance(target, (ast.Tuple, ast.List)) and isinstance(value, (ast.Tuple, ast.List))
        if both and len(target.elts) == len(value.elts):
            return [p for t, v in zip(target.elts, value.elts, strict=True) for p in pairs(t, v)]
        return []

    found: list[tuple[str, ast.AST]] = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Assign):
            found += [p for t in node.targets for p in pairs(t, node.value)]
        elif isinstance(node, ast.AnnAssign) and node.value is not None:
            found += pairs(node.target, node.value)
        elif isinstance(node, ast.NamedExpr):
            found += pairs(node.target, node.value)
    return found


def _track_names(tree: ast.AST) -> _Names:
    """Names that hold an importer or its module anywhere in the file (flow-insensitive, to a fixed point)."""
    names = _Names()
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            names.modules.update(a.asname for a in node.names if a.asname and a.name in _IMPORT_MODULES)
        elif isinstance(node, ast.ImportFrom):
            names.callables.update(a.asname for a in node.names if a.asname and a.name in IMPORTERS)
    bindings = _bindings(tree)
    changed = True
    while changed:
        changed = False
        for name, value in bindings:
            if isinstance(value, ast.Name) and value.id in names.modules:
                bucket = names.modules
            elif _is_importer(value, names):
                bucket = names.callables
            else:
                continue
            if name not in bucket:
                bucket.add(name)
                changed = True
    return names


def string_imports(source: str) -> list[ImportSite]:
    """Every string import in ``source`` with its constant target, or None where a static check cannot tell.

    Covers ``importlib.import_module`` and ``__import__`` however they are reached: by their own name, by
    attribute, through an alias (``from importlib import import_module as im``), through an assigned name
    (``f = importlib.import_module``, also chained, in tuples and with a walrus), through ``getattr`` with a
    constant name, a constant key of ``importlib.__dict__``, ``vars(importlib)``, ``globals()`` or
    ``__builtins__``, ``operator.attrgetter``, ``functools.partial`` and by keyword (``name="torch"``). A
    target that is not one string constant gives None, and so do these uses it cannot follow: an importer
    stored in a list, passed to ``map`` or as a default, and ``getattr`` of ``importlib`` or ``builtins``
    with a computed name.

    Not covered, and not reported either: ``exec`` and ``eval`` of source text, ``compile``, loading a file
    by path (``importlib.util.spec_from_file_location``), an importer fetched from a module the file does
    not name (``sys.modules[x]``), names built by ``setattr`` or ``globals().update``, a namespace dict kept
    in a variable (``d = vars(importlib)``) or read with ``.get`` or a computed key, an ``attrgetter`` kept
    in a variable or aliased, ``getattr`` itself aliased, ``operator.methodcaller``, ``__getattribute__``,
    ``importlib._bootstrap``, ``runpy`` and ``pkgutil.resolve_name``. These are deliberate evasions, left to
    code review.
    """
    tree = ast.parse(source)
    names = _track_names(tree)
    consumed: set[int] = set()

    def consume(node: ast.AST) -> None:
        consumed.add(id(node))
        if isinstance(node, ast.Attribute) and node.attr == "__call__":
            consume(node.value)
        elif isinstance(node, ast.NamedExpr):
            consume(node.value)

    def target(call: ast.Call, args: list[ast.expr]) -> str | None:
        first = args[0] if args else None
        if first is None:
            first = next((k.value for k in call.keywords if k.arg == "name"), None)
        return _const_str(first)

    sites: list[ImportSite] = []
    for _, value in _bindings(tree):
        if _is_importer(value, names):
            consume(value)  # an alias, followed by name; not a use
    for node in ast.walk(tree):
        if not isinstance(node, ast.Call):
            continue
        if _is_importer(node.func, names):
            consume(node.func)
            sites.append(ImportSite(node.lineno, target(node, node.args)))
        elif _call_name(node.func) == "partial" and node.args and _is_importer(node.args[0], names):
            consume(node.args[0])
            sites.append(ImportSite(node.lineno, target(node, node.args[1:])))
        elif _call_name(node.func) == "getattr" and len(node.args) >= 2:
            host, attr = node.args[0], node.args[1]
            if isinstance(host, ast.Name) and host.id in names.modules and _const_str(attr) is None:
                sites.append(ImportSite(node.lineno, None))  # getattr(importlib, computed)
    for node in ast.walk(tree):
        loads = isinstance(getattr(node, "ctx", ast.Load()), ast.Load)
        reference = isinstance(node, (ast.Name, ast.Attribute, ast.Subscript, ast.Call)) and loads
        if reference and id(node) not in consumed and _is_importer(node, names):
            sites.append(ImportSite(node.lineno, None))  # an importer used as a value
    return sorted(sites, key=lambda s: (s.line, s.name or ""))


def imported_modules(source: str, module: str = "kicklab.x") -> set[str]:
    """Absolute names of every module a source file imports (relative imports resolved against ``module``).

    ``import a.b`` gives ``a.b``; ``from a.b import c`` gives ``a.b`` and ``a.b.c`` (``c`` may be a module);
    string imports with a constant target count too, however the importer is reached (see
    :func:`string_imports`). Imports inside functions and ``if TYPE_CHECKING`` blocks are found as well
    (``ast.walk`` visits every node).
    """
    tree = ast.parse(source)
    package = module.rsplit(".", 1)[0] if "." in module else module
    found: set[str] = {s.name for s in string_imports(source) if s.name}
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            found.update(alias.name for alias in node.names)
        elif isinstance(node, ast.ImportFrom):
            base = node.module or ""
            if node.level:
                parts = package.split(".")
                parts = parts[: len(parts) - node.level + 1]
                base = ".".join([*parts, base]) if base else ".".join(parts)
            found.add(base)
            found.update(f"{base}.{alias.name}" for alias in node.names)
    return found


def imports_forbidden(source: str, module: str = "kicklab.x", forbidden: str = FORBIDDEN) -> bool:
    """True when the source imports ``forbidden`` or anything below it."""
    return any(m == forbidden or m.startswith(forbidden + ".") for m in imported_modules(source, module))


def _dotted(path: Path) -> str:
    rel = path.resolve().relative_to(PACKAGE_DIR.parent)
    parts = list(rel.with_suffix("").parts)
    if parts[-1] == "__init__":
        parts.pop()
    return ".".join(parts)


def _modules_outside_experiments() -> list[Path]:
    """Every Python module of ``tools/kicklab`` except the experiments and the tests, plus ``scripts/``."""
    files = [
        p
        for p in PACKAGE_DIR.rglob("*.py")
        if EXPERIMENTS_DIR not in p.parents and TESTS_DIR not in p.parents and "__pycache__" not in p.parts
    ]
    files += sorted(SCRIPTS_DIR.rglob("*.py"))
    return files


def test_no_fitting_or_analysis_code_imports_the_scattering_module() -> None:
    """Test asserts fitting code never imports the scattering module."""
    files = _modules_outside_experiments()
    names = {p.name for p in files}
    assert {"analyze.py", "targets.py", "cli.py", "__init__.py", "modulation.py"} <= names
    assert any(p.parent == SCRIPTS_DIR for p in files)
    offenders = []
    for path in files:
        module = _dotted(path) if PACKAGE_DIR in path.parents or path == PACKAGE_DIR else path.stem
        if imports_forbidden(path.read_text(encoding="utf-8"), module):
            offenders.append(str(path.relative_to(REPO_ROOT)))
    assert offenders == []


def test_package_init_does_not_import_experiments() -> None:
    init = PACKAGE_DIR / "__init__.py"
    assert not imports_forbidden(init.read_text(encoding="utf-8"), "kicklab")
    for name in ("analyze.py", "targets.py", "cli.py"):
        assert not imports_forbidden((PACKAGE_DIR / name).read_text(encoding="utf-8"), f"kicklab.{name[:-3]}")


@pytest.mark.parametrize(
    ("planted", "module"),
    [
        ("import kicklab.experiments.scattering", "kicklab.fit.loss"),
        ("import kicklab.experiments", "kicklab.fit.loss"),
        ("from kicklab.experiments import scattering", "kicklab.fit.loss"),
        ("from kicklab.experiments.scattering import estimate_rates", "kicklab.fit.loss"),
        ("from kicklab import experiments", "kicklab.fit.loss"),
        ("from .experiments import scattering", "kicklab.analyze"),
        ("from .experiments.scattering import scattering as s", "kicklab.targets"),
        ("from . import experiments", "kicklab.cli"),
        ("from ..experiments import scattering", "kicklab.fit.loss"),
        (
            "def f():\n    from kicklab.experiments.scattering import scattering\n    return scattering",
            "kicklab.x",
        ),
        ("import importlib\nmod = importlib.import_module('kicklab.experiments.scattering')", "kicklab.x"),
        ("mod = __import__('kicklab.experiments.scattering')", "kicklab.x"),
    ],
)
def test_checker_catches_a_planted_import(planted: str, module: str, tmp_path: Path) -> None:
    """The static test would fail on a planted import: the same checker run on a temporary source file."""
    target = tmp_path / "planted.py"
    target.write_text(planted + "\n", encoding="utf-8")
    assert imports_forbidden(target.read_text(encoding="utf-8"), module)


@pytest.mark.parametrize(
    "innocent",
    [
        "import numpy as np\nfrom kicklab.features import modulation",
        "from kicklab.config import private_dir",
        "x = 'kicklab.experiments is only a string'  # kicklab.experiments in a comment",
        "from .features import spectral",
        "import kicklab.experimental_notes",
    ],
)
def test_checker_does_not_flag_unrelated_code(innocent: str) -> None:
    assert not imports_forbidden(innocent + "\n", "kicklab.fit.loss")


def test_experiment_module_stays_out_of_the_analysis_cache() -> None:
    """The experiment imports nothing that analyses a library or writes a feature cache."""
    source = (EXPERIMENTS_DIR / "scattering.py").read_text(encoding="utf-8")
    modules = imported_modules(source, "kicklab.experiments.scattering")
    assert {"kicklab.config", "kicklab.features.modulation", "kicklab.tests.synth"} <= modules  # what it uses
    for banned in (
        "analyze",
        "targets",
        "cli",
        "scan",
        "classify",
        "audio",
        "embed",
        "clusters",
        "mixextract",
    ):
        assert not any(m == f"kicklab.{banned}" or m.startswith(f"kicklab.{banned}.") for m in modules)
    assert "write_parquet" not in source and "to_parquet" not in source  # no feature-cache writer


# --------------------------------------------------------------------------- the experiment itself


def test_experiment_script_runs_on_fixtures_and_writes_a_result_table(tmp_path: Path) -> None:
    """Experiment script runs on fixtures and writes a result table."""
    out = tmp_path / "scattering_table.csv"
    start = time.perf_counter()
    rc = scattering.main(["--out", str(out)])
    elapsed = time.perf_counter() - start
    assert rc == 0
    assert elapsed < 30.0
    with out.open(newline="", encoding="utf-8") as fh:
        rows = list(csv.DictReader(fh))
    assert tuple(rows[0]) == scattering.TABLE_COLUMNS
    assert len(rows) == len(scattering.fixture_grid()) == 16
    assert {r["kind"] for r in rows} == {"am", "fm"}
    assert len({r["fixture_id"] for r in rows}) == len(rows)
    for row in rows:
        true = float(row["true_rate_hz"])
        assert np.isfinite(float(row["scattering_rate_hz"])) and np.isfinite(float(row["production_rate_hz"]))
        assert float(row["scattering_minus_production_hz"]) == pytest.approx(
            float(row["scattering_rate_hz"]) - float(row["production_rate_hz"]), abs=2e-4
        )
        assert abs(float(row["production_rate_hz"]) - true) < 0.5  # production features, ground truth
        assert abs(float(row["scattering_rate_hz"]) - true) < 1.0  # scattering, within 1 Hz


def test_scattering_separates_am_from_fm_energy() -> None:
    am = scattering.estimate_rates(_scatter(scattering.Fixture("a", "am", 15.0, 0.4)))
    fm = scattering.estimate_rates(_scatter(scattering.Fixture("f", "fm", 6.0, 200.0)))
    assert am["am_energy"] > 2 * am["fm_energy"]
    assert fm["fm_energy"] > fm["am_energy"]


def _scatter(fixture: scattering.Fixture) -> dict[str, np.ndarray]:
    x = scattering.render(fixture)
    return scattering.scattering(x[480 + 5760 : 480 + 23520], scattering.SR)


def test_default_output_is_private_and_not_in_the_repository_tree() -> None:
    out = scattering.default_output()
    assert private_dir() in out.parents
    assert out.suffix == ".csv"
    if private_dir() == REPO_ROOT / "data" / "private":
        assert (REPO_ROOT / "data" / "private") in out.parents  # git-ignored folder


def test_morlet_bank_is_analytic_zero_mean_and_peaks_at_its_centre() -> None:
    n, fs = 2000, float(scattering.FS)
    bank = scattering.morlet_bank(n, fs, [20.0, 80.0], 3.0)
    freqs = np.fft.fftfreq(n, 1 / fs)
    assert np.all(bank[:, freqs < 0] == 0)
    assert np.all(bank[:, 0] < 1e-9)  # no DC
    for row, fc in zip(bank, (20.0, 80.0), strict=True):
        assert freqs[np.argmax(row)] == pytest.approx(fc, abs=1.0)
        assert row.max() == pytest.approx(1.0, abs=0.15)


def test_scattering_rejects_short_segments_and_tolerates_nan() -> None:
    with pytest.raises(ValueError):
        scattering.scattering(np.zeros(100), scattering.SR)
    x = scattering.render(scattering.Fixture("a", "am", 15.0, 0.4))[480 + 5760 : 480 + 23520].copy()
    x[100] = np.nan
    out = scattering.estimate_rates(scattering.scattering(x, scattering.SR))
    assert np.isfinite(out["am_rate_hz"])
