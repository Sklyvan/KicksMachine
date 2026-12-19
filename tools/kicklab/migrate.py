"""Id stability across a library reorganisation (D-294).

``make_id`` hashes the relative path, so moving a file into another folder would change its
anonymised id and orphan every cached feature, label and target that mentions it. ``kicklab migrate``
re-scans the (read-only) configured root, matches old rows to new files by (file name, size, content
hash) and writes an override map (``id_overrides.parquet``) so that ``assign_ids`` keeps the old id for
a moved file. Everything is written to the private directory only; the library is only read.
"""

from __future__ import annotations

import json
import logging
import os
import shutil
import time
from collections import defaultdict
from collections.abc import Callable, Iterable, Mapping
from dataclasses import dataclass, field
from pathlib import Path

import pandas as pd

from kicklab.anon import (
    ID_HEX_LEN,
    LABEL_PATHS_FILE,
    OVERRIDES_FILE,
    assign_ids,
    build_denylist,
    id_map,
    load_or_create_salt,
    make_id,
    write_denylist,
    write_id_overrides,
    write_label_paths,
)
from kicklab.config import (
    LibraryWriteError,
    ensure_writable,
    is_inside_library,
    library_root,
    private_dir,
    private_docs_dir,
)
from kicklab.scan import edge_hash, fs_path, full_hash, scan_library

LOG = logging.getLogger("kicklab.migrate")

BACKUP_SUFFIX = ".bak-2026-12-19"
BACKED_UP = (
    "scan.parquet",
    "id_map.parquet",
    "classified.parquet",
    "privacy_denylist.txt",
    OVERRIDES_FILE,
    LABEL_PATHS_FILE,
    "scan_other_files.json",
)
STAGING = "scan_migrate.parquet"
REPORT = "03_migration_report.md"

HashFn = Callable[[str, str], str]
Row = tuple[str, str, str]  # relpath, hash, hash kind


@dataclass
class MatchResult:
    """Outcome of matching an old scan against a new one (counts are files)."""

    overrides: dict[str, str] = field(default_factory=dict)
    matched: int = 0
    copies: int = 0
    ambiguous: int = 0
    ambiguous_old: int = 0
    new: int = 0
    missing: int = 0
    ambiguous_paths: list[str] = field(default_factory=list)
    ambiguous_old_paths: list[str] = field(default_factory=list)
    new_paths: list[str] = field(default_factory=list)
    missing_paths: list[str] = field(default_factory=list)

    def counts(self) -> str:
        """Aggregate counts only (no names), for logs."""
        return (
            f"matched={self.matched} (identical copies {self.copies}) ambiguous={self.ambiguous} "
            f"(old side {self.ambiguous_old}) new={self.new} missing={self.missing}"
        )


def _split(rel: str) -> tuple[str, str]:
    """Return ``(parent folder name, file name)`` of a relative path."""
    parts = rel.split("/")
    return (parts[-2] if len(parts) > 1 else ""), parts[-1]


def _groups(frame: pd.DataFrame) -> dict[tuple[str, int], list[Row]]:
    out: dict[tuple[str, int], list[Row]] = defaultdict(list)
    kinds = frame["hash_kind"] if "hash_kind" in frame else [""] * len(frame)
    hashes = frame["hash"] if "hash" in frame else [""] * len(frame)
    for rel, size, digest, kind in zip(frame["relpath"], frame["size"], hashes, kinds, strict=True):
        digest = digest if isinstance(digest, str) else ""
        out[(_split(rel)[1], int(size))].append((rel, digest, kind if digest else ""))
    for rows in out.values():
        rows.sort()
    return out


def _pair_copies(old: list[str], new: list[str]) -> list[tuple[str, str]]:
    """Pair identical-content copies: same parent folder name first, then in sorted path order."""
    pairs: list[tuple[str, str]] = []
    left = list(new)
    rest: list[str] = []
    for o in old:
        hit = next((n for n in left if _split(n)[0] == _split(o)[0] and _split(o)[0]), None)
        if hit is None:
            rest.append(o)
        else:
            left.remove(hit)
            pairs.append((o, hit))
    pairs.extend(zip(rest, left, strict=False))
    return pairs


