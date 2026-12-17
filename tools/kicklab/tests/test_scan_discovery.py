"""P2-ANA-001 and P0-ANA-002: discovery, metadata and path safety (synthetic libraries only)."""

from __future__ import annotations

import logging
import re
import unicodedata
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf

from kicklab import scan
from kicklab.tests.conftest import write_wav

FORMATS = {
    ".wav": "WAV",
    ".aif": "AIFF",
    ".aiff": "AIFF",
    ".flac": "FLAC",
    ".mp3": "MP3",
    ".ogg": "OGG",
}


def _write_format(path: Path, fmt: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    data = np.random.default_rng(len(path.name)).uniform(-0.5, 0.5, 4410)
    sf.write(path, data, 44100, format=fmt)


def test_discovers_all_six_extensions(tmp_path: Path) -> None:
    root = tmp_path / "lib"
    for ext, fmt in FORMATS.items():
        _write_format(root / "Pack" / f"Kick{ext}", fmt)
        _write_format(root / "Pack" / f"UPPER{ext.upper()}", fmt)  # extension case is ignored
    (root / "Pack" / "readme.txt").write_text("x", encoding="utf-8")
    (root / "Pack" / "noext").write_bytes(b"x")
    res = scan.scan_library(root, tmp_path / "scan.parquet", workers=2)
    table = res.table
    assert len(table) == 12 and (table["error"] == "").all()
    assert set(table["ext"]) == set(FORMATS)
    assert (table["samplerate"] == 44100).all() and (table["channels"] == 1).all()
    assert ((table["duration"] - 0.1).abs() < 2e-3).all()
    assert res.other_files == {".txt": 1, "(none)": 1}


def test_row_has_size_mtime_hash(tmp_path: Path) -> None:
    root = tmp_path / "lib"
    write_wav(root / "Pack" / "Kick 01.wav", seed=1)
    write_wav(root / "Pack" / "Kick 02.wav", seed=2, seconds=0.5)
    table = scan.scan_library(root, tmp_path / "scan.parquet", workers=1).table
    for row in table.itertuples():
        st = (root / row.relpath).stat()
        assert row.size == st.st_size and row.mtime_ns == st.st_mtime_ns
        assert re.fullmatch(r"[0-9a-f]{32}", row.hash)
        assert row.hash_kind == "edge"
        assert row.frames > 0 and row.bit_depth == 16


def test_accents_and_brackets_in_one_name(tmp_path: Path) -> None:
    root = tmp_path / "lib"
    folder = "Árbol [Pack] & Co (ñ) #1"
    name = "Kick [Zaag] éàü ñ #1 (café).wav"
    write_wav(root / folder / name, sr=48000, subtype="PCM_24", seed=3)
    table = scan.scan_library(root, tmp_path / "scan.parquet", workers=1).table
    assert len(table) == 1
    row = table.iloc[0]
    assert unicodedata.normalize("NFC", row.relpath) == unicodedata.normalize("NFC", f"{folder}/{name}")
    assert (row.error, row.samplerate, row.bit_depth) == ("", 48000, 24)


def test_permission_denied_file_is_reported(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    root = tmp_path / "lib"
    for i in range(3):
        write_wav(root / "Pack" / f"Kick {i}.wav", seed=i)
    real_edge = scan.edge_hash

    def edge_hash(path: str, size: int) -> str:
        if path.endswith("Kick 1.wav"):
            raise PermissionError(13, "denied")
        return real_edge(path, size)

    monkeypatch.setattr(scan, "edge_hash", edge_hash)
    with caplog.at_level(logging.WARNING, logger="kicklab.scan"):
        table = scan.scan_library(root, tmp_path / "scan.parquet", workers=2).table.set_index("relpath")
    assert table.loc["Pack/Kick 1.wav", "error"] == "open: PermissionError"
    assert (table.drop(index="Pack/Kick 1.wav")["error"] == "").all()
    warnings = [r for r in caplog.records if r.levelno == logging.WARNING]
    assert len(warnings) == 1
    assert "PermissionError" in warnings[0].getMessage()
    assert "Kick" not in caplog.text and "Pack" not in caplog.text  # names never reach the log


def test_undecodable_file_logs_one_warning_with_the_exception_type_only(
    tmp_path: Path, caplog: pytest.LogCaptureFixture
) -> None:
    root = tmp_path / "lib"
    write_wav(root / "Pack" / "ok.wav")
    (root / "Pack" / "secretname.wav").write_bytes(b"not audio at all")
    with caplog.at_level(logging.WARNING, logger="kicklab.scan"):
        table = scan.scan_library(root, tmp_path / "scan.parquet", workers=1).table.set_index("relpath")
    assert table.loc["Pack/secretname.wav", "error"].startswith("decode: ")
    warnings = [r for r in caplog.records if r.levelno == logging.WARNING]
    assert len(warnings) == 1 and "secretname" not in caplog.text
