#!/usr/bin/env python3
"""Privacy and hygiene scan for the public KicksMachine repository.

Fails (exit code 1) when a committed or staged file, or a text given on stdin,
contains any of the following:

* the reference library root path,
* an absolute drive path (``C:\\...``, ``D:/...``) or a user home path,
* a pack, folder or file name from the private library scan
  (``data/private/privacy_denylist.txt``, written by ``kicklab scan``),
* an audio file outside ``tests/fixtures/``,
* the em dash character (U+2014),
* AI attribution lines (co-author trailers naming an AI, "generated with" lines).

The library root is read from the ``KICKLAB_LIBRARY_ROOT`` environment
variable or from ``data/private/library_root.txt``. Both are private; in CI
neither exists and only the generic checks run.

Usage
-----
    python scripts/privacy_scan.py --all          # every tracked file
    python scripts/privacy_scan.py --staged       # staged files (pre-commit)
    python scripts/privacy_scan.py --files a b    # explicit files
    git log -1 --format=%B | python scripts/privacy_scan.py --stdin
"""

from __future__ import annotations

import argparse
import logging
import os
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

LOG = logging.getLogger("privacy_scan")

REPO_ROOT = Path(__file__).resolve().parent.parent
PRIVATE_DIR = REPO_ROOT / "data" / "private"
DENYLIST_FILE = PRIVATE_DIR / "privacy_denylist.txt"
LIBRARY_ROOT_FILE = PRIVATE_DIR / "library_root.txt"

