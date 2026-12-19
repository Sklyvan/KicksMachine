#!/usr/bin/env python3
"""Fail when a commit flips a feature's ``passes`` without touching docs/PROGRESS.md (P0-DOC-005).

Usage
-----
    python scripts/check_progress_updated.py                      # origin/main..HEAD
    python scripts/check_progress_updated.py RANGE                # e.g. abc123..HEAD
    python scripts/check_progress_updated.py --repo DIR RANGE     # another repository

Each commit in the range is compared with its first parent. A commit is a "flip commit" when any
feature id has a different ``passes`` value (or a new id starts with ``passes: true``). Exit code 1
lists every flip commit that does not change docs/PROGRESS.md; 0 otherwise.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys

FEATURES = "feature_list.json"
PROGRESS = "docs/PROGRESS.md"
DEFAULT_RANGE = "origin/main..HEAD"


def _git(repo: str, *args: str) -> str:
    proc = subprocess.run(
        ["git", *args],
        check=False,
        cwd=repo,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )
    if proc.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)}: {proc.stderr.strip()}")
    return proc.stdout


def _passes(repo: str, rev: str) -> dict[str, bool]:
    proc = subprocess.run(
        ["git", "show", f"{rev}:{FEATURES}"],
        check=False,
        cwd=repo,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )
    if proc.returncode != 0:
        return {}
    try:
        return {
            f["id"]: bool(f.get("passes")) for f in json.loads(proc.stdout)["features"]
        }
    except (ValueError, KeyError, TypeError):
        return {}


def flipped(repo: str, commit: str) -> list[str]:
    """Feature ids whose ``passes`` differs from the first parent (new ids count when true)."""
    parents = _git(repo, "rev-list", "--parents", "-n", "1", commit).split()[1:]
    before = _passes(repo, parents[0]) if parents else {}
    after = _passes(repo, commit)
    return sorted(
        fid for fid, val in after.items() if before.get(fid, False) != val
    ) + sorted(fid for fid in before if fid not in after and before[fid])


def violations(repo: str, rev_range: str) -> list[tuple[str, list[str]]]:
    out = []
    for commit in _git(repo, "rev-list", "--reverse", rev_range).split():
        changed = _git(
            repo,
            "diff-tree",
            "--no-commit-id",
            "--name-only",
            "-r",
            "-m",
            "--first-parent",
            commit,
        ).split()
        if FEATURES not in changed or PROGRESS in changed:
            continue
        flips = flipped(repo, commit)
        if flips:
            out.append((commit, flips))
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("range", nargs="?", default=DEFAULT_RANGE)
    parser.add_argument("--repo", default=".")
    args = parser.parse_args(argv)
    try:
        bad = violations(args.repo, args.range)
    except RuntimeError as exc:
        sys.stderr.write(f"check_progress_updated: {exc}\n")
        return 1
    for commit, flips in bad:
        sys.stderr.write(
            f"{commit[:10]} flips passes ({', '.join(flips[:5])}"
            f"{'...' if len(flips) > 5 else ''}) without changing {PROGRESS}\n"
        )
    if bad:
        return 1
    sys.stdout.write(f"{PROGRESS} updated in every flip commit of {args.range}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
