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


def test_library_root_from_private_file(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> None:
    private = tmp_path / "data" / "private"
    private.mkdir(parents=True)
    root = tmp_path / "Bibliothèque [x]"
    (private / "library_root.txt").write_text(f"{root}\n", encoding="utf-8")
    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(private))
    assert config.library_root() == root


def test_library_root_env_wins_over_file(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> None:
    (tmp_path / "library_root.txt").write_text("from_file", encoding="utf-8")
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(tmp_path))
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(tmp_path / "from_env"))
    assert config.library_root() == tmp_path / "from_env"


@pytest.mark.parametrize("content", [None, "", "  \n"])
def test_library_root_unset_is_none(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path, content: str | None
) -> None:
    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(tmp_path))
    if content is not None:
        (tmp_path / "library_root.txt").write_text(content, encoding="utf-8")
    assert config.library_root() is None
    assert not config.is_inside_library(tmp_path / "x")


def test_cli_info_runs(monkeypatch: pytest.MonkeyPatch) -> None:
    from kicklab.cli import main

    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    assert main(["info"]) == 0