def _match_group(
    old: list[Row],
    new: list[Row],
    new_hash: Callable[[str, str], str],
    old_ids: Mapping[str, str],
    out: MatchResult,
) -> None:
    """Match the old and new files that share one (name, size)."""
    kind = next((k for _r, h, k in old if h), "")
    old_h = {r: (h if h and k == kind else "") for r, h, k in old}
    new_h = {r: (new_hash(r, kind) if kind else "") for r, _h, _k in new}
    if len(old) == 1 and len(new) == 1:
        (o,), (n,) = old_h, new_h
        if not old_h[o] or old_h[o] == new_h[n]:  # an old row without a hash matches by name and size
            out.overrides[n] = old_ids[o]
            out.matched += 1
            return
    matched_old: set[str] = set()
    matched_new: set[str] = set()
    old_known = {h for h in old_h.values() if h}
    new_known = {h for h in new_h.values() if h}
    for digest in sorted(old_known & new_known):
        olds = [r for r in old_h if old_h[r] == digest]
        news = [r for r in new_h if new_h[r] == digest]
        for o, n in _pair_copies(olds, news):
            out.overrides[n] = old_ids[o]
            out.matched += 1
            out.copies += int(len(olds) > 1 or len(news) > 1)
            matched_old.add(o)
            matched_new.add(n)
    left_old = [r for r in old_h if r not in matched_old]
    left_new = [r for r in new_h if r not in matched_new]
    clash_new = any(not new_h[n] or new_h[n] not in old_known for n in left_new)
    clash_old = any(not old_h[o] or old_h[o] not in new_known for o in left_old)
    for o in left_old:
        if clash_new and (not old_h[o] or old_h[o] not in new_known):
            out.ambiguous_old += 1
            out.ambiguous_old_paths.append(o)
        else:
            out.missing += 1
            out.missing_paths.append(o)
    for n in left_new:
        if clash_old and (not new_h[n] or new_h[n] not in old_known):
            out.ambiguous += 1
            out.ambiguous_paths.append(n)
        else:
            out.new += 1
            out.new_paths.append(n)


def match_files(
    old: pd.DataFrame, old_ids: Mapping[str, str], new: pd.DataFrame, hash_fn: HashFn
) -> MatchResult:
    """Match moved files between two scans by (file name, size, content hash).

    Parameters
    ----------
    old, new : pandas.DataFrame
        Scan tables with ``relpath``, ``size``, ``hash`` and ``hash_kind``.
    old_ids : Mapping of str to str
        Old relpath to old id.
    hash_fn : callable
        ``hash_fn(new_relpath, kind)`` returns the ``"edge"`` or ``"full"`` hash of a new file
        (read-only), used when the new row carries the other kind. It may raise ``OSError``.

    Returns
    -------
    MatchResult
        ``overrides`` maps each matched new relpath to the old id. A name and size collision whose
        contents differ is ambiguous: no override, so the new file gets a new id. Identical copies
        are paired by parent folder name, then in path order.
    """
    out = MatchResult()
    old_groups, new_groups = _groups(old), _groups(new)
    new_rows = {r: (h, k) for rows in new_groups.values() for r, h, k in rows}
    cache: dict[tuple[str, str], str] = {}

    def new_hash(rel: str, kind: str) -> str:
        have, have_kind = new_rows[rel]
        if have and have_kind == kind:
            return have
        if (rel, kind) not in cache:
            try:
                cache[(rel, kind)] = hash_fn(rel, kind)
            except OSError as exc:
                LOG.warning("cannot hash a new file (%s)", type(exc).__name__)
                cache[(rel, kind)] = ""
        return cache[(rel, kind)]

    for key in sorted(set(old_groups) | set(new_groups)):
        olds, news = old_groups.get(key, []), new_groups.get(key, [])
        if not news:
            out.missing += len(olds)
            out.missing_paths += [r for r, _h, _k in olds]
        elif not olds:
            out.new += len(news)
            out.new_paths += [r for r, _h, _k in news]
        else:
            _match_group(olds, news, new_hash, old_ids, out)
    for paths in (out.ambiguous_paths, out.ambiguous_old_paths, out.new_paths, out.missing_paths):
        paths.sort()
    return out


