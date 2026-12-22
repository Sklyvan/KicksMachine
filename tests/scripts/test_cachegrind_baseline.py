"""P3-PRF-001 rows 5 and 6: the Cachegrind baseline and the +10% instruction gate (D-514, D-515).

The gate script is loaded as a module, count_instructions is stubbed and the real main() runs, so
neither valgrind nor a build is needed. No network.
"""

from __future__ import annotations

import hashlib
import importlib.util
import json
import logging
import re
import sys
from pathlib import Path
from types import ModuleType

import pytest

REPO = Path(__file__).resolve().parents[2]
GATE = REPO / "bench" / "cachegrind_gate.py"
BASELINE = REPO / "bench" / "instructions_baseline.json"
WORKLOAD = "bench/instr_workload.cpp"

# The first committed measurement (contract row 5), and the SHA-256 (LF) of the workload it
# measured. It binds while the workload is that one. A baseline for an edited workload is free of
# it; one for a new runner image with the same workload replaces these values from the same CI log.
FIRST_WORKLOAD_SHA = "c4a6b2ff512df182da36a4244186e51d79d2a68287b25259c95916101b6b1e8c"
FIRST_COUNT = 99082223
FIRST_CHECK_RUNS = {"158114764138", "157894521139"}  # the two main commits of D-514
FIRST_COMPILER = "15.2"
FIRST_IMAGE = "ubuntu-26.04"

ABSOLUTE_PATH = re.compile(
    r"""(?:^|[\s="'(,;])(?:/(?!/)[\w.~-]|~[\\/]|[A-Za-z]:[\\/]|\\\\)"""
)


def workload_sha256() -> str:
    data = (REPO / WORKLOAD).read_bytes().replace(b"\r\n", b"\n")
    return hashlib.sha256(data).hexdigest()


def baseline() -> dict:
    assert BASELINE.is_file(), "bench/instructions_baseline.json is missing"
    data = json.loads(BASELINE.read_text(encoding="utf-8"))
    assert isinstance(data, dict)
    return data


def strings(value: object) -> list[str]:
    if isinstance(value, dict):
        return [s for k, v in value.items() for s in [str(k), *strings(v)]]
    if isinstance(value, list):
        return [s for v in value for s in strings(v)]
    return [value] if isinstance(value, str) else []


# Row 5: the baseline file.


def test_the_baseline_holds_a_positive_integer_count() -> None:
    count = baseline().get("instructions")
    assert type(count) is int, f"instructions must be an integer, got {count!r}"
    assert count > 0


def test_the_baseline_names_the_workload_it_measured() -> None:
    data = baseline()
    assert data.get("workload") == WORKLOAD
    assert data.get("target") == "km_instr"
    assert data.get("workload_sha256") == workload_sha256(), (
        "the workload changed: regenerate the baseline from a CI log (D-514)"
    )


@pytest.mark.parametrize("key", ["compiler", "image", "build"])
def test_the_baseline_records_where_the_count_comes_from(key: str) -> None:
    value = baseline().get(key)
    assert isinstance(value, str) and value.strip(), key


def test_the_baseline_names_a_ci_check_run() -> None:
    run = baseline().get("check_run")
    assert type(run) in (int, str), run
    assert re.fullmatch(r"[0-9]+", str(run)), run


def test_the_baseline_holds_no_absolute_path() -> None:
    found = [s for s in strings(baseline()) if ABSOLUTE_PATH.search(s)]
    assert found == []


def test_the_first_baseline_is_the_ci_measurement() -> None:
    data = baseline()
    if (
        workload_sha256() != FIRST_WORKLOAD_SHA
        or FIRST_COMPILER not in data["compiler"]
        or FIRST_IMAGE not in data["image"]
    ):
        return  # edited workload or new toolchain: a later measurement (D-514), checked above
    assert data["instructions"] == FIRST_COUNT
    assert str(data["check_run"]) in FIRST_CHECK_RUNS


@pytest.mark.parametrize(
    ("text", "absolute"),
    [
        ("/opt/km/build", True),
        ("-DCMAKE_CXX_COMPILER=/usr/bin/g++", True),
        ("C:\\work\\km", True),
        ("cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release", False),
        ("bench/instr_workload.cpp", False),
        ("https://example.invalid/runs/1", False),
    ],
)
def test_the_absolute_path_pattern_bites(text: str, absolute: bool) -> None:
    assert bool(ABSOLUTE_PATH.search(text)) is absolute


# Row 6: the +10% gate, through the real main().


def load_gate() -> ModuleType:
    spec = importlib.util.spec_from_file_location("cachegrind_gate", GATE)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run_gate(monkeypatch: pytest.MonkeyPatch, path: Path, count: int) -> int:
    gate = load_gate()
    seen: list[str] = []

    def stub(exe: str) -> int:
        seen.append(exe)
        return count

    monkeypatch.setattr(gate, "count_instructions", stub)
    argv = ["cachegrind_gate.py", "--exe", "km_instr", "--baseline", str(path)]
    monkeypatch.setattr(sys, "argv", [*argv, "--max-regression", "0.10"])
    code = gate.main()
    assert seen == ["km_instr"]
    return code


@pytest.mark.parametrize(
    ("count", "code"),
    [(1_090_000, 0), (1_110_000, 1), (900_000, 0), (1_000_000, 0)],
    ids=["plus-9", "plus-11", "minus-10", "equal"],
)
def test_the_gate_allows_ten_percent(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, count: int, code: int
) -> None:
    path = tmp_path / "baseline.json"
    path.write_text(json.dumps({"instructions": 1_000_000}), encoding="utf-8")
    assert run_gate(monkeypatch, path, count) == code


@pytest.mark.parametrize(("over", "code"), [(0, 0), (1, 1)], ids=["at", "one-over"])
def test_the_committed_baseline_gates_at_ten_percent(
    monkeypatch: pytest.MonkeyPatch,
    caplog: pytest.LogCaptureFixture,
    over: int,
    code: int,
) -> None:
    count = baseline()["instructions"]
    caplog.set_level(logging.INFO)
    assert run_gate(monkeypatch, BASELINE, (11 * count) // 10 + over) == code
    assert f"baseline: {count}" in caplog.text
    assert "no baseline" not in caplog.text


def test_the_ci_job_reads_the_committed_baseline() -> None:
    text = (REPO / ".github" / "workflows" / "linux-quality.yml").read_text(
        encoding="utf-8"
    )
    assert re.search(
        r"cachegrind_gate\.py .*--baseline bench/instructions_baseline\.json"
        r" --max-regression 0\.10",
        text,
    )
