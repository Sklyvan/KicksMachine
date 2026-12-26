#!/usr/bin/env python3
"""Fail when a ctest run did not run every test of its build (D-611).

    ctest --test-dir build -N > tests.txt
    python scripts/check_ctest_complete.py --test-list tests.txt --results build/ctest-results.xml

Compares the names that ``ctest -N`` lists with those in the JUnit file of the run, in both directions
and with their number, because a name can be registered twice. A test that never started stands in the
JUnit file too (no executable, a failed fixture, disabled), so its status counts as well. A test that
started and skipped itself has run.

Of several --results the first that exists is read: where ctest puts the file depends on its version.
Exit 0: complete. Exit 1: not complete. Exit 2: a file is missing or cannot be read.
"""

from __future__ import annotations

import argparse
import re
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path

_LISTED = re.compile(r"^\s*Test\s+#\d+: (.*?)( \(Disabled\))?\s*$")
_TOTAL = re.compile(r"^Total Tests: (\d+)\s*$", re.MULTILINE)
# What ctest writes for a test that started and then asked to be skipped.
_SKIPPED_ITSELF = ("SKIP_RETURN_CODE", "SKIP_REGULAR_EXPRESSION")


class ReadError(Exception):
    pass


def listed(text: str) -> Counter[str]:
    names = Counter(m[1] for line in text.splitlines() if (m := _LISTED.match(line)))
    total = _TOTAL.search(text)
    if total is None or int(total[1]) == 0:
        raise ReadError("the list has no tests")
    if int(total[1]) != names.total():
        raise ReadError(f"the list says {total[1]} tests and names {names.total()}")
    return names


def results(root: ET.Element) -> tuple[Counter[str], list[str]]:
    """Every test of the run, and those that did not start."""
    names: Counter[str] = Counter()
    idle = []
    for case in root.iter("testcase"):
        name = case.get("name", "?").rstrip()
        names[name] += 1
        if case.get("status") in ("run", "fail"):
            continue
        skipped = case.find("skipped")
        reason = "" if skipped is None else skipped.get("message", "")
        if not reason.startswith(_SKIPPED_ITSELF):
            idle.append(f"did not start: {name} ({reason or case.get('status')})")
    return names, idle


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Did ctest run every test?")
    parser.add_argument("--test-list", type=Path, required=True, help="ctest -N output")
    parser.add_argument("--results", nargs="+", type=Path, required=True, help="JUnit")
    args = parser.parse_args(argv)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        path = next((p for p in args.results if p.is_file()), None)
        if path is None:
            raise ReadError("no JUnit file at " + " or ".join(map(str, args.results)))
        want = listed(args.test_list.read_text("utf-8", "replace"))
        ran, problems = results(ET.parse(path).getroot())
    except (ReadError, ET.ParseError, OSError, ValueError) as error:
        print(f"check_ctest_complete: {error}")
        return 2
    problems += [f"not in the results: {name}" for name in (want - ran).elements()]
    problems += [f"not in the list: {name}" for name in (ran - want).elements()]
    for problem in problems:
        print(f"::error::{problem}")
    print(f"tests listed: {want.total()}, in the results: {ran.total()}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
