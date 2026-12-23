#!/usr/bin/env python3
"""Privacy and hygiene scan for the public KicksMachine repository.

Fails (exit code 1) when a committed or staged file, or a text given on stdin,
contains any of the following:

* the reference library root path,
* an absolute drive path (``C:\\...``, ``D:/...``) or a user home path, in text files and as
  UTF-8 or UTF-16LE strings inside binary files,
* a pack, folder or file name from the private library scan
  (``data/private/privacy_denylist.txt``, written by ``kicklab scan``),
* a full relative path from the private id map (``data/private/id_map.parquet``,
  written by ``kicklab scan``; only paths with at least one folder and 12 or more
  characters, so synthetic test names do not trigger it),
* an audio file outside ``tests/fixtures/``,
* the em dash character (U+2014),
* AI attribution lines (co-author trailers naming an AI, "generated with" lines).

The library root is read from the ``KICKLAB_LIBRARY_ROOT`` environment
variable or from ``data/private/library_root.txt``. Both are private; in CI
neither exists and only the generic checks run.

The id map check fails closed: when ``id_map.parquet`` exists but cannot be read
(for example ``pyarrow`` is not installed) the scan exits with code 1 and says so,
instead of silently passing with weaker checks. When the file does not exist
(CI, fresh clones) the check is skipped. Binary files are not searched for id map
paths (the denylist and library root checks still cover them).

Output is safe for public CI logs (D-401): a finding never quotes the matched text, and a file path
that itself holds private data is printed as ``<redacted path ...>``, a hash salted per run so a
short private name cannot be guessed from it.

Denylist names match anywhere, also percent-encoded. Only short names without a digit must stand as
whole words (D-402).

Usage
-----
    python scripts/privacy_scan.py --all          # tracked and new (not ignored) files
    python scripts/privacy_scan.py --staged       # staged files (pre-commit)
    python scripts/privacy_scan.py --files a b    # explicit files
    git log -1 --format=%B | python scripts/privacy_scan.py --stdin
    python scripts/privacy_scan.py --pr-text < pr.txt   # pull request title and body

``--pr-text`` is ``--stdin`` minus one exact footer at the very end of the text (D-456).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import logging
import os
import re
import secrets
import struct
import subprocess
import sys
import unicodedata
import zlib
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import unquote

LOG = logging.getLogger("privacy_scan")

REPO_ROOT = Path(__file__).resolve().parent.parent
PRIVATE_DIR = REPO_ROOT / "data" / "private"
DENYLIST_FILE = PRIVATE_DIR / "privacy_denylist.txt"
LIBRARY_ROOT_FILE = PRIVATE_DIR / "library_root.txt"
IDMAP_FILE = PRIVATE_DIR / "id_map.parquet"

# Id map paths shorter than this (normalised) are too generic to be a safe needle.
IDMAP_MIN_LEN = 12
# Paths are looked up by their first IDMAP_PREFIX characters, then compared in full.
IDMAP_PREFIX = 10
# Denylist names shorter than this and without a digit only match as whole words.
SHORT_NAME_LEN = 6
# Binary files are probed for denylist names by this many first characters.
NAME_PREFIX = 4
# Redacted path labels only need to be stable within one run.
_PATH_SALT = secrets.token_bytes(16)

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

# The footer the pull request tool appends to every description (D-456): a blank line, a rule and
# this exact line, at the very end of the text. Only ``--pr-text`` ignores it, and only once.
PR_FOOTER_RE = re.compile(
    r"\r?\n\r?\n---\r?\n"
    + re.escape("_Generated by [Claude Code](https://claude.ai/code)_")
    + r"[ \t\r\n]*\Z"
)

BINARY_SNIFF_BYTES = 8192

# Paths inside binary blobs (D-395). Compressed data holds random short matches, so more is asked
# of a match than in text: a first folder of 4 or more name characters (or two words), or any folder
# of 2 or more characters closed by a separator. The pattern starts with a literal, which keeps the
# search fast on large files.
_UTF8_MULTIBYTE = (
    rb"[\xc2-\xdf][\x80-\xbf]|[\xe0-\xef][\x80-\xbf]{2}|[\xf0-\xf4][\x80-\xbf]{3}"
)
_WORD_UNIT = rb"(?:[A-Za-z0-9_.$~-]|" + _UTF8_MULTIBYTE + rb")"
_NAME_UNIT = rb"(?:[A-Za-z0-9 _.$~()\[\]&'+,;=@#!{}%^-]|" + _UTF8_MULTIBYTE + rb")"
# Folders are often prefixed to sort first ("!Kicks", "[A] Kicks", "# Kicks").
_LEAD_CHARS = rb"[!(\[#@&]"
_LEAD = _LEAD_CHARS + rb"{0,2}"
BINARY_DRIVE_RE = re.compile(
    rb":[\\/](?![\\/])(?:"
    + (_LEAD + _WORD_UNIT + rb"{4,}|")
    + (_LEAD + _WORD_UNIT + rb"{2,} " + _WORD_UNIT + rb"{2,}|")
    + (rb"(?:" + _LEAD_CHARS + rb"|" + _WORD_UNIT + rb")" + _NAME_UNIT + rb"+[\\/])")
    + (rb"(?:" + _NAME_UNIT + rb"|[\\/])*")
)
BINARY_HOME_RE = re.compile(HOME_PATH_RE.pattern.encode("ascii"))
# Runs of UTF-16LE code units below U+0100: enough for any drive letter or home folder prefix.
UTF16_RUN_RE = re.compile(rb"(?:[\x20-\x7e\xa0-\xff]\x00){4,}")


@dataclass(frozen=True)
class Finding:
    """One privacy or hygiene violation."""

    location: str
    rule: str
    detail: str

    def __str__(self) -> str:
        return f"{self.location}: [{self.rule}] {self.detail}"


def _normalise(text: str) -> str:
    """Fold case, compose Unicode and unify path separators so matches are robust."""
    return unicodedata.normalize("NFC", text.replace("\\", "/").casefold())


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


class IdMapUnavailableError(RuntimeError):
    """``id_map.parquet`` exists but cannot be read, so the scan cannot be trusted."""


class SubstringIndex:
    """Set of normalised strings with a fast "does this text contain any of them" test.

    Looking up tens of thousands of strings one by one in every file would be quadratic, so they are
    bucketed by their first ``width`` characters and the text is probed once per position. Many
    names start alike, so a bucket holds one set per length instead of a list to walk.
    """

    def __init__(self, needles: Iterable[str], width: int) -> None:
        # Needles shorter than ``width`` are grouped by their own length.
        self._groups: dict[int, dict[str, dict[int, set[str]]]] = {}
        for needle in needles:
            if needle:
                key = needle[:width]
                buckets = self._groups.setdefault(len(key), {})
                lengths = buckets.setdefault(key, {})
                lengths.setdefault(len(needle), set()).add(needle)

    def __len__(self) -> int:
        return sum(
            len(names)
            for buckets in self._groups.values()
            for lengths in buckets.values()
            for names in lengths.values()
        )

    def occurs_in(self, norm_text: str) -> bool:
        """Return True if any indexed string occurs in already-normalised text."""
        for size, buckets in self._groups.items():
            lookup = buckets.get
            for i in range(len(norm_text) - size + 1):
                lengths = lookup(norm_text[i : i + size])
                if lengths:
                    for length, names in lengths.items():
                        if norm_text[i : i + length] in names:
                            return True
        return False


class RelpathIndex(SubstringIndex):
    """The id map's library paths."""

    def __init__(self, relpaths: list[str]) -> None:
        super().__init__(relpaths, IDMAP_PREFIX)


