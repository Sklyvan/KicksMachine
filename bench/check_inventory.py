#!/usr/bin/env python3
"""Checks that every DSP block has a benchmark and a time per sample (P3-PRF-001, D-513).

    python bench/check_inventory.py [--dsp-dir DIR] [--bench FILE]   the sources
    python bench/check_inventory.py --json FILE                      a Google Benchmark JSON

A block is a header in plugin/Source/dsp that declares a function process or process<Suffix>.
Exit 0: pass, 1: a finding, 2: usage or unreadable input.
"""

from __future__ import annotations

import argparse
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Header to benchmarks. Each one sets SetItemsProcessed (items are samples) and has no time gate.
BENCHMARKS: dict[str, tuple[str, ...]] = {
    "AllpassDisperser.h": ("BM_AllpassDisperser",),
    "AutomationLane.h": ("BM_AutomationLane",),
    "BandLimit.h": ("BM_BandLimit",),
    "BusBandLimit.h": ("BM_BusBandLimitBlock",),
    "CombFilter.h": ("BM_CombFilter",),
    "DcBlocker.h": ("BM_DcBlockerTail",),
    "DistortedReverb.h": ("BM_DistortedReverb",),
    "DrawnCurve.h": ("BM_DrawnCurveStage",),
    "Envelope.h": ("BM_EnvelopeCurved",),
    "FdnReverb.h": ("BM_FdnReverb",),
    "FormantShifter.h": ("BM_FormantShifterBlock",),
    "GatedReverb.h": ("BM_GatedReverb",),
    "LiveFormant.h": ("BM_LiveFormant",),
    "Loudness.h": ("BM_LoudnessNormaliserMeasure",),
    "MovingBell.h": ("BM_BellLanes",),
    "NonlinearStage.h": ("BM_NonlinearStageTanh",),
    "Oscillator.h": ("BM_OscillatorSaw",),
    "Oversampler.h": ("BM_OversamplerRoundTrip",),
    "ParametricEq.h": ("BM_ParametricEq",),
    "Phaser.h": ("BM_Phaser",),
    "PlateReverb.h": ("BM_PlateReverb",),
    "Repitch.h": ("BM_RepitcherBlock",),
    "Reprocess.h": ("BM_ReprocessPasses",),
    "ResonatorBank.h": ("BM_ResonatorBank",),
    "Reverb.h": ("BM_ReverbTypeSwitch",),
    "RingModulator.h": ("BM_RingModulator",),
    "Shapers.h": ("BM_AdaaTanhBlock",),
    "StaticEq.h": ("BM_StaticEq",),
    "StereoWidth.h": ("BM_StereoWidth",),
    "TruePeak.h": ("BM_TruePeakLimiter", "BM_TruePeakMeter"),
    "Waveshapers.h": ("BM_P3Shaper",),
    "WavetableOscillator.h": ("BM_WavetableOsc",),
    "ZeroPhaseSubsonic.h": ("BM_ZeroPhaseSubsonic2s",),
}

# Header to the reason it needs no benchmark of its own.
EXEMPT: dict[str, str] = {
    "FdnKernels.h": "SIMD dispatch of the FDN loop, called only by FdnCore: BM_FdnReverb times each path",
    "FeedbackShaper.h": "per-sample expression inlined in the FDN loop kernel: BM_DistortedReverb times it",
    "PreDelay.h": "input delay that runs only inside the reverbs, in every block: BM_FdnReverb, "
    "BM_PlateReverb and BM_DistortedReverb include it",
    "SimdKernels.h": "SIMD dispatch called only by AllpassDisperser and ResonatorBank: "
    "BM_AllpassDisperser and BM_ResonatorBank time each path",
}

EXCLUDED_IN_CI = "BM_WorstCaseKick2s"  # bench.yml leaves it out of bench-micro.json

# Comments and literals; numbers are matched only so that 48'000 does not open a literal.
TOKEN = re.compile(
    r"//(?:\\\n|[^\n])*|/\*.*?\*/"
    r'|\b(?:u8|[uUL])?R"([^(\s]*)\(.*?\)\1"'
    r'|"(?:\\.|[^"\\\n])*"'
    r"|\b\d[\w.']*"
    r"|'(?:\\.|[^'\\\n])+'",
    re.DOTALL,
)
# A type in front of the name makes it a declaration; ".", "->", "::" or a keyword makes it a call.
DECLARATION = re.compile(
    r"(?:(\w+)|(?<!-)>|[&*]|\b(?:decltype|__attribute__)\((?:[^()]|\([^()]*\))*\))\s*\bprocess\w*\s*\("
)
DISABLED = re.compile(
    r"^[ \t]*#[ \t]*if[ \t]+0\b.*?^[ \t]*#[ \t]*(?:else|elif|endif)\b",
    re.DOTALL | re.MULTILINE,
)
NOT_A_TYPE = set(
    "return else do case throw new template co_return co_await co_yield".split()
)


def code_only(path: Path) -> str:
    """The source without comments, literals and #if 0 blocks."""
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError as error:
        raise ValueError(f"{path.name}: not UTF-8") from error
    text = TOKEN.sub(lambda m: m[0] if m[0][0].isdigit() else " ", text)
    return DISABLED.sub(" ", text)


def declares_process(code: str) -> bool:
    return any(m[1] not in NOT_A_TYPE for m in DECLARATION.finditer(code))


