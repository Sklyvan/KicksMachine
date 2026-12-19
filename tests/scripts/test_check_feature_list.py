"""Tests for scripts/check_feature_list.py (P0-HAR-006): each violation is planted in a copy."""

from __future__ import annotations

import copy
import json
import subprocess
import sys
from collections.abc import Callable
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "check_feature_list.py"
REAL = ROOT / "feature_list.json"
EM_DASH = chr(0x2014)


def run(path: Path) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), str(path)],
        check=False,
        capture_output=True,
        text=True,
    )


def load() -> dict:
    return json.loads(REAL.read_text(encoding="utf-8"))


def test_real_file_passes_with_default_path() -> None:
    proc = subprocess.run(
        [sys.executable, str(SCRIPT)],
        check=False,
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    assert proc.returncode == 0, proc.stderr


def test_real_file_passes_with_explicit_path() -> None:
    assert run(REAL).returncode == 0


def _dup(d: dict) -> None:
    d["features"][1]["id"] = d["features"][0]["id"]


def _unknown_dep(d: dict) -> None:
    d["features"][0]["depends_on"].append("NOPE-999")


def _self_dep(d: dict) -> None:
    d["features"][0]["depends_on"] = [d["features"][0]["id"]]


def _cycle(d: dict) -> None:
    a, b = d["features"][0], d["features"][1]
    a["depends_on"] = [b["id"]]
    b["depends_on"] = [a["id"]]


def _schema(d: dict) -> None:
    d["schema_version"] = 2


def _too_few(d: dict) -> None:
    d["features"] = d["features"][:50]


def _too_many(d: dict) -> None:
    d["features"] += [
        {**copy.deepcopy(d["features"][0]), "id": f"X-{i}"} for i in range(100)
    ]


def _passes_not_bool(d: dict) -> None:
    d["features"][0]["passes"] = "true"


def _missing_key(d: dict) -> None:
    del d["features"][0]["acceptance_tests"]


def _bad_type(d: dict) -> None:
    d["features"][0]["priority"] = "1"


def _empty_tests(d: dict) -> None:
    d["features"][0]["acceptance_tests"] = []


def _features_not_list(d: dict) -> None:
    d["features"] = {}


MUTATIONS: dict[str, tuple[Callable[[dict], None], str]] = {
    "duplicate_id": (_dup, "duplicate id"),
    "unknown_dependency": (_unknown_dep, "unknown id"),
    "self_dependency": (_self_dep, "itself"),
    "cycle": (_cycle, "cycle"),
    "schema_version": (_schema, "schema_version"),
    "too_few": (_too_few, "feature count"),
    "too_many": (_too_many, "feature count"),
    "passes_not_boolean": (_passes_not_bool, "'passes'"),
    "missing_key": (_missing_key, "missing key"),
    "wrong_type": (_bad_type, "'priority'"),
    "empty_acceptance_tests": (_empty_tests, "acceptance_tests"),
    "features_not_list": (_features_not_list, "'features' must be a list"),
}


@pytest.mark.parametrize("name", sorted(MUTATIONS))
def test_each_violation_fails(tmp_path: Path, name: str) -> None:
    mutate, expected = MUTATIONS[name]
    data = load()
    mutate(data)
    bad = tmp_path / "feature_list.json"
    bad.write_text(json.dumps(data), encoding="utf-8")
    proc = run(bad)
    assert proc.returncode == 1
    assert expected in proc.stderr


def _sized(n: int) -> dict:
    data = load()
    template = copy.deepcopy(data["features"][0])
    template["depends_on"] = []
    data["features"] = [
        {**copy.deepcopy(template), "id": f"F-{i:03d}"} for i in range(n)
    ]
    return data


@pytest.mark.parametrize(
    ("count", "ok"), [(199, False), (200, True), (280, True), (281, False)]
)
def test_feature_count_bounds(tmp_path: Path, count: int, ok: bool) -> None:
    path = tmp_path / "feature_list.json"
    path.write_text(json.dumps(_sized(count)), encoding="utf-8")
    proc = run(path)
    assert (proc.returncode == 0) is ok, proc.stderr
    if not ok:
        assert "feature count" in proc.stderr


def test_boolean_schema_version_fails(tmp_path: Path) -> None:
    data = load()
    data["schema_version"] = True
    path = tmp_path / "feature_list.json"
    path.write_text(json.dumps(data), encoding="utf-8")
    proc = run(path)
    assert proc.returncode == 1
    assert "schema_version" in proc.stderr


def test_em_dash_fails(tmp_path: Path) -> None:
    data = load()
    data["features"][0]["description"] += f" a {EM_DASH} b"
    bad = tmp_path / "feature_list.json"
    bad.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
    proc = run(bad)
    assert proc.returncode == 1
    assert "em dash" in proc.stderr


def test_invalid_json_and_missing_file_fail(tmp_path: Path) -> None:
    bad = tmp_path / "f.json"
    bad.write_text("{not json", encoding="utf-8")
    assert run(bad).returncode == 1
    assert run(tmp_path / "absent.json").returncode == 1