# A word is a run of letters and digits: "_", "-" and other punctuation separate words.
_WORD_RE = re.compile(r"[^\W_]+")
# Entries holding a folder separator or a file extension are specific enough to match anywhere.
_PATH_LIKE_RE = re.compile(
    r"/|\.(?:wav|aiff?|flac|mp3|ogg|m4a|aac|mid|fxp|fxb|als|zip|rar)(?![^\W_])"
    r"|\.(?=[a-z0-9]*[a-z])[a-z0-9]{1,5}$"
)


def _matches_anywhere(name: str) -> bool:
    return (
        len(name) >= SHORT_NAME_LEN
        or any(c.isdigit() for c in name)
        or _PATH_LIKE_RE.search(name) is not None
        or _WORD_RE.search(name) is None
    )


def _with_decoded(norm_text: str) -> tuple[str, ...]:
    """The normalised text, plus its percent-decoded form when that differs."""
    if "%" not in norm_text:
        return (norm_text,)
    decoded = _normalise(unquote(norm_text))
    return (norm_text,) if decoded == norm_text else (norm_text, decoded)


class Denylist:
    """The private names, indexed for both matching modes (D-402).

    Names match anywhere, so one glued to other letters or digits is still found. A short name without
    a digit would then match inside ordinary words: in text it must not touch a letter or digit where
    it starts or ends with one. Binary data is always searched by plain substring, because the byte
    before a serialised string is often its length and can read as a letter.
    """

    def __init__(self, names: Iterable[str]) -> None:
        normalised = {_normalise(n) for n in names} - {""}
        anywhere = {n for n in normalised if _matches_anywhere(n)}
        # A wider key than for binaries: text is probed in bulk and common prefixes are frequent.
        self._anywhere = SubstringIndex(anywhere, SHORT_NAME_LEN)
        # First word of a short name -> (characters before that word, name length) -> names.
        self._by_word: dict[str, dict[tuple[int, int], set[str]]] = {}
        for name in normalised - anywhere:
            first = _WORD_RE.search(name)
            assert first is not None  # names without a word match anywhere
            shapes = self._by_word.setdefault(first.group(), {})
            shapes.setdefault((first.start(), len(name)), set()).add(name)
        self._binary = SubstringIndex(normalised, NAME_PREFIX)

    def __len__(self) -> int:
        return len(self._binary)

    def occurs_in_text(self, norm_text: str) -> bool:
        if self._anywhere.occurs_in(norm_text):
            return True
        lookup = self._by_word.get
        size = len(norm_text)
        for word in _WORD_RE.finditer(norm_text):
            shapes = lookup(word.group())
            if not shapes:
                continue
            for (offset, length), names in shapes.items():
                start = word.start() - offset
                end = start + length
                if start < 0 or norm_text[start:end] not in names:
                    continue
                if (
                    start
                    and norm_text[start].isalnum()
                    and norm_text[start - 1].isalnum()
                ):
                    continue
                if (
                    end < size
                    and norm_text[end - 1].isalnum()
                    and norm_text[end].isalnum()
                ):
                    continue
                return True
        return False

    def occurs_in_binary(self, norm_view: str) -> bool:
        return self._binary.occurs_in(norm_view)


