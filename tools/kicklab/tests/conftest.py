"""Shared fixtures: synthetic libraries and a private-dir layout inside ``tmp_path``."""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf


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
