"""P5-PAR-005 row 2: sets saved with a released build keep loading only while these files stay as they are.

    python scripts/check_frozen_files.py --repo . --base HEAD^1
    ctest --test-dir build -N > tests.txt && python scripts/check_frozen_files.py --test-list tests.txt

``--base`` compares the working tree with the merge base of REV and HEAD. A frozen file (FROZEN below)
that the base has must be there with the same bytes: a change, a removal and a rename all count, and there
is no version number that allows one. New files pass: a new schema or state format adds its own.

``--test-list`` reads the output of ``ctest -N`` of a build with the plugin and wants every test in
FREEZE_TESTS in it, enabled. Without them the files would lie there unread.

Standard library only: CI runs it with ``python -I -S``. Exit 0: pass. Exit 1: a violation. Exit 2: the
base or the list cannot be read.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

GOLDEN = "tests/golden"
FROZEN = re.compile(
    rf"{GOLDEN}/(?:param_schema_v[^/]*\.json|host_params_v[^/]*\.json|state/.+)"
)
FREEZE_TESTS = (
    # tests/unit/test_param_schema_freeze.cpp
    "schema version tag matches the frozen snapshot",
    "current registry is compatible with the frozen ID snapshot",
    "renumbering a parameter fails the freeze check",
    "removing a parameter fails the freeze check",
    "re-keying or retyping a parameter fails the freeze check",
    "current registry passes every frozen snapshot and the v1 attribute pin",
    "the freeze pins scale, since and the step of automatable parameters",
    "a duplicate ID is rejected",
    "adding a parameter appends a new ID only",
    # The frozen states and the host's list of parameters
    "the state captured at schema v2 keeps loading",
    "every committed state fixture loads",
    "a state saved now gives the same host values in the next schema",
    "plugin_probe",
)
_LISTED = re.compile(r"^\s*Test\s+#\d+: (.*?)\s*$")


class ReadError(RuntimeError):
    """The base revision or the test list cannot be read."""


def _git(repo: Path, *args: str) -> bytes:
    proc = subprocess.run(
        ["git", "-C", str(repo), *args], check=False, capture_output=True
    )
    if proc.returncode != 0:
        detail = proc.stderr.decode("utf-8", "replace").strip().splitlines()
        raise ReadError(detail[-1] if detail else f"git {args[0]} failed")
    return proc.stdout


def check_files(repo: Path, base: str) -> list[str]:
    merge_base = _git(repo, "merge-base", base, "HEAD").decode().strip()
    listed = _git(repo, "ls-tree", "-r", "-z", "--name-only", merge_base, "--", GOLDEN)
    out = []
    for name in filter(FROZEN.fullmatch, listed.decode("utf-8").split("\0")):
        path = repo / name
        parts = [repo / name, *(repo / p for p in Path(name).parents)][:-1]
        # A linked folder would take the files out of the next comparison.
        if any(p.is_symlink() for p in parts) or not path.is_file():
            out.append(f"{name}: a frozen file was removed, renamed or replaced")
        elif path.read_bytes() != _git(
            repo, "cat-file", "blob", f"{merge_base}:{name}"
        ):
            out.append(f"{name}: a frozen file was changed")
    return out


def check_tests(listing: str) -> list[str]:
    # "ctest -N" writes " (Disabled)" behind the name of a test that would not run.
    found = {m[1] for m in map(_LISTED.match, listing.splitlines()) if m}
    if not found:
        raise ReadError("the test list names no test")
    return [
        f"{name!r}: not among the tests that run"
        for name in FREEZE_TESTS
        if name not in found
    ]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--repo", type=Path, default=Path("."))
    parser.add_argument("--base", help="revision to compare the frozen files with")
    parser.add_argument("--test-list", type=Path, help='output of "ctest -N"')
    args = parser.parse_args(argv)
    if args.base is None and args.test_list is None:
        parser.error("give --base, --test-list or both")
    problems: list[str] = []
    try:
        if args.base is not None:
            problems += check_files(args.repo, args.base)
        if args.test_list is not None:
            problems += check_tests(args.test_list.read_text("utf-8", "replace"))
    except (ReadError, OSError) as error:
        print(f"check_frozen_files: {error}")
        return 2
    for problem in problems:
        print(problem)
    if problems:
        print("Old sessions depend on these. Add a file or a test for a new version.")
        return 1
    print("frozen files check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