def _read_idmap_relpaths(path: Path) -> list[str]:
    import pyarrow.parquet as pq

    return pq.read_table(path, columns=["relpath"]).column("relpath").to_pylist()


def load_relpath_index() -> RelpathIndex | None:
    """Return an index of the id map paths, or ``None`` when no id map exists (CI, fresh clone).

    Raises
    ------
    IdMapUnavailableError
        If the file exists but cannot be read (missing ``pyarrow``, corrupt file): fail closed.
    """
    if not IDMAP_FILE.is_file():
        return None
    try:
        raw = _read_idmap_relpaths(IDMAP_FILE)
    except (ImportError, OSError, ValueError, KeyError) as exc:
        raise IdMapUnavailableError(
            f"{IDMAP_FILE.name} exists but cannot be read ({type(exc).__name__}); "
            "install the kicklab requirements (pyarrow) or remove the file"
        ) from exc
    paths = []
    for rel in raw:
        norm = _normalise(rel or "")
        if "/" in norm.strip("/") and len(norm) >= IDMAP_MIN_LEN:
            paths.append(norm)
    LOG.debug("id map index: %d paths", len(paths))
    return RelpathIndex(paths)


def _is_allowed_path(match: str) -> bool:
    return any(match.lower().startswith(p.lower()) for p in ALLOWED_PATH_PREFIXES)


def _line_of(text: str, index: int) -> str:
    return f"line {text.count(chr(10), 0, index) + 1}"


