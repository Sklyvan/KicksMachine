"""Shared fixtures: synthetic libraries and a private-dir layout inside ``tmp_path``.

Tests marked ``slow`` (full probe grids, minutes of run time) run only with ``KICKLAB_RUN_SLOW=1``;
each slow grid has a representative subset in the default run.
"""

from __future__ import annotations

import os
import shutil
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf

RUN_SLOW_ENV = "KICKLAB_RUN_SLOW"

# Every pytest process (each pytest-xdist worker too) gets its own numba cache: processes that fill
# one cache together can damage it for good (D-558). numba reads the variable when it is imported.
assert "numba" not in sys.modules, "numba was imported before its cache folder was set"
NUMBA_CACHE = tempfile.mkdtemp(prefix="kicklab_tests_numba_")
os.environ["NUMBA_CACHE_DIR"] = NUMBA_CACHE


def pytest_unconfigure() -> None:
    """Remove this process's numba cache."""
    shutil.rmtree(NUMBA_CACHE, ignore_errors=True)


def pytest_configure(config: pytest.Config) -> None:
    """Register the ``slow`` marker."""
    config.addinivalue_line("markers", f"slow: full probe grid, runs only with {RUN_SLOW_ENV}=1")


def pytest_collection_modifyitems(config: pytest.Config, items: list[pytest.Item]) -> None:
    """Leave ``slow`` tests out of the default run unless ``KICKLAB_RUN_SLOW=1``."""
    if os.environ.get(RUN_SLOW_ENV) == "1":
        return
    wait = pytest.mark.skip(reason=f"slow grid: set {RUN_SLOW_ENV}=1 to run it")
    for item in items:
        if "slow" in item.keywords:
            item.add_marker(wait)


def write_wav(
    path: Path, seconds: float = 0.1, sr: int = 44100, subtype: str = "PCM_16", seed: int = 0
) -> None:
    """Write a short synthetic noise file (never real audio)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(seed)
    sf.write(path, rng.uniform(-0.5, 0.5, int(sr * seconds)), sr, subtype=subtype)


@dataclass(frozen=True)
class Layout:
    """A tmp checkout: library, private data dir and private docs dir (all synthetic)."""

    root: Path
    private: Path
    docs: Path


@pytest.fixture
def layout(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> Layout:
    """Point the kicklab environment at a synthetic library and a private dir outside it."""
    root = tmp_path / "lib"
    root.mkdir()
    private = tmp_path / "checkout" / "data" / "private"
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(root))
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(private))
    return Layout(root=root, private=private, docs=tmp_path / "checkout" / "docs" / "private")


@pytest.fixture
def small_library(layout: Layout) -> Layout:
    """A small kick library with a duplicate, a broken file and a non-audio file."""
    root = layout.root
    write_wav(root / "Pack [One] & Co" / "Kick Zaag 01.wav", seed=1)
    write_wav(root / "Pack [One] & Co" / "Kick éà café.wav", sr=48000, subtype="PCM_24", seed=2)
    write_wav(root / "Pack [One] & Co" / "Snare 01.wav", seed=3)
    write_wav(root / "Other" / "copy.wav", seed=1)
    write_wav(root / "Other" / "Zaag 03.wav", seed=4)
    (root / "Other" / "notes.txt").write_text("x", encoding="utf-8")
    (root / "Other" / "broken.wav").write_bytes(b"not audio at all")
    return layout
