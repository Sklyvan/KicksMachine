"""P4-PRF-001 row 1: bench.json holds the p99 per block of every preset, mode and block size.

    python bench/host_report.py bench.json [--presets DIR]

exit 0: every figure is there (a figure over its budget is printed, never a failure); 1: something is
missing or not a number, named in the output; 2: unreadable input.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from collections.abc import Callable
from pathlib import Path
from typing import Any

import pytest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / "bench" / "host_report.py"
PRESETS = ("aaa_01", "bbb_01")
FIGURES = {
    "p50_us": 1.0,
    "p99_us": 2.5,
    "max_us": 9.0,
    "p99_pct": 0.01,
    "timer_us": 0.2,
    "ticks_per_us": 1000.0,
}

Run = dict[str, Any]


def runs(aggregates: bool = True) -> list[Run]:
    out: list[Run] = []
    for mode in ("live", "cached", "idle"):
        for preset in PRESETS:
            for block in (128, 64):
                name = f"BM_HostSim/{mode}/{preset}/{block}/iterations:9/manual_time"
                note = (
                    {} if mode == "idle" else {"note_p99_us": 4.0, "note_p99_pct": 0.02}
                )
                base = {"run_name": name, **FIGURES, **note}
                if not aggregates:
                    out += [
                        {
                            **base,
                            "name": name,
                            "run_type": "iteration",
                            "p99_us": p,
                            "max_us": m,
                        }
                        for p, m in ((2.0, 9.0), (2.5, 888.0), (40.0, 9.0))
                    ]
                    continue
                for kind, p99 in (
                    ("mean", 77.0),
                    ("median", 2.5),
                    ("cv", 0.01),
                    ("max", 99.0),
                ):
                    out.append(
                        {
                            **base,
                            "name": f"{name}_{kind}",
                            "run_type": "aggregate",
                            "aggregate_name": kind,
                            "p99_us": p99,
                            "max_us": 888.0 if kind == "max" else 9.0,
                            "iterations": 5,
                            "repetitions": 5,
                        }
                    )
    out.append({"name": "BM_Other", "run_name": "BM_Other", "run_type": "iteration"})
    return out


def report(tmp_path: Path, content: object) -> subprocess.CompletedProcess[str]:
    presets = tmp_path / "presets"
    presets.mkdir(exist_ok=True)
    for stem in PRESETS:
        (presets / f"{stem}.json").write_text("{}", encoding="utf-8")
    (presets / "README.md").write_text("x", encoding="utf-8")
    path = tmp_path / "bench.json"
    text = content if isinstance(content, str) else json.dumps(content)
    path.write_text(text, encoding="utf-8")
    return subprocess.run(
        [sys.executable, str(REPORT), str(path), "--presets", str(presets)],
        capture_output=True,
        text=True,
        check=False,
    )


@pytest.mark.parametrize("aggregates", [True, False])
def test_a_complete_file_passes_and_prints_the_median(
    tmp_path: Path, aggregates: bool
) -> None:
    result = report(tmp_path, {"benchmarks": runs(aggregates)})
    assert result.returncode == 0, result.stdout + result.stderr
    lines = [li for li in result.stdout.splitlines() if "_01" in li]
    assert len(lines) == 12
    assert all("2.50" in li for li in lines)
    assert "77" not in result.stdout
    # The largest block of all repetitions, not the median of their maxima.
    assert all("888.00" in li for li in lines)
    assert "over" not in result.stdout


def test_a_figure_over_its_budget_is_no_failure(tmp_path: Path) -> None:
    data = [{**r, "p99_pct": 99.0} for r in runs()]
    result = report(tmp_path, {"benchmarks": data})
    assert result.returncode == 0
    assert "over" in result.stdout


def test_a_note_on_over_its_budget_is_marked(tmp_path: Path) -> None:
    data = [{**r, "note_p99_pct": 99.0} if "note_p99_pct" in r else r for r in runs()]
    result = report(tmp_path, {"benchmarks": data})
    assert result.returncode == 0
    lines = [li for li in result.stdout.splitlines() if "_01" in li]
    assert sum("over" in li for li in lines) == 8


def test_an_unsteady_p99_is_marked(tmp_path: Path) -> None:
    key = "BM_HostSim/cached/bbb_01/64"
    data = [
        {**r, "p99_us": 0.39}
        if r["run_name"].startswith(key) and r.get("aggregate_name") == "cv"
        else r
        for r in runs()
    ]
    result = report(tmp_path, {"benchmarks": data})
    assert result.returncode == 0
    marked = [li for li in result.stdout.splitlines() if "unsteady" in li]
    assert len(marked) == 1
    assert "cached/bbb_01/64" in marked[0]
    assert "39%" in marked[0]


def test_every_figure_it_reads_is_one_the_benchmark_writes() -> None:
    source = (ROOT / "bench" / "bench_host_sim.cpp").read_text(encoding="utf-8")
    written = set(re.findall(r'state\.counters\["(\w+)"\]', source))
    read = set(re.findall(r'"(\w+_(?:us|pct))"', REPORT.read_text(encoding="utf-8")))
    assert {"p99_us", "note_p99_pct", "ticks_per_us"} <= read
    assert read <= written
    assert 'ComputeStatistics("max"' in source


def test_a_failed_run_fails_the_benchmark_program() -> None:
    source = (ROOT / "bench" / "bench_dsp.cpp").read_text(encoding="utf-8")
    main = source.split("int main(")[1]
    assert re.search(r"hostSimProblems\(\); c > 0\) \{[^}]*return 1;", main)


def without(field: str) -> Callable[[Run], Run | None]:
    return lambda r: {k: v for k, v in r.items() if k != field}


@pytest.mark.parametrize(
    "plant",
    [
        lambda r: None,
        without("p99_us"),
        lambda r: {**r, "p99_us": 0.0},
        lambda r: {**r, "p99_us": -1.0},
        lambda r: {**r, "p99_us": float("nan")},
        lambda r: {**r, "p99_us": "2.5"},
        lambda r: {**r, "p99_us": True},
        lambda r: {**r, "error_occurred": True, "error_message": "not a hit"},
        without("note_p99_us"),
        without("note_p99_pct"),
        lambda r: {**r, "iterations": 4},
    ],
    ids=[
        "missing",
        "no field",
        "zero",
        "negative",
        "nan",
        "text",
        "bool",
        "errored",
        "no note",
        "no note share",
        "lost repetition",
    ],
)
def test_a_planted_defect_is_named(
    tmp_path: Path, plant: Callable[[Run], Run | None]
) -> None:
    key = "BM_HostSim/cached/bbb_01/64"
    data = [plant(r) if r["run_name"].startswith(key) else r for r in runs()]
    result = report(tmp_path, {"benchmarks": [r for r in data if r is not None]})
    assert result.returncode == 1
    assert "cached/bbb_01/64" in result.stdout
    assert "live/aaa_01/128: " not in result.stdout


@pytest.mark.parametrize("content", ["", "{", "[]", '{"benchmarks": 3}', "{}"])
def test_unreadable_input(tmp_path: Path, content: str) -> None:
    assert report(tmp_path, content).returncode == 2


def test_the_windows_command_runs_the_simulator_and_the_report() -> None:
    text = (ROOT / "scripts" / "bench.ps1").read_text(encoding="utf-8")
    assert "[switch]$HostSimulator" in text
    assert "BM_HostSim" in text
    assert "host_report.py" in text
    joan = (ROOT / "docs" / "FOR_JOAN.md").read_text(encoding="utf-8")
    assert r".\scripts\bench.ps1 -HostSimulator" in joan