def scan_text(
    text: str,
    location: str,
    library_root: str | None,
    denylist: list[str] | Denylist,
    check_rules: bool = True,
    relpaths: RelpathIndex | None = None,
) -> list[Finding]:
    """Scan one text blob and return every violation found."""
    findings: list[Finding] = []
    norms = _with_decoded(_normalise(text))

    if library_root and any(_normalise(library_root) in n for n in norms):
        findings.append(
            Finding(location, "library-root", "contains the private library root")
        )

    # Matched text is never echoed: findings end up in public CI logs.
    for match in DRIVE_PATH_RE.finditer(text):
        if not _is_allowed_path(text[match.start() : match.start() + 64]):
            where = _line_of(text, match.start())
            findings.append(
                Finding(location, "absolute-path", f"absolute drive path at {where}")
            )
            break
    home = HOME_PATH_RE.search(text)
    if home:
        where = _line_of(text, home.start())
        findings.append(Finding(location, "home-path", f"user home path at {where}"))

    names = denylist if isinstance(denylist, Denylist) else Denylist(denylist)
    if any(names.occurs_in_text(n) for n in norms):
        findings.append(
            Finding(
                location,
                "private-name",
                "contains a name from the private library scan",
            )
        )

    if relpaths is not None and any(relpaths.occurs_in(n) for n in norms):
        # Never echo the path itself.
        findings.append(
            Finding(
                location,
                "id-map-path",
                "contains a full relative path from the private id map",
            )
        )

    if check_rules:
        if EM_DASH in text:
            where = _line_of(text, text.index(EM_DASH))
            findings.append(Finding(location, "em-dash", f"U+2014 at {where}"))
        for regex in ATTRIBUTION_RES:
            hit = regex.search(text)
            if hit:
                where = _line_of(text, hit.start())
                findings.append(
                    Finding(location, "attribution", f"AI attribution line at {where}")
                )
                break
    return findings


def strip_pr_footer(text: str) -> str:
    """Pull request text without the tool's fixed footer, removed once and only at the end."""
    return PR_FOOTER_RE.sub("", text, count=1)


PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PNG_TEXT_CHUNKS = (b"tEXt", b"zTXt", b"iTXt")


def png_text_chunks(data: bytes) -> list[tuple[str, str]]:
    """Return ``(chunk type, keyword and decoded text)`` of every tEXt, zTXt and iTXt chunk of a PNG.

    zTXt and iTXt text is usually deflate-compressed, so a plain byte search cannot see it. A
    malformed chunk is scanned as raw text; a truncated file ends the walk.
    """
    found: list[tuple[str, str]] = []
    pos = len(PNG_SIGNATURE)
    while pos + 8 <= len(data):
        (length,) = struct.unpack(">I", data[pos : pos + 4])
        kind = data[pos + 4 : pos + 8]
        body = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if kind not in PNG_TEXT_CHUNKS:
            continue
        keyword, _, rest = body.partition(b"\x00")
        try:
            if kind == b"tEXt":
                decoded = rest.decode("latin-1")
            elif kind == b"zTXt":
                decoded = zlib.decompress(rest[1:]).decode("latin-1")
            else:
                flag = rest[0]
                _, _, rest = rest[2:].partition(b"\x00")  # language tag
                _, _, text = rest.partition(b"\x00")  # translated keyword
                decoded = (zlib.decompress(text) if flag else text).decode(
                    "utf-8", errors="replace"
                )
        except (zlib.error, IndexError, ValueError):
            decoded = body.decode("latin-1")
        found.append((kind.decode("ascii"), keyword.decode("latin-1") + "\n" + decoded))
    return found


def _json_strings(node: object) -> list[str]:
    """Every key and string value of a parsed JSON document."""
    if isinstance(node, dict):
        return [s for k, v in node.items() for s in [str(k), *_json_strings(v)]]
    if isinstance(node, list):
        return [s for v in node for s in _json_strings(v)]
    return [node] if isinstance(node, str) else []


def _is_binary(data: bytes) -> bool:
    return b"\x00" in data[:BINARY_SNIFF_BYTES]


def _binary_views(data: bytes) -> list[bytes]:
    """The blob itself, plus the UTF-8 form of its UTF-16LE strings (one per line)."""
    views = [data]
    # A path needs ":" plus separator, or "/" plus a folder name: skip the walk when neither is there.
    markers = (b":\x00\\\x00", b":\x00/\x00", b"/\x00U\x00", b"/\x00h\x00")
    if any(marker in data for marker in markers):
        runs = (m.group(0)[::2] for m in UTF16_RUN_RE.finditer(data))
        views.append(b"\n".join(r.decode("latin-1").encode("utf-8") for r in runs))
    return views