def fresh_ids(relpaths: Iterable[str], retired: Iterable[str], salt: str) -> dict[str, str]:
    """Ids for unmatched new files that cannot reuse a retired (old) id.

    Only a path whose derived id equals an old id needs an entry (a longer derived id); the rest keep
    the plain ``make_id``. A new file never inherits the id of an old file it did not match.
    """
    taken = set(retired)
    out: dict[str, str] = {}
    for rel in sorted(set(relpaths)):
        if make_id(rel, salt) not in taken:
            continue
        length = ID_HEX_LEN + 2
        while make_id(rel, salt, length) in taken:
            length += 2
        out[rel] = make_id(rel, salt, length)
        taken.add(out[rel])
    return out


def label_paths_for(moved: Mapping[str, str], old_labels: Mapping[str, str]) -> dict[str, str]:
    """Label paths for the moved files: new path to the path the file was classified from.

    ``moved`` maps old to new relative path; ``old_labels`` holds the label paths already in force
    (a second migration keeps the first one's frozen path). Files that did not move need none.
    """
    out = {new: old_labels.get(old, old) for old, new in moved.items()}
    return {new: label for new, label in out.items() if new != label}


def _backup(path: Path) -> None:
    """Copy ``path`` to ``<name><suffix>`` once; an existing backup is never overwritten."""
    target = path.with_name(path.name + BACKUP_SUFFIX)
    if path.is_file() and not target.exists():
        shutil.copy2(ensure_writable(path), ensure_writable(target))


def _source(private: Path, name: str) -> Path:
    """The pre-migration copy of ``name``: its backup when one exists, else the live file."""
    backup = private / (name + BACKUP_SUFFIX)
    return backup if backup.is_file() else private / name


def _old_ids(private: Path, old_scan: pd.DataFrame) -> dict[str, str]:
    """Old relpath to old id (the old id map, or recomputed from the salt and old overrides)."""
    path = _source(private, "id_map.parquet")
    if path.is_file():
        table = pd.read_parquet(path)
        ids = dict(zip(table["relpath"], table["id"], strict=True))
        if set(old_scan["relpath"]) <= set(ids):
            return ids
    overrides_path = _source(private, OVERRIDES_FILE)
    overrides: dict[str, str] = {}
    if overrides_path.is_file():
        frame = pd.read_parquet(overrides_path)
        overrides = dict(zip(frame["relpath"], frame["id"], strict=True))
    rels = list(old_scan["relpath"])
    return dict(zip(rels, assign_ids(rels, load_or_create_salt(private), overrides), strict=True))


def _seed_staging(private: Path, staging: Path) -> None:
    """Seed the staging cache with the old rows and any live scan rows (unchanged files are not re-read)."""
    if staging.is_file():
        return
    frames = [
        pd.read_parquet(p)
        for p in (_source(private, "scan.parquet"), private / "scan.parquet")
        if p.is_file()
    ]
    if frames:
        merged = pd.concat(frames, ignore_index=True).drop_duplicates("relpath", keep="last")
        merged.to_parquet(ensure_writable(staging), index=False)


def _read_denylist(path: Path) -> list[str]:
    if not path.is_file():
        return []
    lines = path.read_text(encoding="utf-8").splitlines()
    return [ln.strip() for ln in lines if ln.strip() and not ln.startswith("#")]


