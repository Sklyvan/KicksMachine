"""Name-based kick detection, categories, styles, key/BPM and pitched-copy grouping (BRIEF 3.2 to 3.4)."""

from __future__ import annotations

import logging
import re
from collections.abc import Mapping
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

import pandas as pd
import yaml

from kicklab.anon import assign_ids
from kicklab.config import CONFIG_DIR
from kicklab.names import (
    key_identity,
    keyword_regex,
    normalise,
    parse_bare_letter,
    parse_bpm,
    parse_key,
    strip_key_and_bpm,
)

LOG = logging.getLogger("kicklab.classify")

STYLE_FILE = CONFIG_DIR / "style_keywords.yaml"
STYLE_SUFFIXES = "s|kicks?|kik|kix"
LONG_FULL_KICK_S = 4.0
WEAK_STYLE_MAX_S = 2.5


@dataclass
class Hits:
    """Keyword hits found in one piece of text."""

    kick: bool = False
    parts: list[str] = field(default_factory=list)
    loop: bool = False
    roll: bool = False
    fx: bool = False
    excl: list[str] = field(default_factory=list)
    fx_excl: bool = False
    voice: bool = False
    soft: list[str] = field(default_factory=list)
    styles: set[str] = field(default_factory=set)


class Rules:
    """Compiled keyword rules loaded from ``style_keywords.yaml``."""

    def __init__(self, config: dict[str, Any]) -> None:
        kick = config["kick"]
        compound = [w for w in kick["strong"] if w.startswith("kick")]
        plain = [w for w in kick["strong"] if not w.startswith("kick")]
        self.kick_rx = (keyword_regex(compound, prefix_letters=True), keyword_regex(plain))
        self.parts = {name: keyword_regex(words) for name, words in kick["parts"].items()}
        self.loop = keyword_regex(kick["loop"])
        self.roll = keyword_regex(kick["roll"])
        self.fx = keyword_regex(kick["fx"])
        self.excl = keyword_regex(kick["exclude"])
        self.fx_excl = keyword_regex(kick["fx_exclude"])
        self.soft = keyword_regex(kick["exclude_soft"])
        self.voice = keyword_regex(kick["exclude_folder"])
        self.styles = {
            name: keyword_regex(spec["keywords"], STYLE_SUFFIXES) for name, spec in config["styles"].items()
        }
        self.specificity = {name: int(spec["specificity"]) for name, spec in config["styles"].items()}
        self.family = {name: spec["family"] for name, spec in config["styles"].items()}
        self.combos = config.get("combos", [])

    def hits(self, text: str) -> Hits:
        """Return all keyword hits in raw ``text``."""
        norm = normalise(text)
        out = Hits(kick=any(rx.search(norm) for rx in self.kick_rx))
        out.parts = [name for name, rx in self.parts.items() if rx.search(norm)]
        out.loop, out.roll = bool(self.loop.search(norm)), bool(self.roll.search(norm))
        out.fx = bool(self.fx.search(norm))
        out.excl = sorted({m.group(0) for m in self.excl.finditer(norm)})
        out.fx_excl = bool(self.fx_excl.search(norm))
        out.voice = bool(self.voice.search(norm))
        out.soft = sorted({m.group(0) for m in self.soft.finditer(norm)})
        out.styles = {name for name, rx in self.styles.items() if rx.search(norm)}
        return out

    def hits_text(self, text: str) -> Hits:
        """Hits where ``fx`` words are not counted as exclusions (they make a kick a kick_fx)."""
        hit = self.hits(text)
        fx_words = {m.group(0) for m in self.fx_excl.finditer(normalise(text))}
        hit.excl = [w for w in hit.excl if w not in fx_words]
        return hit


def load_rules(path: Path = STYLE_FILE) -> Rules:
    """Load and compile the keyword YAML."""
    with open(path, encoding="utf-8") as fh:
        return Rules(yaml.safe_load(fh))


def _folder_context(folder_hits: list[Hits]) -> tuple[str, int]:
    """Return ``("kick"|"excl"|"none", index)`` of the deepest folder that decides the context."""
    for i in range(len(folder_hits) - 1, -1, -1):
        if folder_hits[i].kick:
            return "kick", i
        if folder_hits[i].excl:
            return "excl", i
    return "none", -1


