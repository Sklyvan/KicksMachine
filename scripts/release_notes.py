#!/usr/bin/env python3
"""Generate release notes from conventional commits since the previous tag.

Usage: ``python scripts/release_notes.py v0.1.0 > notes.md``
"""

from __future__ import annotations

import re
import subprocess
import sys

SECTIONS = [
    ("feat", "Features"),
    ("fix", "Fixes"),
    ("perf", "Performance"),
    ("refactor", "Refactoring"),
    ("docs", "Documentation"),
    ("test", "Tests"),
    ("build", "Build"),
    ("ci", "CI"),
    ("chore", "Chores"),
]
CC_RE = re.compile(
    r"^(?P<type>[a-z]+)(\((?P<scope>[^)]+)\))?(?P<bang>!)?: (?P<subject>.+)$"
)


def git(*args: str) -> str:
    return subprocess.run(
        ["git", *args], check=True, capture_output=True, text=True
    ).stdout.strip()


def previous_tag(tag: str) -> str | None:
    try:
        return git("describe", "--tags", "--abbrev=0", f"{tag}^")
    except subprocess.CalledProcessError:
        return None


def main() -> int:
    tag = sys.argv[1]
    prev = previous_tag(tag)
    rng = f"{prev}..{tag}" if prev else tag
    subjects = git("log", "--no-merges", "--format=%s", rng).splitlines()
    grouped: dict[str, list[str]] = {key: [] for key, _ in SECTIONS}
    breaking: list[str] = []
    for subject in subjects:
        m = CC_RE.match(subject)
        if not m or m["type"] not in grouped:
            continue
        line = f"- {m['scope'] + ': ' if m['scope'] else ''}{m['subject']}"
        grouped[m["type"]].append(line)
        if m["bang"]:
            breaking.append(line)
    out = [f"# KicksMachine {tag}", ""]
    out += ["No samples are included. All sounds are synthesized.", ""]
    if breaking:
        out += ["## Breaking changes", *breaking, ""]
    for key, title in SECTIONS:
        if grouped[key]:
            out += [f"## {title}", *grouped[key], ""]
    out += ["Checksums: see SHA256SUMS.txt.", ""]
    sys.stdout.write("\n".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