def body_of(name: str, code: str) -> str | None:
    """The body of benchmark `name`, None when it is not defined."""
    start = re.search(rf"\bvoid\s+{name}\s*\([^()]*\)\s*\{{", code)
    if not start:
        return None
    depth = 1
    for brace in re.compile(r"[{}]").finditer(code, start.end()):
        depth += 1 if brace[0] == "{" else -1
        if depth == 0:
            return code[start.end() : brace.start()]
    return code[start.end() :]


def benchmark_problem(name: str, code: str) -> str | None:
    if name == EXCLUDED_IN_CI:
        return "is not in the micro run of CI"
    body = body_of(name, code)
    if body is None:
        return "is not defined"
    registrations = re.findall(
        rf"\bBENCHMARK(?:_TEMPLATE)?\s*\(\s*{name}\b([^;]*);", code
    )
    if not registrations:
        return "is not registered"
    if all(re.search(r"->\s*Name\s*\(", r) for r in registrations):
        return "is registered only under another name"
    if not re.search(r"\bSetItemsProcessed\s*\(", body):
        return "does not call SetItemsProcessed"
    if "overBudget" in body:
        return "has a time gate of its own"
    return None


def check_sources(dsp: Path, bench: Path) -> list[str]:
    code = code_only(bench)
    headers = {
        p.name: declares_process(code_only(p))
        for p in dsp.iterdir()
        if p.suffix == ".h"
    }
    findings = []
    for header in sorted({*headers, *BENCHMARKS, *EXEMPT}):
        if header not in headers:
            findings.append(f"{header}: has an entry but no such header exists")
        elif header in EXEMPT:
            if not EXEMPT[header].strip():
                findings.append(f"{header}: exempt without a reason")
        elif BENCHMARKS.get(header):
            problems = (
                (name, benchmark_problem(name, code)) for name in BENCHMARKS[header]
            )
            findings += [
                f"{header}: {name} {problem}" for name, problem in problems if problem
            ]
        elif headers[header] or header in BENCHMARKS:
            findings.append(
                f"{header}: declares process() but has no benchmark and no exemption"
            )
    return findings


def ns_per_sample(run: dict) -> float | None:
    rate = run.get("items_per_second")
    if (
        isinstance(rate, bool)
        or not isinstance(rate, (int, float))
        or not 0 < rate < math.inf
    ):
        return None
    ns = 1e9 / rate
    return ns if 0 < ns < math.inf else None


def read_runs(path: Path) -> list[dict]:
    """The runs of a Google Benchmark JSON; ValueError when it is not one."""
    try:
        # Integers as floats: one too large for a float becomes inf, not an OverflowError later.
        document = json.loads(path.read_bytes(), parse_int=float)
    except (ValueError, RecursionError) as error:
        raise ValueError(f"{path.name}: not JSON") from error
    runs = document.get("benchmarks") if isinstance(document, dict) else None
    if not isinstance(runs, list) or not all(
        isinstance(r, dict) and isinstance(r.get("name"), str) for r in runs
    ):
        raise ValueError(f"{path.name}: no list of benchmarks")
    return runs


def check_json(path: Path) -> list[str]:
    """Prints the time per sample of every run of every block, returns the findings."""
    # Base name to run name to (rank, ns).
    times: dict[str, dict[str, tuple[int, float]]] = {}
    errored: dict[str, list[str]] = {}
    for run in read_runs(path):
        # One figure per run name: the median, else the mean, else a single run; never a spread.
        kind = (
            run.get("aggregate_name")
            if run.get("run_type") == "aggregate"
            else "single"
        )
        name = (
            str(run.get("run_name", run["name"]))
            .encode("ascii", "backslashreplace")
            .decode()
        )
        base = re.match(r"\w+", name)
        if kind not in ("single", "mean", "median") or not base:
            continue
        ns = ns_per_sample(run)
        if run.get("error_occurred"):
            errored.setdefault(base[0], []).append(name)
        elif ns is not None:
            figure = (("single", "mean", "median").index(kind), ns)
            figures = times.setdefault(base[0], {})
            figures[name] = max(figures.get(name, figure), figure, key=lambda f: f[0])
    findings = []
    for header, names in sorted(BENCHMARKS.items()):
        for name in names:
            for run_name, (_, ns) in times.get(name, {}).items():
                print(f"{header} {run_name} ns_per_sample={ns:.12g}")
            for run_name in dict.fromkeys(errored.get(name, [])):
                print(f"{header} {run_name} errored, not counted")
            if name not in times:
                findings.append(
                    f"{header}: {name} has no clean run with items_per_second"
                )
    return findings


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--dsp-dir", type=Path, default=ROOT / "plugin" / "Source" / "dsp"
    )
    parser.add_argument("--bench", type=Path, default=ROOT / "bench" / "bench_dsp.cpp")
    parser.add_argument(
        "--json", type=Path, help="check this Google Benchmark JSON, not the sources"
    )
    args = parser.parse_args(argv)
    try:
        findings = (
            check_json(args.json)
            if args.json
            else check_sources(args.dsp_dir, args.bench)
        )
    except (OSError, ValueError) as error:
        # An OSError message holds the full path: print the file name only.
        what = (
            f"{Path(error.filename or '').name}: {error.strerror}"
            if isinstance(error, OSError)
            else error
        )
        print(f"check_inventory: cannot read {what}")
        return 2
    for finding in findings:
        print(f"FAIL {finding}")
    print(
        f"{len(BENCHMARKS)} headers mapped, {len(EXEMPT)} exempt, {len(findings)} finding(s)"
    )
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
