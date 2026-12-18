"""Name parsing helpers: normalisation, keyword matching, key and BPM tokens."""

from __future__ import annotations

import re
import unicodedata
from collections.abc import Iterable

_CAMEL = re.compile(r"(?<=[a-z0-9])(?=[A-Z])")
_NON_ALNUM = re.compile(r"[^a-z0-9]+")
_KEY_RE = re.compile(
    r"(?<![A-Za-z0-9#])(?:key[ _-]?)?([A-G])([#b]?)((?: ?(?i:major|maj|minor|min))|m)?(-?\d)?(?![A-Za-z0-9#])"
)
_BPM_RE = re.compile(
    r"(?<![0-9])(\d{2,3})(?:[ _-]?bpm)(?![a-z])|(?<![a-z])bpm[ _-]?(\d{2,3})(?![0-9])", re.IGNORECASE
)
BPM_RANGE = (60, 330)
# Words that make a following note-like token a variant number, not a key ("take A1", "variant B2").
_LABEL_BEFORE = re.compile(
    r"(?<![a-z])(?:take|var|variant|variation|version|ver|alt|alternate|layer|set|part|pack|vol|volume"
    r"|no|nr|number|id|type|sample|sound|preset|patch|style)[ _-]*$",
    re.IGNORECASE,
)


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
    """Decide whether a note-like match is a key (D-024).

    Bare letters (``A``, ``B``) are labels, so an accidental, mode, octave digit or ``key`` prefix is
    required. A letter and octave digit (``C1``, ``F#2``) is a key, except right after a label word
    (``take A1``, ``variant B2``), where it numbers a variant and is not a pitch.
    """
    if _LABEL_BEFORE.search(match.string[: match.start()]):
        return False
    return bool(
        match.group(2) or match.group(3) or match.group(4) or match.group(0).lower().startswith("key")
    )


_NOTE_RE = re.compile(r"([A-G])([#b]?)([mM]?)(-?\d)?")
_NATURALS = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def pitch_class(key: str | None) -> int | None:
    """Return the pitch class (0 = C to 11 = B) of a key token, or ``None`` if it is not one.

    Enharmonic spellings are equal: ``pitch_class("C#") == pitch_class("Db")`` (D-023 item 7).
    """
    match = _NOTE_RE.fullmatch(key or "")
    if match is None:
        return None
    shift = {"#": 1, "b": -1, "": 0}[match.group(2)]
    return (_NATURALS[match.group(1)] + shift) % 12


def key_identity(key: str | None) -> tuple[int, str] | None:
    """Return ``(pitch class, octave text)``: equal for enharmonic spellings at the same octave only."""
    pc = pitch_class(key)
    if pc is None or key is None:
        return None
    match = _NOTE_RE.fullmatch(key)
    return (pc, (match.group(4) or "") if match else "")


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


def _is_bare_letter(match: re.Match[str]) -> bool:
    """True for a lone ``A`` to ``G`` token that ``_is_key`` rejected and no label word precedes."""
    return not _is_key(match) and not _LABEL_BEFORE.search(match.string[: match.start()])


def parse_bare_letter(text: str) -> str | None:
    """Return the single bare ``A`` to ``G`` token in raw text, or ``None``.

    ``parse_key`` never accepts these (a lone letter is usually a label, D-024). Pitched-copy grouping
    may still read one as a key when sibling files with the same signature carry parsed keys. Two or
    more bare letters, or one after a label word (``take A``), give ``None``.
    """
    cleaned = text.replace("_", " ")
    letters = [m.group(1) for m in _KEY_RE.finditer(cleaned) if _is_bare_letter(m)]
    return letters[0] if len(letters) == 1 else None


def strip_key_and_bpm(text: str, strip_bare_letter: bool = False) -> str:
    """Remove key and BPM tokens from raw text and normalise the rest (for pitched-copy grouping).

    With ``strip_bare_letter`` a lone ``A`` to ``G`` label is removed too.
    """
    cleaned = text.replace("_", " ")

    def _drop(m: re.Match[str]) -> str:
        if _is_key(m) or (strip_bare_letter and _is_bare_letter(m)):
            return " "
        return m.group(0)

    cleaned = _KEY_RE.sub(_drop, cleaned)
    cleaned = _BPM_RE.sub(" ", cleaned)
    return normalise(cleaned)