def _write_report(result: MatchResult, matched_paths: dict[str, str]) -> None:
    """Private report with real paths for review by hand (git-ignored)."""
    docs = private_docs_dir()
    docs.mkdir(parents=True, exist_ok=True)
    lines = ["# Library migration (private, never commit)", "", result.counts(), ""]
    for title, paths in (
        ("Ambiguous, new id (new side)", result.ambiguous_paths),
        ("Ambiguous (old side, not matched)", result.ambiguous_old_paths),
        ("New files", result.new_paths),
        ("Missing files", result.missing_paths),
    ):
        lines += [f"## {title} ({len(paths)})", "", *[f"- {p}" for p in paths], ""]
    lines += [f"## Moved (old path to new path), {len(matched_paths)} total", ""]
    lines += [f"- {a} => {b}" for a, b in sorted(matched_paths.items()) if a != b]
    ensure_writable(docs / REPORT).write_text("\n".join(lines) + "\n", encoding="utf-8")


def _run_migrate(workers: int) -> int:
    """Re-scan the configured root read-only and keep the old ids for moved files.

    Returns
    -------
    int
        Exit code: 0 on success, 2 when the root, the previous scan or the private directory is unusable.
    """
    root = library_root()
    if root is None or not root.is_dir():
        LOG.error("library root is not configured or not a directory")
        return 2
    private, docs = private_dir(), private_docs_dir()
    if is_inside_library(private) or is_inside_library(docs):
        LOG.error("a private output directory lies inside the read-only library: refusing to write")
        return 2
    old_path = _source(private, "scan.parquet")
    if not old_path.is_file():
        LOG.error("no previous scan: run `kicklab scan` on the old layout first")
        return 2
    start = time.monotonic()
    old_scan = pd.read_parquet(old_path)
    old_ids = _old_ids(private, old_scan)
    for name in BACKED_UP:
        _backup(private / name)
    staging = private / STAGING
    _seed_staging(private, staging)
    result = scan_library(root, staging, workers=workers)
    new = result.table
    sizes = dict(zip(new["relpath"], new["size"], strict=True))

    def hash_fn(rel: str, kind: str) -> str:
        path = fs_path(root / rel)
        return full_hash(path) if kind == "full" else edge_hash(path, int(sizes[rel]))

    match = match_files(old_scan, old_ids, new, hash_fn)
    salt = load_or_create_salt(private)
    overrides = dict(match.overrides)
    unmatched = [r for r in new["relpath"] if r not in overrides]
    overrides.update(fresh_ids(unmatched, set(old_ids.values()), salt))
    write_id_overrides(overrides, private)
    by_id = {ident: rel for rel, ident in old_ids.items()}
    moved = {by_id[ident]: rel for rel, ident in match.overrides.items()}
    labels_path = _source(private, LABEL_PATHS_FILE)
    old_labels: dict[str, str] = {}
    if labels_path.is_file():
        frame = pd.read_parquet(labels_path)
        old_labels = dict(zip(frame["relpath"], frame["label_path"], strict=True))
    write_label_paths(label_paths_for(moved, old_labels), private)
    id_map(new["relpath"], salt, overrides).to_parquet(
        ensure_writable(private / "id_map.parquet"), index=False
    )
    from kicklab.cli import _generic_words

    names = build_denylist(new["relpath"], _generic_words())
    kept = _read_denylist(_source(private, "privacy_denylist.txt"))
    write_denylist(sorted(set(names) | set(kept), key=str.lower), private / "privacy_denylist.txt")
    ensure_writable(private / "scan_other_files.json").write_text(
        json.dumps(result.other_files), encoding="utf-8"
    )
    _write_report(match, moved)
    os.replace(ensure_writable(staging), ensure_writable(private / "scan.parquet"))
    LOG.info(
        "migrated in %.0f s: %d old files, %d new files; %s; classify next to refresh labels",
        time.monotonic() - start,
        len(old_scan),
        len(new),
        match.counts(),
    )
    return 0


def run_migrate(workers: int = 16) -> int:
    """Run :func:`_run_migrate`; a write that would land inside the library exits 2 (message has no path)."""
    try:
        return _run_migrate(workers)
    except LibraryWriteError:
        LOG.error("refusing to write inside the read-only reference library")
        return 2
