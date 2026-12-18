#!/usr/bin/env python3
"""Fail on the em dash character (U+2014) or an AI attribution line.

Exit code 1 when any checked text contains U+2014 or an AI attribution line (a co-author
trailer naming an AI, a "generated with" line); exit code 0 otherwise. The detection logic is
the one in ``scripts/privacy_scan.py`` (imported, not duplicated).

Usage
-----
    python scripts/check_emdash.py FILE [FILE ...]    # files (rule files that quote the patterns are skipped)
    python scripts/check_emdash.py --commits origin/main..HEAD   # every commit message in a range
    git log -1 --format=%B | python scripts/check_emdash.py --stdin
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import privacy_scan as ps

CHECKED_RULES = {"em-dash", "attribution"}


def check_text(text: str, location: str) -> list[ps.Finding]:
    """Em dash and attribution findings of one text, using the privacy scan rules."""
    findings = ps.scan_text(text, location, None, [], check_rules=True)
    return [f for f in findings if f.rule in CHECKED_RULES]


def check_file(path: Path) -> list[ps.Finding]:
    """Check one file. Files that define the rules (``ps.RULE_FILES``) may quote the patterns."""
    try:
        rel = path.resolve().relative_to(ps.REPO_ROOT).as_posix()
    except ValueError:
        rel = path.as_posix()
    if rel in ps.RULE_FILES:
        return []
    data = path.read_bytes()
    if ps._is_binary(data):
        return []
    return check_text(data.decode("utf-8", errors="replace"), rel)


def commit_messages(rev_range: str) -> list[tuple[str, str]]:
    """``(short sha, message)`` of every commit in a git revision range."""
    out = subprocess.run(
        ["git", "log", "--format=%h%x00%B%x01", rev_range],
        cwd=ps.REPO_ROOT,
        check=True,
        capture_output=True,
    ).stdout.decode("utf-8", errors="replace")
    pairs = []
    for chunk in out.split("\x01"):
        sha, _, body = chunk.strip("\n").partition("\x00")
        if sha:
            pairs.append((sha, body))
    return pairs


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("files", nargs="*", help="files to check")
    parser.add_argument(
        "--commits", metavar="RANGE", help="check commit messages in a git range"
    )
    parser.add_argument("--stdin", action="store_true", help="check text from stdin")
    args = parser.parse_args(argv)
    if not (args.files or args.commits or args.stdin):
        parser.error("give files, --commits RANGE or --stdin")

    findings: list[ps.Finding] = []
    for name in args.files:
        findings.extend(check_file(Path(name)))
    if args.commits:
        for sha, body in commit_messages(args.commits):
            findings.extend(check_text(body, f"commit {sha}"))
    if args.stdin:
        text = sys.stdin.buffer.read().decode("utf-8", errors="replace")
        findings.extend(check_text(text, "<stdin>"))

    for finding in findings:
        print(finding, file=sys.stderr)
    if findings:
        print(f"check_emdash FAILED: {len(findings)} finding(s)", file=sys.stderr)
        return 1
    print("check_emdash passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
