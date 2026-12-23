#!/usr/bin/env python3
"""Print the measured readings of a ctest run to the job log.

ctest shows no output of a passing test, but its JUnit file holds it. This prints every output line
that starts with the marker ``KM_READING `` (leading spaces allowed, Catch2 indents its messages),
followed by the test name, and nothing else of the output. Catch2 wraps messages at 80 columns, so a
test should write a reading as one short line or straight to stdout.

It informs and never gates: a missing or unreadable file is reported and the exit code stays 0.

Usage
-----
    python scripts/print_readings.py build/ctest-results.xml ctest-results.xml

The first path that exists is read: where ctest puts the file depends on its version.
"""

from __future__ import annotations

import argparse
import io
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

MARKER = "KM_READING "


def readings(results: Path) -> list[str]:
    """The marked output lines of every test case, each with its test name."""
    found = []
    for case in ET.parse(results).getroot().iter("testcase"):
        for line in (case.findtext("system-out") or "").splitlines():
            if line.lstrip().startswith(MARKER):
                found.append(f"{line.strip()} [{case.get('name', '?')}]")
    return found


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Print KM_READING lines of a ctest run"
    )
    parser.add_argument("results", nargs="+", type=Path, help="JUnit file, candidates")
    args = parser.parse_args(argv)
    if isinstance(sys.stdout, io.TextIOWrapper):
        # A Windows runner's code page may lack a character of the output.
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    path = next((p for p in args.results if p.is_file()), None)
    if path is None:
        print("no ctest results at " + " or ".join(p.as_posix() for p in args.results))
        return 0
    try:
        lines = readings(path)
    except (ET.ParseError, OSError, ValueError) as exc:
        print(f"cannot read {path.as_posix()}: {exc}")
        return 0
    print("\n".join(lines) or f"no {MARKER.strip()} lines in {path.as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
