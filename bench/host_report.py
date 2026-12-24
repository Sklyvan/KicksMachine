"""Prints the host simulator's figures out of a Google Benchmark JSON and checks that none is missing
(P4-PRF-001).

    python bench/host_report.py build/bench.json [--presets DIR]

Of several repetitions the median counts. The share of one core stands next to its BRIEF 9b budget; a
figure over it is marked, not failed: only the reference machine can decide that.
Exit 0: every bundled preset has its figures, 1: something is missing or not a number, 2: unreadable input.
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
PREFIX = "BM_HostSim/"
BUDGET_PCT = {"live": 5.0, "cached": 0.3, "idle": 0.05}  # of one core, BRIEF 9b
BLOCKS = ("128", "64")


def is_time(value: object) -> bool:
    return (
        isinstance(value, (int, float))
        and not isinstance(value, bool)
        and math.isfinite(value)
        and value > 0
    )


def figure(runs: list[dict[str, Any]], field: str) -> float | None:
    """The median over the repetitions, or None unless every one of them has the figure."""
    medians = [r for r in runs if r.get("aggregate_name") == "median"]
    chosen = medians or [r for r in runs if "aggregate_name" not in r]
    values = [r.get(field) for r in chosen]
    if not values or not all(is_time(v) for v in values):
        return None
    return statistics.median(values)  # type: ignore[type-var]


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Host simulator figures (P4-PRF-001)")
    parser.add_argument("json", type=Path)
    parser.add_argument("--presets", type=Path, default=ROOT / "plugin" / "presets")
    args = parser.parse_args(argv)
    try:
        runs = json.loads(args.json.read_text(encoding="utf-8"))["benchmarks"]
        by_key: dict[str, list[dict[str, Any]]] = {}
        for run in runs:
            name = str(run.get("run_name", run.get("name", "")))
            if name.startswith(PREFIX):
                key = "/".join(name[len(PREFIX) :].split("/")[:3])
                by_key.setdefault(key, []).append(run)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        print(f"{args.json.name}: not a Google Benchmark JSON ({type(error).__name__})")
        return 2
    presets = sorted(p.stem for p in args.presets.glob("*.json"))
    if not presets:
        print("no preset files found")
        return 2

    findings: list[str] = []
    print(
        "Thread time per block in us, median of the repetitions; share: p99 of one core"
    )
    print(
        f"{'':28}{'p50':>9}{'p99':>9}{'max':>9}{'note p99':>10}{'timer':>8}{'share':>9}  budget"
    )
    for mode, budget in BUDGET_PCT.items():
        for preset in presets:
            for block in BLOCKS:
                key = f"{mode}/{preset}/{block}"
                found = by_key.get(key, [])
                errors = [
                    str(r.get("error_message", ""))
                    for r in found
                    if r.get("error_occurred")
                ]
                fields = ["p50_us", "p99_us", "max_us", "timer_us", "p99_pct"]
                if mode != "idle":
                    fields.append("note_p99_us")
                values = {f: figure(found, f) for f in fields}
                bad = [f for f, v in values.items() if v is None]
                if errors:
                    findings.append(f"{key}: {errors[0] or 'failed'}")
                elif not found:
                    findings.append(f"{key}: missing")
                elif bad:
                    findings.append(f"{key}: no usable {', '.join(bad)}")
                else:
                    v = {f: x for f, x in values.items() if x is not None}
                    note = (
                        f"{v['note_p99_us']:10.2f}" if mode != "idle" else f"{'-':>10}"
                    )
                    mark = " over" if v["p99_pct"] > budget else ""
                    print(
                        f"{key:28}{v['p50_us']:9.2f}{v['p99_us']:9.2f}{v['max_us']:9.2f}{note}"
                        f"{v['timer_us']:8.2f}{v['p99_pct']:8.3f}%  {budget}%{mark}"
                    )
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
