"""Library scan: walk the read-only library, read audio headers and hash contents.

The library is only ever opened for reading. Results are cached in ``scan.parquet``
keyed by (relative path, size, mtime) so a re-run reads only new or changed files.
"""

from __future__ import annotations

import hashlib
import logging
import os
import sys
from collections import Counter
from collections.abc import Iterator
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

import pandas as pd
import soundfile as sf

from kicklab.config import ensure_writable

LOG = logging.getLogger("kicklab.scan")

AUDIO_EXTENSIONS = frozenset({".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg"})
CHECKPOINT_EVERY = 4000
EDGE_BYTES = 65536
FULL_HASH_CHUNK = 1 << 20
COLUMNS = [
    "relpath",
    "size",
    "mtime_ns",
    "ext",
    "samplerate",
    "bit_depth",
    "channels",
    "frames",
    "duration",
    "hash",
    "hash_kind",
    "error",
]
_BITS = {"PCM_S8": 8, "PCM_U8": 8, "PCM_16": 16, "PCM_24": 24, "PCM_32": 32, "FLOAT": 32, "DOUBLE": 64}


@dataclass
class ScanResult:
    """Outcome of a scan run."""

    table: pd.DataFrame
    other_files: Counter[str] = field(default_factory=Counter)
    reused: int = 0
    read: int = 0


def fs_path(path: Path | str) -> str:
    """Return a path string that also works beyond 260 characters on Windows."""
    text = os.path.abspath(str(path))
    if sys.platform == "win32" and not text.startswith("\\\\?\\"):
        if text.startswith("\\\\"):
            return "\\\\?\\UNC\\" + text[2:]
        return "\\\\?\\" + text
    return text


def walk_files(root: Path) -> Iterator[tuple[str, int, int, str]]:
    """Yield ``(relpath, size, mtime_ns, ext)`` for every file below ``root`` (forward slashes)."""
    base = fs_path(root)
    stack: list[tuple[str, str]] = [(base, "")]
    while stack:
        directory, prefix = stack.pop()
        try:
            with os.scandir(directory) as it:
                entries = list(it)
        except OSError as exc:
            LOG.warning("cannot list a directory: %s", type(exc).__name__)
            continue
        for entry in sorted(entries, key=lambda e: e.name):
            rel = prefix + entry.name
            try:
                if entry.is_dir(follow_symlinks=False):
                    stack.append((entry.path, rel + "/"))
                elif entry.is_file(follow_symlinks=False):
                    st = entry.stat()
                    yield rel, st.st_size, st.st_mtime_ns, os.path.splitext(entry.name)[1].lower()
            except OSError as exc:
                LOG.warning("cannot stat an entry: %s", type(exc).__name__)


def edge_hash(path: str, size: int) -> str:
    """Cheap hash over size, the first and the last ``EDGE_BYTES`` of a file."""
    h = hashlib.blake2b(digest_size=16)
    h.update(str(size).encode())
    with open(path, "rb") as fh:
        h.update(fh.read(EDGE_BYTES))
        if size > 2 * EDGE_BYTES:
            fh.seek(-EDGE_BYTES, os.SEEK_END)
            h.update(fh.read(EDGE_BYTES))
    return h.hexdigest()


def full_hash(path: str) -> str:
    """Hash the full contents of a file (read-only, streamed)."""
    h = hashlib.blake2b(digest_size=16)
    with open(path, "rb") as fh:
        while chunk := fh.read(FULL_HASH_CHUNK):
            h.update(chunk)
    return h.hexdigest()


def read_audio_info(path: str) -> dict[str, Any]:
    """Return sample rate, bit depth, channels, frames and duration (headers only)."""
    with open(path, "rb") as fh:
        info = sf.info(fh)
    return {
        "samplerate": int(info.samplerate),
        "bit_depth": _BITS.get(info.subtype, 0),
        "channels": int(info.channels),
        "frames": int(info.frames),
        "duration": float(info.duration),
    }


def inspect_file(root: Path, relpath: str, size: int, mtime_ns: int, ext: str) -> dict[str, Any]:
    """Build one scan row for a file; never raises."""
    row: dict[str, Any] = {
        "relpath": relpath,
        "size": size,
        "mtime_ns": mtime_ns,
        "ext": ext,
        "samplerate": 0,
        "bit_depth": 0,
        "channels": 0,
        "frames": 0,
        "duration": 0.0,
        "hash": "",
        "hash_kind": "",
        "error": "",
    }
    path = fs_path(root / relpath)
    try:
        row["hash"], row["hash_kind"] = edge_hash(path, size), "edge"
    except OSError as exc:
        row["error"] = f"open: {type(exc).__name__}"
        LOG.warning("unreadable file (%s)", row["error"])
        return row
    try:
        row.update(read_audio_info(path))
    except (sf.LibsndfileError, RuntimeError, ValueError, OSError) as exc:
        row["error"] = f"decode: {type(exc).__name__}"
        LOG.warning("unreadable file (%s)", row["error"])
    return row


