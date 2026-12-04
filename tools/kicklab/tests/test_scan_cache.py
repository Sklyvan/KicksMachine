"""P2-ANA-002: scan cache, resume and deterministic parquet (synthetic libraries only)."""

from __future__ import annotations

from collections.abc import Callable
from pathlib import Path
from typing import Any

import pandas as pd
import pytest

from kicklab import scan
from kicklab.tests.conftest import write_wav


class InterruptedScanError(Exception):
    """Stands in for a kill between two checkpoints."""


def _library(tmp_path: Path, count: int = 7) -> Path:
    root = tmp_path / "lib"
    for i in range(count):
        write_wav(root / f"pack{i % 3}" / f"Kick {i:02d}.wav", seconds=0.05 + 0.01 * i, seed=i)
    write_wav(root / "pack0" / "dup.wav", seconds=0.05, seed=0)  # same content as Kick 00
    return root


def _counting(monkeypatch: pytest.MonkeyPatch, name: str) -> list[int]:
    calls: list[int] = []
    original: Callable[..., Any] = getattr(scan, name)

    def wrapper(*args: Any, **kwargs: Any) -> Any:
        calls.append(1)
        return original(*args, **kwargs)

    monkeypatch.setattr(scan, name, wrapper)
    return calls


def test_second_scan_calls_no_readers(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    root, cache = _library(tmp_path), tmp_path / "scan.parquet"
    info, edge, full = (_counting(monkeypatch, n) for n in ("read_audio_info", "edge_hash", "full_hash"))
    scan.scan_library(root, cache, workers=2)
    assert len(info) == 8 and len(edge) == 8 and len(full) >= 2
    for calls in (info, edge, full):
        calls.clear()
    second = scan.scan_library(root, cache, workers=2)
    assert (len(info), len(edge), len(full)) == (0, 0, 0)
    assert (second.reused, second.read) == (8, 0)


def test_interrupted_scan_resumes_to_identical_parquet(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    root = _library(tmp_path)
    clean = tmp_path / "clean.parquet"
    scan.scan_library(root, clean, workers=2)

    monkeypatch.setattr(scan, "CHECKPOINT_EVERY", 2)
    cache = tmp_path / "resumed.parquet"
    real_save = scan._save
    saves: list[int] = []

    def dying_save(rows: list[dict[str, Any]], path: Path) -> None:
        saves.append(len(rows))
        if len(saves) == 2:  # the process dies right after the first checkpoint reached the disk
            raise InterruptedScanError
        real_save(rows, path)

    monkeypatch.setattr(scan, "_save", dying_save)
    with pytest.raises(InterruptedScanError):
        scan.scan_library(root, cache, workers=2)
    assert len(pd.read_parquet(cache)) == 2  # the checkpoint survived

    monkeypatch.setattr(scan, "_save", real_save)
    info = _counting(monkeypatch, "read_audio_info")
    resumed = scan.scan_library(root, cache, workers=2)
    assert (resumed.reused, resumed.read, len(info)) == (2, 6, 6)  # only the missing files are read
    pd.testing.assert_frame_equal(pd.read_parquet(cache), pd.read_parquet(clean))
    pd.testing.assert_frame_equal(resumed.table, pd.read_parquet(cache))


def test_saved_parquet_is_sorted_whatever_the_run_history(tmp_path: Path) -> None:
    """D-023 item 1: read-back equals an uninterrupted run, including row order and dtypes."""
    root, cache = _library(tmp_path), tmp_path / "scan.parquet"
    scan.scan_library(root, cache, workers=2)
    write_wav(root / "pack1" / "Kick 01.wav", seconds=0.3, seed=99)  # re-read rows used to go last
    write_wav(root / "pack2" / "Kick 99.wav", seed=98)
    scan.scan_library(root, cache, workers=2)
    fresh = tmp_path / "fresh.parquet"
    scan.scan_library(root, fresh, workers=2)
    saved = pd.read_parquet(cache)
    assert list(saved["relpath"]) == sorted(saved["relpath"])
    pd.testing.assert_frame_equal(saved, pd.read_parquet(fresh))
    assert (saved.dtypes == pd.read_parquet(fresh).dtypes).all()


def test_deleted_file_leaves_cache(tmp_path: Path) -> None:
    root, cache = _library(tmp_path), tmp_path / "scan.parquet"
    scan.scan_library(root, cache, workers=2)
    (root / "pack1" / "Kick 01.wav").unlink()
    res = scan.scan_library(root, cache, workers=2)
    saved = pd.read_parquet(cache)
    assert len(saved) == len(res.table) == 7
    assert "pack1/Kick 01.wav" not in set(saved["relpath"])
    assert (res.reused, res.read) == (7, 0)


@pytest.mark.parametrize("junk", [b"", b"PAR1 not really parquet", bytes(range(256)) * 40])
def test_corrupt_cache_triggers_full_rescan(tmp_path: Path, junk: bytes) -> None:
    root, cache = _library(tmp_path), tmp_path / "scan.parquet"
    cache.write_bytes(junk)
    res = scan.scan_library(root, cache, workers=2)
    assert (res.reused, res.read) == (0, 8)
    assert len(pd.read_parquet(cache)) == 8
