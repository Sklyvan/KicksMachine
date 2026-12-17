"""P2-PRV-001: the library is read-only. Synthetic library in ``tmp_path``, never the real one."""

from __future__ import annotations

import builtins
import hashlib
import io
import os
import pathlib
from collections.abc import Callable
from pathlib import Path
from typing import Any

import pytest

from kicklab import anon, scan
from kicklab.cli import main
from kicklab.config import LibraryWriteError, ensure_writable
from kicklab.tests.conftest import Layout

WRITE_FLAGS = os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_APPEND | os.O_TRUNC


def _plain(path: Any) -> str:
    text = os.fsdecode(path) if isinstance(path, (str, bytes, os.PathLike)) else ""
    return os.path.normcase(os.path.abspath(text.removeprefix("\\\\?\\")))


class WriteSpy:
    """Records every write-like call that targets a path below ``root``."""

    def __init__(self, root: Path) -> None:
        self.root = _plain(root)
        self.calls: list[str] = []

    def under(self, *paths: Any) -> bool:
        for p in paths:
            if isinstance(p, int) or p is None:
                continue
            plain = _plain(p)
            if plain == self.root or plain.startswith(self.root + os.sep):
                return True
        return False

    def wrap(self, label: str, func: Callable[..., Any], check: Callable[..., bool]) -> Callable[..., Any]:
        def inner(*args: Any, **kwargs: Any) -> Any:
            if check(*args, **kwargs):
                self.calls.append(label)
            return func(*args, **kwargs)

        return inner


def _install(spy: WriteSpy, monkeypatch: pytest.MonkeyPatch) -> None:
    def open_mode(file: Any = None, mode: str = "r", *_a: Any, **_k: Any) -> bool:
        return spy.under(file) and any(c in mode for c in "wax+")

    def os_open(path: Any, flags: int = 0, *_a: Any, **_k: Any) -> bool:
        return spy.under(path) and bool(flags & WRITE_FLAGS)

    def any_path(*args: Any, **_k: Any) -> bool:
        return spy.under(*args[:2])

    for owner, name, check in [
        (builtins, "open", open_mode),
        (io, "open", open_mode),
        (os, "open", os_open),
        (os, "replace", any_path),
        (os, "rename", any_path),
        (os, "remove", any_path),
        (os, "unlink", any_path),
        (os, "rmdir", any_path),
        (os, "mkdir", any_path),
        (os, "utime", any_path),
        (os, "truncate", any_path),
    ]:
        monkeypatch.setattr(owner, name, spy.wrap(f"{owner.__name__}.{name}", getattr(owner, name), check))
    for name in ("write_text", "write_bytes", "mkdir", "unlink", "touch", "rename", "replace", "rmdir"):
        original = getattr(pathlib.Path, name)

        def method(self: Path, *a: Any, _o: Callable[..., Any] = original, _n: str = name, **k: Any) -> Any:
            if spy.under(self):
                spy.calls.append(f"Path.{_n}")
            return _o(self, *a, **k)

        monkeypatch.setattr(pathlib.Path, name, method)


def _snapshot(root: Path) -> dict[str, tuple[str, int, int, str]]:
    out: dict[str, tuple[str, int, int, str]] = {}
    for p in [root, *sorted(root.rglob("*"))]:
        st = p.stat()
        if p.is_file():
            out[str(p.relative_to(root))] = (
                "f",
                st.st_size,
                st.st_mtime_ns,
                hashlib.sha256(p.read_bytes()).hexdigest(),
            )
        else:
            out[str(p.relative_to(root))] = ("d", 0, st.st_mtime_ns, "")
    return out


def test_spy_detects_a_write_under_the_root(layout: Layout, monkeypatch: pytest.MonkeyPatch) -> None:
    """Guard against a vacuous spy: deliberate writes below the root are all recorded."""
    spy = WriteSpy(layout.root)
    _install(spy, monkeypatch)
    (layout.root / "a.txt").write_text("x", encoding="utf-8")
    with open(layout.root / "b.txt", "w", encoding="utf-8") as fh:
        fh.write("y")
    os.mkdir(layout.root / "sub")
    os.replace(layout.root / "b.txt", layout.root / "c.txt")
    (layout.root / "c.txt").unlink()
    assert len(spy.calls) >= 5
    with open(layout.root / "a.txt", "rb") as fh:  # a read is not a write
        fh.read()
    assert len(spy.calls) >= 5 and not any("read" in c for c in spy.calls)


def test_scan_and_classify_make_no_write_call_under_library(
    small_library: Layout, monkeypatch: pytest.MonkeyPatch
) -> None:
    spy = WriteSpy(small_library.root)
    _install(spy, monkeypatch)
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    assert spy.calls == []
    assert (small_library.private / "scan.parquet").is_file()
    assert (small_library.docs / "01_library_report.md").is_file()


def test_library_tree_unchanged_after_scan_and_classify(small_library: Layout) -> None:
    before = _snapshot(small_library.root)
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    assert main(["scan"]) == 0  # warm run too
    assert _snapshot(small_library.root) == before


def test_private_dir_inside_library_is_refused(
    small_library: Layout, monkeypatch: pytest.MonkeyPatch
) -> None:
    inside = small_library.root / "data" / "private"
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(inside))
    before = _snapshot(small_library.root)
    assert main(["scan"]) != 0
    assert main(["classify"]) != 0
    assert _snapshot(small_library.root) == before
    assert not inside.exists()


def test_docs_dir_inside_library_is_refused(small_library: Layout, monkeypatch: pytest.MonkeyPatch) -> None:
    """The private dir is fine but its docs sibling would land in the library."""
    root = small_library.root
    assert main(["scan"]) == 0
    before = _snapshot(root)
    monkeypatch.setattr("kicklab.cli.private_docs_dir", lambda: root / "docs" / "private")
    assert main(["classify"]) != 0
    assert _snapshot(root) == before
    assert not (small_library.private / "classified.parquet").exists()


def test_ensure_writable_refuses_library_paths(layout: Layout) -> None:
    ensure_writable(layout.private / "x.parquet")
    for bad in (layout.root / "x", layout.root / "a" / "b" / "x", layout.root):
        with pytest.raises(LibraryWriteError) as exc:
            ensure_writable(bad)
        assert str(layout.root) not in str(exc.value)  # messages never carry paths


def test_every_write_helper_refuses_the_library(layout: Layout) -> None:
    inside = layout.root / "private"
    inside.mkdir()
    rows: list[dict[str, Any]] = []
    with pytest.raises(LibraryWriteError):
        scan._save(rows, inside / "scan.parquet")
    with pytest.raises(LibraryWriteError):
        anon.load_or_create_salt(inside)
    with pytest.raises(LibraryWriteError):
        anon.write_denylist(["x"], inside / "privacy_denylist.txt")
    assert list(inside.iterdir()) == []


def test_no_library_configured_means_nothing_is_inside(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(tmp_path / "p"))
    assert ensure_writable(tmp_path / "p" / "x") == tmp_path / "p" / "x"
