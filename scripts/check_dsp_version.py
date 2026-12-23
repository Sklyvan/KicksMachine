"""P1-ENG-011: a change of a protected golden value needs a higher KM_DSP_VERSION (docs/DSP_VERSION.md).

    python scripts/check_dsp_version.py --repo . --base origin/main

Compares the working tree (uncommitted edits count) with the merge base of REV and HEAD, so commits
that landed on the base branch after the fork do not count against this branch. Standard library
only: CI runs it with `python -I -S` before any requirement is installed.

Always checked:
  - the root CMakeLists.txt holds exactly one `set(KM_DSP_VERSION N)` outside comments;
  - N is not lower than at the base;
  - tests/golden/dsp_version.json, when present, records `dsp_version` equal to N (an integer);
    it cannot be removed once the base has it.
Only when N did not go up (D-368, D-370):
  - every golden file with render hashes, and tolerances.json, holds the same values as at the base
    (line endings and JSON formatting do not count; removing or renaming one counts);
  - the record holds the same values as at the base. It may only gain a platform tag in a render's
    `hashes`, or a `golden_files` entry for a golden file the base does not have.

Exit 0: pass. Exit 1: a violation; every message names the file and the procedure page. Exit 2: the
base cannot be read (unknown revision, no common history, not a git repository).
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

PROCEDURE = "docs/DSP_VERSION.md"
CMAKE = "CMakeLists.txt"
GOLDEN = "tests/golden"
RECORD_NAME = "dsp_version.json"
RECORD = f"{GOLDEN}/{RECORD_NAME}"
TOLERANCES_NAME = "tolerances.json"

_SET_RE = re.compile(r"set\(\s*KM_DSP_VERSION\s+([^)\s]*)\s*\)")


class BaseError(RuntimeError):
    """The base revision cannot be read."""


def _git(repo: Path, *args: str) -> bytes:
    proc = subprocess.run(
        ["git", "-C", str(repo), *args], check=False, capture_output=True
    )
    if proc.returncode != 0:
        detail = proc.stderr.decode("utf-8", "replace").strip().splitlines()
        raise BaseError(detail[-1] if detail else f"git {args[0]} failed")
    return proc.stdout


def _lf(data: bytes) -> bytes:
    return data.replace(b"\r\n", b"\n")


# ---------------------------------------------------------------- the two trees


class Tree:
    """The files the check reads, at the merge base or in the working tree."""

    def read(self, rel: str) -> bytes | None:
        raise NotImplementedError

    def golden_files(self) -> list[str]:
        """Every file under tests/golden, relative to it, with / separators."""
        raise NotImplementedError


class WorkTree(Tree):
    def __init__(self, repo: Path) -> None:
        self.repo = repo

    def read(self, rel: str) -> bytes | None:
        path = self.repo / rel
        return path.read_bytes() if path.is_file() else None

    def golden_files(self) -> list[str]:
        root = self.repo / GOLDEN
        if not root.is_dir():
            return []
        return sorted(
            p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()
        )


class GitTree(Tree):
    def __init__(self, repo: Path, rev: str) -> None:
        self.repo, self.rev = repo, rev
        listed = _git(repo, "ls-tree", "-r", "-z", "--name-only", rev, "--", GOLDEN)
        prefix = GOLDEN + "/"
        self._golden = sorted(
            name[len(prefix) :]
            for name in listed.decode("utf-8").split("\0")
            if name.startswith(prefix)
        )
        self._all = set(
            _git(repo, "ls-tree", "-r", "-z", "--name-only", rev)
            .decode("utf-8")
            .split("\0")
        )

    def read(self, rel: str) -> bytes | None:
        if rel not in self._all:
            return None
        return _git(self.repo, "cat-file", "blob", f"{self.rev}:{rel}")

    def golden_files(self) -> list[str]:
        return list(self._golden)


# ---------------------------------------------------------------- values


def cmake_version(text: bytes | None) -> tuple[int | None, str]:
    """The N of the one `set(KM_DSP_VERSION N)` outside comments, or None and the reason."""
    if text is None:
        return None, "is missing"
    found = []
    for line in _lf(text).decode("utf-8", "replace").split("\n"):
        found += _SET_RE.findall(line.split("#", 1)[0])
    if len(found) != 1:
        return None, f"must hold one set(KM_DSP_VERSION N) line, found {len(found)}"
    if not re.fullmatch(r"\d+", found[0]):
        return None, f"KM_DSP_VERSION must be a whole number, not {found[0]!r}"
    return int(found[0]), ""


_INVALID = object()


def parse_json(data: bytes) -> object:
    try:
        return json.loads(_lf(data).decode("utf-8"))
    except (UnicodeDecodeError, ValueError):
        return _INVALID


def has_hash_key(value: object) -> bool:
    """The rule of tests/unit/test_dsp_version.cpp: a "hash" or "hashes" key anywhere."""
    if isinstance(value, dict):
        return any(k in ("hash", "hashes") or has_hash_key(v) for k, v in value.items())
    if isinstance(value, list):
        return any(has_hash_key(v) for v in value)
    return False


def is_protected(name: str, data: bytes | None) -> bool:
    """A golden file whose values need a bump to change: render hashes or the tolerances."""
    if data is None or not name.endswith(".json") or name == RECORD_NAME:
        return False
    if Path(name).name == TOLERANCES_NAME:
        return True
    value = parse_json(data)
    return value is _INVALID or has_hash_key(value)  # one that does not parse counts


def same(a: object, b: object) -> bool:
    """JSON equality that tells true from 1 and 1 from 1.5 (Python's == does not)."""
    if type(a) is not type(b):
        return (
            isinstance(a, (int, float))
            and isinstance(b, (int, float))
            and not isinstance(a, bool)
            and not isinstance(b, bool)
            and a == b
        )
    if isinstance(a, dict):
        return a.keys() == b.keys() and all(same(a[k], b[k]) for k in a)
    if isinstance(a, list):
        return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    return a == b


def same_content(a: bytes, b: bytes) -> bool:
    va, vb = parse_json(a), parse_json(b)
    if va is _INVALID or vb is _INVALID:
        return _lf(a) == _lf(b)
    return same(va, vb)


def _where(path: tuple) -> str:
    out = ""
    for p in path:
        out += f"[{p}]" if isinstance(p, int) else (f".{p}" if out else str(p))
    return out or "the top level"


def record_changes(
    base: object, head: object, base_golden: set[str], path: tuple = ()
) -> list[str]:
    """What moved in the record, except the additions D-370 allows without a bump."""
    if isinstance(base, dict) and isinstance(head, dict):
        out = []
        for key in base:
            if key not in head:
                out.append(f"{_where(path + (key,))} was removed")
            else:
                out += record_changes(base[key], head[key], base_golden, path + (key,))
        for key in head:
            if key in base:
                continue
            new_tag = len(path) == 3 and path[0] == "renders" and path[2] == "hashes"
            new_file = path == ("golden_files",) and key not in base_golden
            if not (new_tag or new_file):
                out.append(f"{_where(path + (key,))} was added")
        return out
    if isinstance(base, list) and isinstance(head, list) and len(base) == len(head):
        out = []
        for i, (b, h) in enumerate(zip(base, head)):
            out += record_changes(b, h, base_golden, path + (i,))
        return out
    return [] if same(base, head) else [f"{_where(path)} changed"]


# ---------------------------------------------------------------- the check


def check(repo: Path, base_rev: str) -> list[str]:
    """Problems of the working tree of `repo` against the merge base of `base_rev` and HEAD."""
    merge_base = _git(repo, "merge-base", base_rev, "HEAD").decode().strip()
    if not merge_base:
        raise BaseError("no merge base")
    base, head = GitTree(repo, merge_base), WorkTree(repo)
    errors: list[str] = []

    def problem(file: str, what: str) -> None:
        errors.append(f"{file}: {what} (see {PROCEDURE})")

    head_version, why = cmake_version(head.read(CMAKE))
    if head_version is None:
        problem(CMAKE, why)
    base_version, _ = cmake_version(base.read(CMAKE))
    if (
        head_version is not None
        and base_version is not None
        and head_version < base_version
    ):
        problem(
            CMAKE, f"KM_DSP_VERSION went down from {base_version} to {head_version}"
        )

    base_record, head_record = base.read(RECORD), head.read(RECORD)
    head_value = None if head_record is None else parse_json(head_record)
    if head_record is None:
        if base_record is not None:
            problem(
                RECORD,
                "was removed; the record stays and is regenerated by the evaluator",
            )
    elif not isinstance(head_value, dict):
        problem(RECORD, "is not a JSON object")
    else:
        v = head_value.get("dsp_version")
        if type(v) is not int:
            problem(RECORD, f'"dsp_version" must be an integer, not {json.dumps(v)}')
        elif head_version is not None and v != head_version:
            problem(
                RECORD,
                f"records dsp_version {v} but {CMAKE} sets KM_DSP_VERSION {head_version}; "
                "regenerate the record",
            )

    bumped = (
        head_version is not None
        and base_version is not None
        and head_version > base_version
    )
    if bumped or base_version is None:
        return errors

    # No bump: every protected value stays as it is at the base.
    base_names = base.golden_files()
    head_names = set(head.golden_files())
    for name in base_names:
        old = base.read(f"{GOLDEN}/{name}")
        new = head.read(f"{GOLDEN}/{name}") if name in head_names else None
        if not (is_protected(name, old) or is_protected(name, new)):
            continue
        rel = f"{GOLDEN}/{name}"
        if new is None:
            problem(
                rel, f"was removed or renamed without a KM_DSP_VERSION bump in {CMAKE}"
            )
        elif not same_content(old, new):
            problem(rel, f"changed without a KM_DSP_VERSION bump in {CMAKE}")

    if base_record is not None and isinstance(head_value, dict):
        old = parse_json(base_record)
        if old is _INVALID:
            if _lf(base_record) != _lf(head_record):
                problem(RECORD, f"changed without a KM_DSP_VERSION bump in {CMAKE}")
        else:
            for change in record_changes(old, head_value, set(base_names)):
                problem(
                    RECORD,
                    f"{change} without a KM_DSP_VERSION bump in {CMAKE}; only a new platform "
                    "tag or an entry for a new golden file may be added",
                )
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--repo", type=Path, default=Path(__file__).resolve().parents[1]
    )
    parser.add_argument(
        "--base", required=True, help="the branch or revision the change merges into"
    )
    args = parser.parse_args(argv)
    try:
        errors = check(args.repo.resolve(), args.base)
    except (BaseError, OSError) as exc:
        print(
            f"check_dsp_version: cannot read the base {args.base!r}: {exc}",
            file=sys.stderr,
        )
        return 2
    if errors:
        print(f"check_dsp_version: FAIL against {args.base}", file=sys.stderr)
        for e in errors:
            print(f"  {e}", file=sys.stderr)
        return 1
    print(f"check_dsp_version: ok against {args.base}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
