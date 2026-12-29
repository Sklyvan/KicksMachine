#!/usr/bin/env python3
"""From nothing to the first audible block within 200 ms (P5-PRF-001, BRIEF 9b), in the real processor.

Runs ``km_plugin_probe --startup`` for every bundled and retired preset and a heavy state, at 48 and 192 kHz, in both
orders a host may use (state first, or prepareToPlay first). Each state has a process of its own, so its
first run is a cold start; the second in the same process is a warm one. Every run is judged, none is
repeated.

The note has to sound in the first block. The stored render is made in the background and must not be in
this path. The control renders it there on purpose (``--plant render``). At 192 kHz the quicker of the two
orders, constructor included, has to take less than 0.4 of the longest first block of the control, cold and
warm: a render in the path is in both orders, a stall of the machine is not. The probe itself fails when no
stored render arrives afterwards.

Not in the time: the system loading the binary, and the host.

Usage
-----
    python scripts/check_plugin_startup.py --probe build/.../km_plugin_probe --out DIR [--preset-dir plugin/presets] [--retired-dir tests/fixtures/retired]

Exit code 0 when everything holds; 1 with one line per violation otherwise.
"""

from __future__ import annotations

import argparse
import json
import math
import subprocess
import sys
from pathlib import Path

LIMIT_MS = 200.0
RENDER_SHARE = 0.4
RATES = (48000, 192000)
ORDERS = ("restore", "prepare")
HEAVY = "heavy"
INIT = "init"
PARTS = ("constructMs", "restoreMs", "prepareMs", "playMs")


def check(reports: list[dict], states: set[str]) -> list[str]:
    """``reports``: what the probe printed, each with "planted" added."""
    out: list[str] = []
    seen: set[tuple[str, int, str, bool]] = set()
    quickest: dict[tuple[str, bool], float] = {}
    control = 0.0
    for report in reports:
        rate, order, planted = report["sampleRate"], report["first"], report["planted"]
        for run in report["runs"]:
            name, cold = run["state"], run["cold"]
            where = (
                f"{name} at {rate:g} Hz, {order} first, {'cold' if cold else 'warm'}"
            )
            times = [float(run[key]) for key in (*PARTS, "totalMs")]
            if not all(math.isfinite(t) and t >= 0.0 for t in times):
                out.append(f"{where}: a time is not a time")
                continue
            total = times[-1]
            if abs(sum(times[:-1]) - total) > 0.01 * total + 0.01:
                out.append(f"{where}: the parts are not the whole")
            if planted:
                if rate == RATES[-1]:
                    control = max(control, run["playMs"])
                continue
            seen.add((name, int(rate), order, cold))
            if not total < LIMIT_MS:
                out.append(f"{where}: {total:.1f} ms, the limit is {LIMIT_MS:g}")
            if run["blocks"] != 1:
                out.append(f"{where}: silent for {run['blocks'] - 1} blocks")
            if rate == RATES[-1]:
                quickest[name, cold] = min(quickest.get((name, cold), math.inf), total)
    for name in sorted(states):
        for order in ORDERS:
            for rate in RATES:
                for cold in (True, False):
                    if (name, rate, order, cold) not in seen:
                        out.append(
                            f"{name} at {rate} Hz, {order} first: no {'cold' if cold else 'warm'} run"
                        )
    if control <= 0.0:
        out.append("no control")
    for (name, cold), total in sorted(quickest.items()):
        if control > 0.0 and not total < RENDER_SHARE * control:
            out.append(
                f"{name}, {'cold' if cold else 'warm'}: {total:.1f} ms at best, and a render in this path takes {control:.1f} ms"
            )
    return out


def probe(executable: Path, *arguments: str) -> str:
    return subprocess.run(
        [str(executable), *arguments],
        check=True,
        capture_output=True,
        text=True,
        timeout=120,
    ).stdout


def measure(executable: Path, files: list[Path]) -> list[dict]:
    reports = []
    for rate in RATES:
        for order in ORDERS:
            for file in files:
                for plant in ((), ("--plant", "render")):
                    text = probe(
                        executable,
                        "--startup",
                        str(rate),
                        order,
                        *plant,
                        *[str(file)] * 2,
                    )
                    reports.append({**json.loads(text), "planted": bool(plant)})
    return reports


def table(reports: list[dict]) -> str:
    lines = [
        f"{'worst of all states, ms':34}"
        + "".join(f"{p:>13}" for p in (*PARTS, "totalMs"))
    ]
    for rate in RATES:
        for planted in (False, True):
            for cold in (True, False):
                runs = [
                    run
                    for r in reports
                    if r["sampleRate"] == rate and r["planted"] == planted
                    for run in r["runs"]
                    if run["cold"] == cold
                ]
                label = f"{rate} Hz {'cold' if cold else 'warm'}{', render in path' if planted else ''}"
                lines.append(
                    f"{label:34}"
                    + "".join(
                        f"{max(r[p] for r in runs):13.2f}" for p in (*PARTS, "totalMs")
                    )
                )
    return "\n".join(lines)


def worst(reports: list[dict]) -> list[str]:
    """The worst whole time per rate, cold and warm, as CI prints it (scripts/print_readings.py)."""
    totals: dict[tuple[int, str], float] = {}
    for report in reports:
        if report["planted"]:
            continue
        for run in report["runs"]:
            key = (int(report["sampleRate"]), "cold" if run["cold"] else "warm")
            totals[key] = max(totals.get(key, 0.0), run["totalMs"])
    return [
        f"KM_READING plugin_startup_{kind}_{rate} {total:.1f} ms max {LIMIT_MS:g}"
        for (rate, kind), total in sorted(totals.items())
    ]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument(
        "--preset-dir",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "plugin" / "presets",
    )
    parser.add_argument(
        "--retired-dir",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "tests" / "fixtures" / "retired",
    )
    args = parser.parse_args(argv)
    folder = args.out.resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.glob("*.state"):
        old.unlink()
    folders = (args.preset_dir, args.retired_dir)
    states = {p.stem for d in folders for p in d.glob("*.json")} | {HEAVY, INIT}
    try:
        probe(args.probe, "--startup-states", str(folder))
        reports = measure(args.probe, sorted(folder.glob("*.state")))
        violations = check(reports, states)
        print(table(reports))
        print("\n".join(worst(reports)))
    except subprocess.CalledProcessError as error:
        violations = [f"the probe failed: {(error.stderr or '').strip()}"]
    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        subprocess.TimeoutExpired,
    ) as error:
        violations = [f"no usable report: {type(error).__name__}"]
    for violation in violations:
        print(violation)
    if violations:
        print(f"plugin startup check FAILED: {len(violations)} violation(s)")
        return 1
    print(f"plugin startup check passed ({len(states)} states)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
