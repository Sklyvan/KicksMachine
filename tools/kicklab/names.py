"""Name parsing helpers: normalisation, keyword matching, key and BPM tokens."""

from __future__ import annotations

import re
import unicodedata
from collections.abc import Iterable

_CAMEL = re.compile(r"(?<=[a-z0-9])(?=[A-Z])")
_NON_ALNUM = re.compile(r"[^a-z0-9]+")
_KEY_RE = re.compile(
    r"(?<![A-Za-z0-9#])(?:key[ _-]?)?([A-G])([#b]?)((?: ?(?:maj|major|min|minor))|m)?(-?\d)?(?![A-Za-z0-9#])"
)
_BPM_RE = re.compile(
    r"(?<![0-9])(\d{2,3})(?:[ _-]?bpm)(?![a-z])|(?<![a-z])bpm[ _-]?(\d{2,3})(?![0-9])", re.IGNORECASE
)
BPM_RANGE = (60, 330)


def normalise(text: str) -> str:
    """Lower-case, strip accents, split CamelCase and reduce to space-separated alphanumerics."""
    text = _CAMEL.sub(" ", text)
    text = unicodedata.normalize("NFKD", text)
    text = "".join(c for c in text if not unicodedata.combining(c)).lower()
    return _NON_ALNUM.sub(" ", text).strip()


def keyword_regex(
    phrases: Iterable[str], suffixes: str = "", prefix_letters: bool = False
) -> re.Pattern[str]:
    """Compile one regex matching any phrase on normalised text.

    Spaces inside a phrase match zero or one separator, so ``up tempo`` also matches ``uptempo``.
    Boundaries are letter-only, so digits may touch a keyword (``zaag03``).
    """
    parts = []
    for phrase in phrases:
        words = normalise(phrase).split()
        if words:
            parts.append(" ?".join(re.escape(w) for w in words))
    if not parts:
        return re.compile(r"(?!x)x")
    head = "(?<![a-z])" if not prefix_letters else "(?<![a-z])[a-z]{0,12}?"
    tail = f"(?:{suffixes})?" if suffixes else ""
    return re.compile(f"{head}(?:{'|'.join(parts)}){tail}(?![a-z])")


def parse_bpm(text: str) -> int | None:
    """Return a BPM found in ``text`` (e.g. ``150 BPM``, ``bpm150``) or ``None``."""
    for m in _BPM_RE.finditer(text):
        value = int(m.group(1) or m.group(2))
        if BPM_RANGE[0] <= value <= BPM_RANGE[1]:
            return value
    return None


def _is_key(match: re.Match[str]) -> bool:
    """Bare letters (``A``, ``B``) are labels, so require an accidental, mode, octave or ``key`` prefix."""
    return bool(
        match.group(2) or match.group(3) or match.group(4) or match.group(0).lower().startswith("key")
    )


def parse_key(text: str) -> str | None:
    """Return a key token such as ``F#``, ``Am`` or ``C#1`` found in raw (not normalised) text."""
    cleaned = text.replace("_", " ")
    for m in _KEY_RE.finditer(cleaned):
        if not _is_key(m):
            continue
        mode = (m.group(3) or "").strip().lower()
        mode = "m" if mode in {"m", "min", "minor"} else ("M" if mode else "")
        return f"{m.group(1)}{m.group(2)}{mode}{m.group(4) or ''}"
    return None


def strip_key_and_bpm(text: str) -> str:
    """Remove key and BPM tokens from raw text and normalise the rest (for pitched-copy grouping)."""
    cleaned = text.replace("_", " ")
    cleaned = _KEY_RE.sub(lambda m: m.group(0) if not _is_key(m) else " ", cleaned)
    cleaned = _BPM_RE.sub(" ", cleaned)
    return normalise(cleaned)