def _load_cache(path: Path) -> dict[str, dict[str, Any]]:
    if not path.is_file():
        return {}
    try:
        frame = pd.read_parquet(path)
    except (OSError, ValueError) as exc:
        LOG.warning("ignoring unreadable cache: %s", type(exc).__name__)
        return {}
    return {r["relpath"]: r for r in frame.to_dict("records")}


def _save(rows: list[dict[str, Any]], path: Path) -> None:
    """Write the cache sorted by relpath (so read-back is independent of run history), atomically."""
    ensure_writable(path)
    frame = pd.DataFrame(rows, columns=COLUMNS).sort_values("relpath", ignore_index=True)
    tmp = path.with_suffix(".tmp")
    frame.to_parquet(tmp, index=False)
    os.replace(tmp, path)


def _run_pool(func: Any, jobs: list[Any], workers: int, on_chunk: Any) -> list[Any]:
    """Map ``func`` over ``jobs`` in chunks, calling ``on_chunk(results_so_far)`` after each chunk."""
    results: list[Any] = []
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for start in range(0, len(jobs), CHECKPOINT_EVERY):
            results.extend(pool.map(func, jobs[start : start + CHECKPOINT_EVERY]))
            on_chunk(results)
            LOG.info("processed %d / %d", len(results), len(jobs))
    return results


def _upgrade_hashes(root: Path, rows: dict[str, dict[str, Any]], workers: int, checkpoint: Any) -> None:
    """Full-hash files whose size collides with another readable file."""
    by_size: dict[int, list[str]] = {}
    for rel, row in rows.items():
        if row["hash"]:
            by_size.setdefault(int(row["size"]), []).append(rel)
    todo = [
        r for group in by_size.values() if len(group) > 1 for r in group if rows[r]["hash_kind"] != "full"
    ]
    LOG.info("full-hashing %d files with colliding sizes", len(todo))

    def work(rel: str) -> tuple[str, str]:
        try:
            return rel, full_hash(fs_path(root / rel))
        except OSError as exc:
            return rel, f"!{type(exc).__name__}"

    def apply(done: list[tuple[str, str]]) -> None:
        for rel, digest in done:
            if digest.startswith("!"):
                rows[rel]["error"] = rows[rel]["error"] or f"hash: {digest[1:]}"
                LOG.warning("unreadable file (hash: %s)", digest[1:])
            else:
                rows[rel]["hash"], rows[rel]["hash_kind"] = digest, "full"
        checkpoint()

    _run_pool(work, todo, workers, lambda results: apply(results[-CHECKPOINT_EVERY:]))


def scan_library(root: Path, cache_path: Path, workers: int = 16) -> ScanResult:
    """Scan ``root`` read-only and (re)write ``cache_path``.

    Parameters
    ----------
    root : Path
        Library root; opened for reading only.
    cache_path : Path
        Parquet cache, outside the library. Only changed files are re-read.
    workers : int
        Thread-pool size for I/O.

    Returns
    -------
    ScanResult
        Final table plus counts of non-audio extensions and cache statistics.
    """
    cache = _load_cache(cache_path)
    rows: dict[str, dict[str, Any]] = {}
    jobs: list[tuple[str, int, int, str]] = []
    other: Counter[str] = Counter()
    result = ScanResult(table=pd.DataFrame(columns=COLUMNS))
    for rel, size, mtime_ns, ext in walk_files(root):
        if ext not in AUDIO_EXTENSIONS:
            other[ext or "(none)"] += 1
            continue
        old = cache.get(rel)
        if old is not None and old["size"] == size and old["mtime_ns"] == mtime_ns:
            rows[rel] = {k: old[k] for k in COLUMNS}
        else:
            jobs.append((rel, size, mtime_ns, ext))
    result.reused, result.read = len(rows), len(jobs)
    LOG.info("%d audio files cached, %d to read", len(rows), len(jobs))

    def checkpoint() -> None:
        _save(list(rows.values()), cache_path)

    def on_chunk(results: list[dict[str, Any]]) -> None:
        for row in results[-CHECKPOINT_EVERY:]:
            rows[row["relpath"]] = row
        checkpoint()

    _run_pool(lambda j: inspect_file(root, *j), jobs, workers, on_chunk)
    _upgrade_hashes(root, rows, workers, checkpoint)
    checkpoint()
    result.table = pd.DataFrame(list(rows.values()), columns=COLUMNS).sort_values(
        "relpath", ignore_index=True
    )
    result.other_files = other
    return result
