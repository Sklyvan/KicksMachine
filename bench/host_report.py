"""Prints the host simulator's figures out of a Google Benchmark JSON (P4-PRF-001).

    python bench/host_report.py build/bench.json [--presets DIR...]

Of several repetitions the median counts, for "max" the largest block of all. The shares
of one core (p99 of all blocks, p99 of the blocks in which a note starts) stand next to
the BRIEF 9b budget. One over it is marked, not failed: only the reference machine can
decide that. "unsteady": the p99 varies by over 10 percent between the repetitions.
Exit 0: every bundled preset has its figures, 1: something is missing, a repetition is
lost or a figure is not a number, 2: unreadable input.
"""

from __future__ import annotations

import argparse
import json
import math
import statistics
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
# The retired presets are measured too: the figures of zaag_01 are what others are compared with (D-697).
PRESETS = [ROOT / "plugin" / "presets", ROOT / "tests" / "fixtures" / "retired"]
PREFIX = "BM_HostSim/"
BUDGET_PCT = {"live": 5.0, "cached": 0.3, "idle": 0.05}  # of one core, BRIEF 9b
BLOCKS = ("128", "64")
FIELDS = ("p50_us", "p99_us", "max_us", "timer_us", "p99_pct", "ticks_per_us")
NOTE_FIELDS = ("note_p99_us", "note_p99_pct")  # not when idle
UNSTEADY = 0.10  # standard deviation of the p99 over its mean

Run = dict[str, Any]


def usable(value: object) -> bool:
    return (
        isinstance(value, (int, float))
        and not isinstance(value, bool)
        and math.isfinite(value)
        and value > 0
    )


def figure(runs: list[Run], field: str) -> float | None:
    """Over the repetitions, or None unless every one of them has the figure."""
    kind = "max" if field == "max_us" else "median"
    chosen = [r for r in runs if r.get("aggregate_name") == kind]
    chosen = chosen or [r for r in runs if "aggregate_name" not in r]
    values: list[Any] = [r.get(field) for r in chosen]
    if not values or not all(usable(v) for v in values):
        return None
    return float(max(values) if kind == "max" else statistics.median(values))


def spread(runs: list[Run]) -> float:
    """Relative standard deviation of the p99 over the repetitions, 0 for a single one."""
    for run in runs:
        if run.get("aggregate_name") == "cv":
            return float(run["p99_us"]) if usable(run.get("p99_us")) else 0.0
    values = [r["p99_us"] for r in runs if usable(r.get("p99_us"))]
    if len(values) < 2:
        return 0.0
    return statistics.stdev(values) / statistics.mean(values)


def finding(runs: list[Run], mode: str) -> str | None:
    """What is wrong with the runs of one mode, preset and block size."""
    if not runs:
        return "missing"
    for run in runs:
        if run.get("error_occurred"):
            return str(run.get("error_message") or "failed")
        # An aggregate counts the repetitions that succeeded; the others leave no row.
        if run.get("aggregate_name") == "median" and run.get("iterations") != run.get(
            "repetitions"
        ):
            return "a repetition failed"
    fields = FIELDS if mode == "idle" else FIELDS + NOTE_FIELDS
    bad = [f for f in fields if figure(runs, f) is None]
    return f"no usable {', '.join(bad)}" if bad else None


def line(key: str, runs: list[Run], budget: float) -> str:
    def text(field: str, form: str = ".2f", unit: str = "") -> str:
        value = figure(runs, field)
        return "-" if value is None else f"{value:{form}}{unit}"

    shares = [figure(runs, f) or 0.0 for f in ("p99_pct", "note_p99_pct")]
    varies = spread(runs)
    return (
        f"{key:26}{text('p50_us'):>8}{text('p99_us'):>8}{text('note_p99_us'):>10}"
        f"{text('max_us'):>9}{text('timer_us'):>7}{text('p99_pct', '.3f', '%'):>9}"
        f"{text('note_p99_pct', '.3f', '%'):>10}{budget:>7}%"
        + (" over" if max(shares) > budget else "")
        + (f"  unsteady, {varies:.0%}" if varies > UNSTEADY else "")
    )


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Host simulator figures (P4-PRF-001)")
    parser.add_argument("json", type=Path)
    parser.add_argument("--presets", type=Path, nargs="+", default=PRESETS)
    args = parser.parse_args(argv)
    by_key: dict[str, list[Run]] = {}
    try:
        for run in json.loads(args.json.read_text(encoding="utf-8"))["benchmarks"]:
            name = str(run.get("run_name", run.get("name", "")))
            if name.startswith(PREFIX):
                key = "/".join(name[len(PREFIX) :].split("/")[:3])
                by_key.setdefault(key, []).append(run)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        print(f"{args.json.name}: not a benchmark JSON ({type(error).__name__})")
        return 2
    presets = sorted(p.stem for folder in args.presets for p in folder.glob("*.json"))
    if not presets:
        print("no preset files found")
        return 2

    findings: list[str] = []
    ticks: float | None = None
    print("Thread time per block in us, then the share of one core")
    print(
        f"{'':26}{'p50':>8}{'p99':>8}{'note p99':>10}{'max':>9}{'timer':>7}"
        f"{'p99':>9}{'note p99':>10}{'budget':>8}"
    )
    for mode, budget in BUDGET_PCT.items():
        for key in (f"{mode}/{p}/{b}" for p in presets for b in BLOCKS):
            runs = by_key.get(key, [])
            if (problem := finding(runs, mode)) is not None:
                findings.append(f"{key}: {problem}")
                continue
            ticks = figure(runs, "ticks_per_us")
            print(line(key, runs, budget))
    if ticks is not None:
        print(
            f"Clock: {ticks:.0f} ticks per us (Windows: about the base clock of the CPU "
            "in MHz, else the times are wrong; other systems: 1000)"
        )
    for text in findings:
        print(text)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