def _category(stem: Hits, ctx_hits: list[Hits]) -> tuple[str, list[str]]:
    """Return ``(category, flags)`` for a file already known to be a kick."""
    flags: list[str] = []
    everything = [stem, *ctx_hits]
    parts: list[str] = []
    for h in everything:
        parts.extend(p for p in h.parts if p not in parts)
    if any(h.roll for h in everything):
        return "kick_roll", flags
    if any(h.loop for h in everything):
        return "kick_loop", flags
    if parts:
        if len(parts) > 1:
            flags.append("multi_part")
        return f"kick_part:{parts[0]}", flags
    if any(h.fx for h in everything):
        return "kick_fx", flags
    return "full_kick", flags


def _state(s: Hits, fh: list[Hits], ctx: str, idx: int, duration: float | None) -> tuple[str, list[str]]:
    """Decide ``kick``, ``mixed``, ``excluded``, ``weak`` or ``other`` from name hits."""
    if s.kick:
        hard = [w for w in s.excl if w not in s.soft]
        if hard:
            return "mixed", ["kick_and_excluded_word"]
        if ctx == "excl" and fh[idx].voice:
            return "mixed", ["kick_in_vocal_folder"]
        return "kick", []
    if s.excl:
        return "excluded", []
    if ctx in {"kick", "excl"}:
        return ("kick" if ctx == "kick" else "excluded"), []
    short = duration is None or duration <= WEAK_STYLE_MAX_S
    if s.loop or s.roll or s.fx:
        return "other", []
    if s.parts or (s.styles and short):
        return "weak", []
    return "other", []


def classify_name(rules: Rules, relpath: str, duration: float | None = None) -> dict[str, Any]:
    """Classify one file by its relative path (and duration, used for weak style-only names).

    Returns a dict with ``state`` (``kick``, ``mixed``, ``excluded``, ``weak`` or ``other``),
    ``category``, ``styles``, ``primary_style``, ``key``, ``bpm`` and ``flags``.
    """
    parts = relpath.split("/")
    stem = parts[-1].rsplit(".", 1)[0]
    folders = parts[:-1]
    s = rules.hits_text(stem)
    fh = [rules.hits_text(f) for f in folders]
    ctx, idx = _folder_context(fh)
    state, flags = _state(s, fh, ctx, idx, duration)
    category = ""
    if state == "kick":
        deeper = fh[max(idx, 0) :] if ctx == "kick" else []
        category, more = _category(s, deeper)
        flags += more
    style_hits: set[str] = set(s.styles).union(*(h.styles for h in fh))
    styles = _resolve_styles(rules, style_hits) if state == "kick" else []
    primary = _primary_style(rules, styles, s.styles, fh)
    return {
        "state": state,
        "category": category,
        "styles": "|".join(styles),
        "primary_style": primary,
        "key": parse_key(stem) or next((k for k in (parse_key(f) for f in reversed(folders)) if k), None),
        "bpm": parse_bpm(stem) or next((b for b in (parse_bpm(f) for f in reversed(folders)) if b), None),
        "flags": "|".join(flags),
    }


def _resolve_styles(rules: Rules, found: set[str]) -> list[str]:
    result = set(found)
    for combo in rules.combos:
        if set(combo["all"]) <= found:
            result.add(combo["add"])
    return sorted(result, key=lambda n: (-rules.specificity[n], n))


def _primary_style(rules: Rules, styles: list[str], stem_styles: set[str], folder_hits: list[Hits]) -> str:
    """Most specific style; ties go to the deepest location (file name, then deepest folder)."""
    if not styles:
        return ""

    def depth(name: str) -> int:
        if name in stem_styles:
            return len(folder_hits) + 1
        return max((i + 1 for i, h in enumerate(folder_hits) if name in h.styles), default=0)

    return max(styles, key=lambda n: (rules.specificity[n], depth(n)))


_SIGNATURE_JUNK = re.compile(r"\s+")


def group_signature(relpath: str, strip_bare_letter: bool = False) -> str:
    """Signature of a path with key and BPM tokens removed (equal for pitched copies).

    With ``strip_bare_letter`` a lone ``A`` to ``G`` label in the file name is removed as well.
    """
    parts = relpath.split("/")
    last = len(parts) - 1
    return "/".join(
        _SIGNATURE_JUNK.sub(" ", strip_key_and_bpm(p.rsplit(".", 1)[0], strip_bare_letter and i == last))
        for i, p in enumerate(parts)
    )


