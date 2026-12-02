#!/usr/bin/env python3
"""Cachegrind instruction-count gate: fail when instructions grow more than the allowed ratio.

Without a committed baseline the script records the count, prints it and passes, so the first
run on main can be committed as ``bench/instructions_baseline.json``.
"""

from __future__ import annotations

import argparse
import json
import logging
import re
import subprocess
import sys
import tempfile
from pathlib import Path

LOG = logging.getLogger("cachegrind_gate")


def count_instructions(exe: str) -> int:
    """Run ``exe`` under Cachegrind and return the total instruction count (Ir)."""
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "cg.out"
        proc = subprocess.run(
            [
                "valgrind",
                "--tool=cachegrind",
                "--cache-sim=no",
                f"--cachegrind-out-file={out}",
                exe,
            ],
            capture_output=True,
            text=True,
            check=True,
        )
        match = re.search(r"I\s+refs:\s+([\d,]+)", proc.stderr)
        if not match:
            raise RuntimeError("could not parse Cachegrind output")
        return int(match.group(1).replace(",", ""))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--baseline", required=True)
    parser.add_argument("--max-regression", type=float, default=0.10)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(message)s")

    current = count_instructions(args.exe)
    LOG.info("instructions: %d", current)
    baseline_path = Path(args.baseline)
    if not baseline_path.is_file():
        LOG.warning(
            'no baseline at %s; record this value: {"instructions": %d}',
            baseline_path,
            current,
        )
        return 0
    baseline = int(
        json.loads(baseline_path.read_text(encoding="utf-8"))["instructions"]
    )
    ratio = current / baseline - 1.0
    LOG.info("baseline: %d, change: %+.2f%%", baseline, 100.0 * ratio)
    if ratio > args.max_regression:
        LOG.error(
            "instruction count regression above %.0f%%", 100.0 * args.max_regression
        )
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
