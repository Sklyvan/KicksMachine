"""Acceptance tests for P2-ANA-023 (joint time-frequency scattering experiment, outside the fitting loop).

* The experiment script runs on synthetic fixtures and writes a result table.
* A static test asserts that no fitting, analysis or CLI code imports the scattering module.
"""

from __future__ import annotations

import ast
import csv
import time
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


def imported_modules(source: str, module: str = "kicklab.x") -> set[str]:
    """Absolute names of every module a source file imports (relative imports resolved against ``module``).

    ``import a.b`` gives ``a.b``; ``from a.b import c`` gives ``a.b`` and ``a.b.c`` (``c`` may be a module);
    ``importlib.import_module("a.b")`` and ``__import__("a.b")`` with a string constant count too. Imports
    inside functions and ``if TYPE_CHECKING`` blocks are found as well (``ast.walk`` visits every node).
    """
    tree = ast.parse(source)
    package = module.rsplit(".", 1)[0] if "." in module else module
    found: set[str] = set()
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
        elif isinstance(node, ast.Call):
            func = node.func
            name = func.attr if isinstance(func, ast.Attribute) else getattr(func, "id", "")
            if name in {"import_module", "__import__"} and node.args:
                arg = node.args[0]
                if isinstance(arg, ast.Constant) and isinstance(arg.value, str):
                    found.add(arg.value)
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