def _has_drive_path(view: bytes) -> bool:
    for match in BINARY_DRIVE_RE.finditer(view):
        start = match.start() - 1
        if start < 0 or not view[start : start + 1].isalpha():
            continue
        # Before "C:/" a word character means a URL or hash. Before "C:\" it can be the length
        # byte of a serialised string, so it is not held against the match.
        before = view[max(start - 1, 0) : start]
        if match.group(0)[1:2] == b"/" and (before.isalnum() or before == b"_"):
            continue
        path = view[start : match.end()].decode("utf-8", errors="replace")
        if not _is_allowed_path(path):
            return True
    return False


def binary_path_findings(data: bytes, location: str) -> list[Finding]:
    """Drive and home paths stored as strings in a binary blob. The path is never echoed."""
    views = _binary_views(data)
    findings = []
    if any(_has_drive_path(v) for v in views):
        findings.append(
            Finding(
                location,
                "absolute-path-binary",
                "binary resource contains an absolute drive path",
            )
        )
    if any(BINARY_HOME_RE.search(v) for v in views):
        findings.append(
            Finding(
                location,
                "home-path-binary",
                "binary resource contains a user home path",
            )
        )
    return findings


def _path_label(
    rel_path: str,
    library_root: str | None,
    names: Denylist,
    relpaths: RelpathIndex | None,
) -> tuple[str, list[Finding]]:
    """How to print a path, plus the findings for private data in the path itself."""
    found = scan_text(
        rel_path, "", library_root, names, check_rules=False, relpaths=relpaths
    )
    if not found:
        return rel_path, []
    salted = _PATH_SALT + rel_path.encode("utf-8", "replace")
    label = f"<redacted path {hashlib.sha256(salted).hexdigest()[:12]}>"
    private = {"library-root", "private-name", "id-map-path"}
    return label, [Finding(label, f.rule, f.detail) for f in found if f.rule in private]


def _decoded_views(data: bytes) -> Iterable[str]:
    """The blob read as UTF-8 and as UTF-16LE at both alignments, normalised."""
    yield _normalise(data.decode("utf-8", errors="replace"))
    if b"\x00" in data:
        for offset in (0, 1):
            yield _normalise(data[offset:].decode("utf-16-le", errors="replace"))


def binary_name_findings(
    data: bytes, location: str, library_root: str | None, names: Denylist
) -> list[Finding]:
    """Private names and the library root stored as strings in a binary blob."""
    root = _normalise(library_root) if library_root else None
    if not root and not names:
        return []
    for view in (v for raw in _decoded_views(data) for v in _with_decoded(raw)):
        if (root and root in view) or names.occurs_in_binary(view):
            return [
                Finding(
                    location,
                    "private-name-binary",
                    "binary resource contains a private name",
                )
            ]
    return []


