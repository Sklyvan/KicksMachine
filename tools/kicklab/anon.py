"""Anonymised ids and the privacy denylist (both derived from private library names)."""

from __future__ import annotations

import hashlib
import logging
import secrets
from collections.abc import Iterable
from pathlib import Path

import pandas as pd

from kicklab.config import ensure_writable
from kicklab.names import normalise

LOG = logging.getLogger("kicklab.anon")

ID_HEX_LEN = 10
MIN_ENTRY_LEN = 7
MIN_STEM_LEN = 16
GENERIC_WORDS = frozenset(
    """a an and the of for in on by to with vs x part vol volume pack sample samples one shot shots loop loops
    collection bundle suite expansion free edition essentials ultimate production toolkit kit kits sound
    sounds
    design presets preset midi vital serum wav audio drum drums bass bassline top tops fx new best mega
    original mix version v1 v2 v3 final master mastered dry wet processed raw pitched hits hit
    full complete deluxe vault arsenal series set stuff misc other folder files bonus extra extras
    demo parts project projects file library character imported stem stems render renders instrument
    instruments recorded saturated""".split()
)


def load_or_create_salt(private: Path) -> str:
    """Return the id salt stored in ``private``, creating it on first use."""
    path = private / "id_salt.txt"
    if path.is_file():
        return path.read_text(encoding="utf-8").strip()
    ensure_writable(path)
    salt = secrets.token_hex(16)
    path.write_text(salt, encoding="utf-8")
    return salt


def make_id(relpath: str, salt: str, length: int = ID_HEX_LEN) -> str:
    """Stable salted id ``ref_<hex>`` for a relative path."""
    digest = hashlib.blake2b((salt + "\0" + relpath).encode("utf-8"), digest_size=16).hexdigest()
    return f"ref_{digest[:length]}"


def assign_ids(relpaths: Iterable[str], salt: str) -> list[str]:
    """Return one id per path, lengthening on the (unlikely) collision.

    Collisions are resolved in sorted path order, so a path gets the same id whatever order the
    caller passes the paths in (the id map and the classified table must always agree).
    """
    rels = list(relpaths)
    seen: dict[str, str] = {}
    chosen: dict[str, str] = {}
    for rel in sorted(set(rels)):
        length = ID_HEX_LEN
        ident = make_id(rel, salt, length)
        while seen.get(ident, rel) != rel:
            length += 2
            ident = make_id(rel, salt, length)
        seen[ident] = rel
        chosen[rel] = ident
    return [chosen[rel] for rel in rels]


def id_map(relpaths: Iterable[str], salt: str) -> pd.DataFrame:
    """Return the private ``id`` to ``relpath`` mapping."""
    rels = list(relpaths)
    return pd.DataFrame({"id": assign_ids(rels, salt), "relpath": rels})


def is_distinctive(name: str, generic: frozenset[str], min_len: int = MIN_ENTRY_LEN) -> bool:
    """True if ``name`` has a non-generic alphabetic word and is long enough to be a safe denylist entry."""
    words = normalise(name).split()
    if len(name.strip()) < min_len:
        return False
    if len(words) == 1 and name.strip().isalpha() and (name.islower() or name.isupper() or name.istitle()):
        return False  # a single plain word is too likely to be ordinary English
    alpha = [w for w in words if w.isalpha()]
    if len(alpha) <= 1 and all(w.isalpha() or w.isdigit() for w in words):
        return False  # one plain word plus numbers ("Stage 1", "Vol 2") collides with ordinary text
    return any(len(w) >= 4 and w.isalpha() and w not in generic for w in words)


def build_denylist(relpaths: Iterable[str], extra_generic: Iterable[str] = ()) -> list[str]:
    """Pack and folder names plus distinctive file stems, excluding names made only of generic words."""
    generic = GENERIC_WORDS | {w for g in extra_generic for w in normalise(g).split()}
    names: set[str] = set()
    for rel in relpaths:
        parts = rel.split("/")
        for folder in parts[:-1]:
            if is_distinctive(folder, generic):
                names.add(folder.strip())
        stem = parts[-1].rsplit(".", 1)[0].strip()
        if is_distinctive(stem, generic, MIN_STEM_LEN):
            names.add(stem)
    return sorted(names, key=str.lower)


def write_denylist(names: list[str], path: Path) -> None:
    """Write the denylist consumed by ``scripts/privacy_scan.py``.

    Entries of ``privacy_denylist_extra.txt`` next to it (names from other private sources) are kept.
    """
    extra = path.with_name("privacy_denylist_extra.txt")
    if extra.is_file():
        kept = {n.strip() for n in extra.read_text(encoding="utf-8").splitlines() if n.strip()}
        names = sorted(set(names) | kept, key=str.lower)
    header = "# private, git-ignored; names made only of generic words are excluded\n"
    ensure_writable(path)
    path.write_text(header + "\n".join(names) + "\n", encoding="utf-8")
