#!/usr/bin/env python3
"""Prove that ``ctest -I i,,N`` for i in 1..N runs every selected test exactly once (D-391).

Lists the tests with ``ctest -N`` (no test runs), once without ``-I`` and once per shard, and fails
when a shard is empty, a test is in two shards or a test is in none.

    python3 scripts/ctest_shards.py --test-dir build --shards 3 [--label fast]
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

_LINE = re.compile(r"^\s*Test\s+#(\d+):")


def parse_listing(text: str) -> list[int]:
    """Test numbers in the output of ``ctest -N``."""
    return [int(m.group(1)) for line in text.splitlines() if (m := _LINE.match(line))]


def partition_errors(full: list[int], shards: list[list[int]]) -> list[str]:
    errors = []
    if not full:
        errors.append("the full list is empty")
    seen: dict[int, int] = {}
    for i, shard in enumerate(shards, 1):
        if not shard:
            errors.append(f"shard {i} is empty")
        for test in shard:
            if test in seen:
                errors.append(f"test #{test} is in shards {seen[test]} and {i}")
            seen[test] = i
    missing = sorted(set(full) - set(seen))
    extra = sorted(set(seen) - set(full))
    if missing:
        errors.append(f"{len(missing)} tests are in no shard, first: {missing[:10]}")
    if extra:
        errors.append(
            f"{len(extra)} sharded tests are not in the full list: {extra[:10]}"
        )
    return errors


def ctest_command() -> str:
    """ctest on PATH, else the one the venv's cmake package installs next to this interpreter."""
    found = shutil.which("ctest")
    if found:
        return found
    beside = shutil.which("ctest", path=str(Path(sys.executable).parent))
    return beside or "ctest"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--test-dir", required=True)
    ap.add_argument("--shards", type=int, required=True)
    ap.add_argument("--label", default="")
    args = ap.parse_args(argv)

    # -FA: without it ctest adds the setup tests of required fixtures to every shard that needs one,
    # which is right when the shard runs but would count them twice here.
    base = [ctest_command(), "--test-dir", args.test_dir, "-N", "-FA", "."]
    if args.label:
        base += ["-L", args.label]

    def listing(extra: list[str]) -> list[int]:
        run = subprocess.run(
            base + extra, check=True, capture_output=True, text=True, errors="replace"
        )
        return parse_listing(run.stdout)

    full = listing([])
    shards = [listing(["-I", f"{i},,{args.shards}"]) for i in range(1, args.shards + 1)]
    errors = partition_errors(full, shards)
    print(f"tests: {len(full)}, shards: {[len(s) for s in shards]}")
    for e in errors:
        print(f"::error::{e}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