AUDIO_EXTENSIONS = {".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".m4a", ".aac"}
FIXTURE_PREFIX = "tests/fixtures/"

# Files allowed to quote the forbidden patterns because they define the rules.
RULE_FILES = {
    "docs/BRIEF.md",
    "scripts/privacy_scan.py",
    "tests/scripts/test_privacy_scan.py",
    "tests/scripts/test_policy_hook.py",
    ".claude/hooks/policy.py",
    ".claude/agents/privacy-auditor.md",
}

EM_DASH = "\u2014"

# Absolute Windows drive paths ("C:\Users", "D:/Music") and POSIX home paths.
# A drive letter must be preceded by a non-word character to avoid matching
# things like "sha256:" or URLs.
DRIVE_PATH_RE = re.compile(r"(?<![A-Za-z0-9_])[A-Za-z]:[\\/](?![\\/])[^\s\"'`<>|]{2,}")
HOME_PATH_RE = re.compile(r"(?:/Users/|/home/)[A-Za-z0-9._-]+/")

# Paths that are legitimate inside committed files (documented install locations).
ALLOWED_PATH_PREFIXES = (
    "C:\\Program Files",
    "C:/Program Files",
    "C:\\ProgramData",
    "%CommonProgramFiles%",
)

ATTRIBUTION_RES = (
    re.compile(
        r"co-authored-by:.*(claude|anthropic|openai|copilot|gpt)", re.IGNORECASE
    ),
    re.compile(
        r"generated (with|by) \[?(claude|chatgpt|copilot|an? ai)", re.IGNORECASE
    ),
    re.compile(r"\U0001F916\s*generated", re.IGNORECASE),
)

BINARY_SNIFF_BYTES = 8192


@dataclass(frozen=True)
class Finding:
    """One privacy or hygiene violation."""

    location: str
    rule: str
    detail: str

    def __str__(self) -> str:
        return f"{self.location}: [{self.rule}] {self.detail}"


def _normalise(text: str) -> str:
    """Lower-case and unify path separators so path matches are robust."""
    return text.replace("\\", "/").lower()


def load_library_root() -> str | None:
    """Return the private library root, or ``None`` when not configured."""
    env = os.environ.get("KICKLAB_LIBRARY_ROOT", "").strip()
    if env:
        return env
    if LIBRARY_ROOT_FILE.is_file():
        value = LIBRARY_ROOT_FILE.read_text(encoding="utf-8").strip()
        return value or None
    return None


def load_denylist() -> list[str]:
    """Return normalised private names (packs, folders, files) to block."""
    if not DENYLIST_FILE.is_file():
        return []
    names = []
    for line in DENYLIST_FILE.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            names.append(_normalise(line))
    return names


def _is_allowed_path(match: str) -> bool:
    return any(match.lower().startswith(p.lower()) for p in ALLOWED_PATH_PREFIXES)


def scan_text(
    text: str,
    location: str,
    library_root: str | None,
    denylist: list[str],
    check_rules: bool = True,
) -> list[Finding]:
    """Scan one text blob and return every violation found."""
    findings: list[Finding] = []
    norm = _normalise(text)

    if library_root and _normalise(library_root) in norm:
        findings.append(
            Finding(location, "library-root", "contains the private library root")
        )

    for match in DRIVE_PATH_RE.finditer(text):
        if not _is_allowed_path(text[match.start() : match.start() + 64]):
            findings.append(
                Finding(
                    location,
                    "absolute-path",
                    f"absolute drive path {match.group(0)[:60]!r}",
                )
            )
            break
    home = HOME_PATH_RE.search(text)
    if home:
        findings.append(
            Finding(location, "home-path", f"user home path {home.group(0)!r}")
        )

    for name in denylist:
        if name in norm:
            # Do not echo the private name itself into CI logs.
            findings.append(
                Finding(
                    location,
                    "private-name",
                    "contains a name from the private library scan",
                )
            )
            break

    if check_rules:
        if EM_DASH in text:
            line_no = text[: text.index(EM_DASH)].count("\n") + 1
            findings.append(Finding(location, "em-dash", f"U+2014 at line {line_no}"))
        for regex in ATTRIBUTION_RES:
            hit = regex.search(text)
            if hit:
                findings.append(
                    Finding(
                        location, "attribution", f"AI attribution {hit.group(0)[:60]!r}"
                    )
                )
                break
    return findings


def _is_binary(data: bytes) -> bool:
    return b"\x00" in data[:BINARY_SNIFF_BYTES]


def scan_file(
    rel_path: str, data: bytes, library_root: str | None, denylist: list[str]
) -> list[Finding]:
    """Scan one file's bytes, identified by its repo-relative POSIX path."""
    findings: list[Finding] = []
    suffix = Path(rel_path).suffix.lower()
    if suffix in AUDIO_EXTENSIONS and not rel_path.startswith(FIXTURE_PREFIX):
        findings.append(
            Finding(
                rel_path,
                "audio-file",
                "audio files are only allowed under tests/fixtures/",
            )
        )
        return findings

    # File names themselves must not leak private names.
    findings.extend(
        f
        for f in scan_text(
            rel_path, rel_path, library_root, denylist, check_rules=False
        )
        if f.rule in {"library-root", "private-name"}
    )

    if _is_binary(data):
        # Binary resources: search the raw bytes for UTF-8 and UTF-16 encodings of private strings.
        lowered = data.lower()
        needles = list(denylist)
        if library_root:
            needles.append(_normalise(library_root))
        for needle in needles:
            for enc in ("utf-8", "utf-16-le"):
                if needle.encode(enc) in lowered:
                    findings.append(
                        Finding(
                            rel_path,
                            "private-name-binary",
                            "binary resource contains a private name",
                        )
                    )
                    return findings
        return findings

    text = data.decode("utf-8", errors="replace")
    check_rules = rel_path not in RULE_FILES
    findings.extend(
        scan_text(text, rel_path, library_root, denylist, check_rules=check_rules)
    )
    if rel_path in RULE_FILES:
        # Rule files may quote patterns but never the private data itself.
        findings = [
            f
            for f in findings
            if f.rule in {"library-root", "private-name", "audio-file"}
        ]
    return findings


def _git(*args: str) -> bytes:
    return subprocess.run(
        ["git", *args], cwd=REPO_ROOT, check=True, capture_output=True
    ).stdout


def tracked_files() -> list[str]:
    out = _git("ls-files", "-z")
    return [p for p in out.decode("utf-8").split("\0") if p]


def staged_files() -> list[str]:
    out = _git("diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z")
    return [p for p in out.decode("utf-8").split("\0") if p]


def staged_blob(rel_path: str) -> bytes:
    return _git("show", f":{rel_path}")


def run(files: list[str], from_index: bool) -> list[Finding]:
    library_root = load_library_root()
    denylist = load_denylist()
    findings: list[Finding] = []
    for rel in files:
        rel_posix = rel.replace("\\", "/")
        try:
            data = (
                staged_blob(rel_posix)
                if from_index
                else (REPO_ROOT / rel_posix).read_bytes()
            )
        except (OSError, subprocess.CalledProcessError) as exc:
            LOG.warning("cannot read %s: %s", rel_posix, exc)
            continue
        findings.extend(scan_file(rel_posix, data, library_root, denylist))
    return findings


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--all", action="store_true", help="scan every tracked file")
    group.add_argument(
        "--staged", action="store_true", help="scan staged file contents"
    )
    group.add_argument("--files", nargs="+", help="scan these files (repo-relative)")
    group.add_argument(
        "--stdin",
        action="store_true",
        help="scan text from stdin (commit or PR message)",
    )
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")

    if args.stdin:
        text = sys.stdin.buffer.read().decode("utf-8", errors="replace")
        findings = scan_text(text, "<stdin>", load_library_root(), load_denylist())
    elif args.all:
        findings = run(tracked_files(), from_index=False)
    elif args.staged:
        findings = run(staged_files(), from_index=True)
    else:
        findings = run(args.files, from_index=False)

    if findings:
        for finding in findings:
            LOG.error("%s", finding)
        LOG.error("privacy scan FAILED: %d finding(s)", len(findings))
        return 1
    LOG.info("privacy scan passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
