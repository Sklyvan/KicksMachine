"""Tests for kicklab.config."""

from pathlib import Path

import pytest

from kicklab import config


def test_library_root_from_env(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> None:
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(tmp_path))
    assert config.library_root() == tmp_path


def test_is_inside_library(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> None:
    lib = tmp_path / "lib [x] ñ"
    (lib / "pack").mkdir(parents=True)
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(lib))
    assert config.is_inside_library(lib / "pack" / "a.wav")
    assert not config.is_inside_library(tmp_path / "elsewhere.wav")


def test_cli_info_runs(monkeypatch: pytest.MonkeyPatch) -> None:
    from kicklab.cli import main

    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    assert main(["info"]) == 0