def scan_file(
    rel_path: str,
    data: bytes,
    library_root: str | None,
    denylist: list[str] | Denylist,
    relpaths: RelpathIndex | None = None,
) -> list[Finding]:
    """Scan one file's bytes, identified by its repo-relative POSIX path."""
    names = denylist if isinstance(denylist, Denylist) else Denylist(denylist)
    suffix = Path(rel_path).suffix.lower()
    # File names themselves must not leak private names, neither as a finding nor in the log.
    label, findings = _path_label(rel_path, library_root, names, relpaths)
    if suffix in AUDIO_EXTENSIONS and not rel_path.startswith(FIXTURE_PREFIX):
        findings.append(
            Finding(
                label,
                "audio-file",
                "audio files are only allowed under tests/fixtures/",
            )
        )
        return findings

    if _is_binary(data):
        leaked = binary_name_findings(data, label, library_root, names)
        if leaked:
            return findings + leaked
        findings.extend(binary_path_findings(data, label))
        if data.startswith(PNG_SIGNATURE):
            # PNG text metadata (often deflate-compressed) is decoded and scanned like text.
            for kind, text in png_text_chunks(data):
                findings.extend(
                    Finding(label, f"png-text-{f.rule}", f"{kind} chunk: {f.detail}")
                    for f in scan_text(
                        text, label, library_root, names, relpaths=relpaths
                    )
                )
        return findings

    text = data.decode("utf-8", errors="replace")
    check_rules = rel_path not in RULE_FILES
    findings.extend(
        scan_text(
            text,
            label,
            library_root,
            names,
            check_rules=check_rules,
            relpaths=relpaths,
        )
    )
    if suffix == ".json":
        # JSON escapes backslashes ("C:\\Users"), which hides Windows paths from the raw text
        # checks: scan the decoded strings too.
        try:
            decoded = "\n".join(_json_strings(json.loads(text)))
        except ValueError:
            decoded = ""
        seen = {f.rule for f in findings}
        findings.extend(
            f
            for f in scan_text(
                decoded,
                label,
                library_root,
                names,
                check_rules=check_rules,
                relpaths=relpaths,
            )
            if f.rule not in seen
        )
    if b"\x00" in data:
        # A NUL after the first block: UTF-16 strings may follow text (D-403).
        findings.extend(binary_name_findings(data, label, library_root, names))
        findings.extend(binary_path_findings(data, label))
    if rel_path in RULE_FILES:
        # Rule files may quote patterns but never the private data itself.
        findings = [
            f
            for f in findings
            if f.rule
            in {
                "library-root",
                "private-name",
                "private-name-binary",
                "id-map-path",
                "audio-file",
            }
        ]
    return findings


def _git(*args: str) -> bytes:
    return subprocess.run(
        ["git", *args], cwd=REPO_ROOT, check=True, capture_output=True
    ).stdout


def _ls_files(*args: str) -> list[str]:
    out = _git("ls-files", "-z", *args)
    return [p for p in out.decode("utf-8").split("\0") if p]


def repo_files() -> list[str]:
    """Tracked files, plus new ones that are not ignored (build folders and the like are)."""
    new = _ls_files("--others", "--exclude-standard")
    # The private folder is never committed, even where .gitignore is missing.
    return _ls_files() + [p for p in new if not p.startswith("data/private/")]


def staged_files() -> list[str]:
    out = _git("diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z")
    return [p for p in out.decode("utf-8").split("\0") if p]


def staged_blob(rel_path: str) -> bytes:
    return _git("show", f":{rel_path}")


def run(files: list[str], from_index: bool) -> list[Finding]:
    library_root = load_library_root()
    denylist = Denylist(load_denylist())
    relpaths = load_relpath_index()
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
            # The exception message holds the full path: print its type only.
            label, _ = _path_label(rel_posix, library_root, denylist, relpaths)
            LOG.warning("cannot read %s (%s)", label, type(exc).__name__)
            continue
        findings.extend(scan_file(rel_posix, data, library_root, denylist, relpaths))
    return findings


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--all", action="store_true", help="scan tracked and new files")
    group.add_argument(
        "--staged", action="store_true", help="scan staged file contents"
    )
    group.add_argument("--files", nargs="+", help="scan these files (repo-relative)")
    group.add_argument(
        "--stdin",
        action="store_true",
        help="scan text from stdin (commit message, release notes)",
    )
    group.add_argument(
        "--pr-text",
        action="store_true",
        help="scan pull request text from stdin, ignoring the PR tool's footer at its end",
    )
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")

    try:
        if args.stdin or args.pr_text:
            text = sys.stdin.buffer.read().decode("utf-8", errors="replace")
            if args.pr_text:
                text = strip_pr_footer(text)
            findings = scan_text(
                text,
                "<stdin>",
                load_library_root(),
                load_denylist(),
                relpaths=load_relpath_index(),
            )
        elif args.all:
            findings = run(repo_files(), from_index=False)
        elif args.staged:
            findings = run(staged_files(), from_index=True)
        else:
            findings = run(args.files, from_index=False)
    except IdMapUnavailableError as exc:
        LOG.error("privacy scan FAILED (fail closed): %s", exc)
        return 1

    if findings:
        for finding in findings:
            LOG.error("%s", finding)
        LOG.error("privacy scan FAILED: %d finding(s)", len(findings))
        return 1
    LOG.info("privacy scan passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