def _grouping_keys(frame: pd.DataFrame) -> tuple[pd.Series, pd.Series]:
    """Return ``(signature, key)`` for the kicks that can join a pitched-copy group.

    Parsed keys come from ``frame["key"]``. A kick without one, whose file name holds a single bare
    ``A`` to ``G`` token, counts as that key only when siblings with the same signature have parsed
    keys (``Kick 01 C`` next to ``Kick 01 C#``). Without such a sibling the letter stays a label.
    ``parse_key`` itself never guesses, so the ``key`` column is left untouched.
    """
    kicks = frame["state"].eq("kick")
    keyed = kicks & frame["key"].notna()
    sigs = frame.loc[keyed, "relpath"].map(group_signature)
    keys = frame.loc[keyed, "key"]
    keyed_sigs = set(sigs)
    bare_sigs: dict[int, str] = {}
    bare_keys: dict[int, str] = {}
    for idx, rel in frame.loc[kicks & frame["key"].isna(), "relpath"].items():
        letter = parse_bare_letter(rel.rsplit("/", 1)[-1].rsplit(".", 1)[0])
        if letter is None:
            continue
        sig = group_signature(rel, strip_bare_letter=True)
        if sig in keyed_sigs:
            bare_sigs[idx] = sig
            bare_keys[idx] = letter
    return (
        pd.concat([sigs, pd.Series(bare_sigs, dtype=object)]),
        pd.concat([keys, pd.Series(bare_keys, dtype=object)]),
    )


def assign_groups(frame: pd.DataFrame) -> pd.DataFrame:
    """Add ``group_id``, ``group_size`` and ``is_group_rep`` for kicks sharing a signature in many keys."""
    frame = frame.copy()
    frame["group_id"] = ""
    frame["group_size"] = 1
    frame["is_group_rep"] = True
    sig, keys = _grouping_keys(frame)
    for _, idx in sig.groupby(sig).groups.items():
        members = frame.loc[idx]
        if keys.loc[idx].map(key_identity).nunique() < 2:  # C# and Db at one octave are one pitch
            continue
        rep = members["relpath"].idxmin()
        frame.loc[idx, "group_id"] = "grp_" + frame.loc[rep, "id"][4:]
        frame.loc[idx, "group_size"] = len(idx)
        frame.loc[idx, "is_group_rep"] = False
        frame.loc[rep, "is_group_rep"] = True
    return frame


def assign_duplicates(frame: pd.DataFrame) -> pd.DataFrame:
    """Add ``dup_of`` (id of the canonical copy for identical content) and a sample ``weight``."""
    frame = frame.copy()
    frame["dup_of"] = ""
    has_hash = frame["hash"].astype(bool) & frame["error"].eq("")
    ordered = frame[has_hash].sort_values("relpath")
    canonical = ordered.groupby("hash")["id"].transform("first")
    frame.loc[ordered.index, "dup_of"] = canonical.where(canonical != ordered["id"], "")
    unique = frame["dup_of"].eq("")
    sizes = frame.loc[unique].groupby(
        frame.loc[unique, "group_id"].where(frame["group_id"] != "", frame["id"])
    )
    group_n = sizes["id"].transform("count")
    frame["weight"] = 0.0
    frame.loc[unique, "weight"] = 1.0 / group_n
    return frame


_NEW_TEXT_COLUMNS = (
    "state",
    "category",
    "styles",
    "primary_style",
    "flags",
    "id",
    "pack",
    "group_id",
    "dup_of",
)


def _empty_classified(scan: pd.DataFrame) -> pd.DataFrame:
    """Classified table of an empty scan: every column present with a usable dtype."""
    frame = scan.iloc[0:0].copy()
    for col in _NEW_TEXT_COLUMNS:
        frame[col] = pd.Series([], dtype=object)
    frame["key"] = pd.Series([], dtype=object)
    frame["bpm"] = pd.Series([], dtype=object)
    frame["group_size"] = pd.Series([], dtype="int64")
    frame["is_group_rep"] = pd.Series([], dtype=bool)
    frame["weight"] = pd.Series([], dtype="float64")
    frame["is_kick"] = pd.Series([], dtype=bool)
    return frame


