"""Tests for kicklab.scan using synthetic temp libraries (no real data)."""

from __future__ import annotations

from pathlib import Path

import numpy as np
import pandas as pd
import soundfile as sf

from kicklab import scan
from kicklab.anon import assign_ids, build_denylist, is_distinctive, make_id


def _wav(path: Path, seconds: float = 0.1, sr: int = 44100, subtype: str = "PCM_16", seed: int = 0) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(seed)
    sf.write(path, rng.uniform(-0.5, 0.5, int(sr * seconds)), sr, subtype=subtype)


def _library(tmp_path: Path) -> Path:
    root = tmp_path / "lib"
    _wav(root / "Pack [One] & Co" / "Kick Zaag 01.wav", seed=1)
    _wav(root / "Pack [One] & Co" / "Kick éà café.wav", sr=48000, subtype="PCM_24", seed=2)
    _wav(root / "Other" / "copy.wav", seed=1)  # identical content to the first file
    (root / "Other" / "notes.txt").write_text("x", encoding="utf-8")
    (root / "Other" / "broken.wav").write_bytes(b"not audio at all")
    return root


def test_scan_records_metadata_and_errors(tmp_path: Path) -> None:
    root = _library(tmp_path)
    res = scan.scan_library(root, tmp_path / "scan.parquet", workers=2)
    table = res.table.set_index("relpath")
    assert len(table) == 4
    row = table.loc["Pack [One] & Co/Kick éà café.wav"]
    assert (row.samplerate, row.bit_depth, row.channels) == (48000, 24, 1)
    assert abs(row.duration - 0.1) < 1e-3
    assert table.loc["Other/broken.wav", "error"].startswith("decode")
    assert res.other_files[".txt"] == 1


def test_identical_files_share_full_hash(tmp_path: Path) -> None:
    root = _library(tmp_path)
    table = scan.scan_library(root, tmp_path / "scan.parquet", workers=2).table.set_index("relpath")
    a, b = table.loc["Pack [One] & Co/Kick Zaag 01.wav"], table.loc["Other/copy.wav"]
    assert a.hash == b.hash and a.hash_kind == "full"
    assert table.loc["Pack [One] & Co/Kick éà café.wav", "hash_kind"] == "edge"


def test_cache_reuse_and_change_detection(tmp_path: Path) -> None:
    root = _library(tmp_path)
    cache = tmp_path / "scan.parquet"
    first = scan.scan_library(root, cache, workers=2)
    assert (first.reused, first.read) == (0, 4)
    second = scan.scan_library(root, cache, workers=2)
    assert (second.reused, second.read) == (4, 0)
    _wav(root / "Other" / "copy.wav", seconds=0.2, seed=5)
    third = scan.scan_library(root, cache, workers=2)
    assert (third.reused, third.read) == (3, 1)
    assert pd.read_parquet(cache).shape[0] == 4


def test_scan_never_modifies_library(tmp_path: Path) -> None:
    root = _library(tmp_path)
    before = sorted((str(p.relative_to(root)), p.stat().st_mtime_ns) for p in root.rglob("*"))
    scan.scan_library(root, tmp_path / "scan.parquet", workers=2)
    after = sorted((str(p.relative_to(root)), p.stat().st_mtime_ns) for p in root.rglob("*"))
    assert before == after


def test_long_path_is_scanned(tmp_path: Path) -> None:
    root = tmp_path / "lib"
    deep = root.joinpath(*["d" * 40] * 8)
    assert len(str(deep)) > 300
    # No silent return: a file system that refuses the long path fails this test (P0-ANA-002 gap 2).
    _wav(Path(scan.fs_path(deep / "kick.wav")))
    table = scan.scan_library(root, tmp_path / "scan.parquet", workers=1).table
    assert len(table) == 1 and table.iloc[0]["error"] == ""
    assert table.iloc[0]["relpath"].count("/") == 8


def test_ids_are_stable_salted_and_unique() -> None:
    assert make_id("a/b.wav", "s1") == make_id("a/b.wav", "s1")
    assert make_id("a/b.wav", "s1") != make_id("a/b.wav", "s2")
    ids = assign_ids([f"p/{i}.wav" for i in range(2000)], "salt")
    assert len(set(ids)) == 2000 and all(i.startswith("ref_") for i in ids)


def test_denylist_skips_generic_names() -> None:
    generic = frozenset({"kick", "kicks", "hardstyle"})
    assert not is_distinctive("Hardstyle Kicks", generic)
    assert not is_distinctive("Vol 1", generic)
    assert not is_distinctive("Atmospheres", generic)
    assert not is_distinctive("Stage 1", generic, min_len=4)
    assert is_distinctive("Zorbo Stage 2", generic, min_len=4)
    assert is_distinctive("DarkWolfBeats", generic)
    assert is_distinctive("Zorbo Beats Kicks", generic)
    names = build_denylist(
        ["Zorbo Beats Kicks/Kick 01.wav", "Hardstyle Kicks/Kick 02.wav"], ["kick", "kicks", "hardstyle"]
    )
    assert names == ["Zorbo Beats Kicks"]