def classify_library(
    scan: pd.DataFrame,
    rules: Rules,
    salt: str,
    overrides: Mapping[str, str] | None = None,
    label_paths: Mapping[str, str] | None = None,
) -> pd.DataFrame:
    """Classify every scanned file and attach ids, pitched-copy groups, duplicates and weights.

    ``overrides`` fixes the id of moved files and ``label_paths`` gives the path a moved file is
    classified from (both from ``kicklab migrate``). The ``relpath`` column always holds the real path.
    """
    if scan.empty:
        return _empty_classified(scan)
    real = scan["relpath"].reset_index(drop=True)
    labelled = real.map(label_paths).fillna(real) if label_paths else real
    rows = [classify_name(rules, rel, dur) for rel, dur in zip(labelled, scan["duration"], strict=True)]
    frame = pd.concat([scan.reset_index(drop=True), pd.DataFrame(rows)], axis=1)
    frame["id"] = assign_ids(real, salt, overrides)
    frame["relpath"] = labelled  # everything below reads the label path
    frame["pack"] = frame["relpath"].str.split("/").str[0]
    frame.loc[~frame["relpath"].str.contains("/"), "pack"] = ""
    long_full = frame["category"].eq("full_kick") & (frame["duration"] > LONG_FULL_KICK_S)
    frame.loc[long_full, "flags"] = frame.loc[long_full, "flags"].map(
        lambda f: f + ("|" if f else "") + "long_full_kick"
    )
    frame = apply_style_overrides(frame, rules, load_style_overrides())
    frame = assign_groups(frame)
    frame = assign_duplicates(frame)
    frame["relpath"] = real
    frame["is_kick"] = frame["state"].eq("kick")
    LOG.info("classified %d files, %d kicks", len(frame), int(frame["is_kick"].sum()))
    return frame


OVERRIDE_FILE = "style_overrides.yaml"


def load_style_overrides(path: Path | None = None) -> list[dict[str, Any]]:
    """Private folder-to-style overrides (``<private>/style_overrides.yaml``; empty when absent).

    Each entry: ``folder`` (relative path), ``style``, optional ``unless_family`` and
    ``unless_bpm_at_least`` (files with a file-name style of that family, or a BPM at least that
    high, keep their style of that family, else ``keep_style``), optional ``bpm_regex`` (one group:
    the BPM in the file name). Without ``unless_*`` keys the mapping is unconditional: every kick
    in the folder takes ``style`` as its only style.
    """
    from kicklab.config import private_dir

    path = path or private_dir() / OVERRIDE_FILE
    if not path.is_file():
        return []
    return list((yaml.safe_load(path.read_text(encoding="utf-8")) or {}).get("overrides") or [])


def apply_style_overrides(frame: pd.DataFrame, rules: Rules, overrides: list[dict[str, Any]]) -> pd.DataFrame:
    """Re-label kicks inside override folders (names stay private: the folders come from a private file)."""
    if not overrides or not len(frame):
        return frame
    frame = frame.copy()
    low = frame["relpath"].str.replace("\\", "/", regex=False).str.lower()
    for ov in overrides:
        prefix = ov["folder"].replace("\\", "/").strip("/").lower() + "/"
        sel = low.str.startswith(prefix) & frame["state"].eq("kick")
        if not sel.any():
            continue
        family = ov.get("unless_family")
        min_bpm = ov.get("unless_bpm_at_least")
        regex = ov.get("bpm_regex")
        unconditional = family is None and min_bpm is None
        for i in frame.index[sel]:
            rel = frame.at[i, "relpath"]
            stem = rel.split("/")[-1].rsplit(".", 1)[0]
            bpm = frame.at[i, "bpm"]
            if (bpm is None or pd.isna(bpm)) and regex:
                m = re.search(regex, stem)
                bpm = float(m.group(1)) if m else None
                frame.at[i, "bpm"] = bpm
            stem_styles = rules.hits_text(stem).styles
            marked = bool(family) and any(rules.family.get(st) == family for st in stem_styles)
            marked |= min_bpm is not None and bpm is not None and not pd.isna(bpm) and float(bpm) >= min_bpm
            current = frame.at[i, "primary_style"]
            if marked:
                new = current if rules.family.get(current) == family else ov.get("keep_style", family)
            else:
                new = ov["style"]
            styles = [] if unconditional else [st for st in str(frame.at[i, "styles"]).split("|") if st]
            frame.at[i, "primary_style"] = new
            frame.at[i, "styles"] = "|".join(dict.fromkeys([new, *styles]))
            flags = frame.at[i, "flags"]
            frame.at[i, "flags"] = flags + ("|" if flags else "") + "style_override"
        LOG.info("style override: %d kicks in an override folder", int(sel.sum()))
    return frame
