"""Private configuration: library root and private data locations.

The library root comes from ``KICKLAB_LIBRARY_ROOT`` or ``data/private/library_root.txt``
(git-ignored). It must never be written to any committed file.
"""

from __future__ import annotations

import os
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
TARGETS_DIR = REPO_ROOT / "data" / "targets"
CONFIG_DIR = REPO_ROOT / "tools" / "config"


def private_dir() -> Path:
    """Return the git-ignored private data directory (``KICKLAB_PRIVATE_DIR`` overrides it)."""
    env = os.environ.get("KICKLAB_PRIVATE_DIR", "").strip()
    return Path(env) if env else REPO_ROOT / "data" / "private"


def private_docs_dir() -> Path:
    """Return the git-ignored private docs directory.

    With ``KICKLAB_PRIVATE_DIR`` set to ``<checkout>/data/private`` this is ``<checkout>/docs/private``.
    """
    env = os.environ.get("KICKLAB_PRIVATE_DIR", "").strip()
    return Path(env).parent.parent / "docs" / "private" if env else REPO_ROOT / "docs" / "private"


def library_root(private: Path | None = None) -> Path | None:
    """Return the reference library root, or ``None`` if it is not configured.

    Parameters
    ----------
    private : Path, optional
        Private data directory whose ``library_root.txt`` is read when the environment variable
        is not set (default: :func:`private_dir`).

    Returns
    -------
    Path or None
        Absolute path of the read-only sample library.
    """
    env = os.environ.get("KICKLAB_LIBRARY_ROOT", "").strip()
    if env:
        return Path(env)
    cfg = (private or private_dir()) / "library_root.txt"
    if cfg.is_file():
        value = cfg.read_text(encoding="utf-8").strip()
        return Path(value) if value else None
    return None


class LibraryWriteError(RuntimeError):
    """Raised when something would be written inside the read-only reference library."""


def is_inside_library(path: Path, root: Path | None = None) -> bool:
    """Return True if ``path`` lies inside the read-only library (writes there are forbidden).

    ``root`` is for a caller that found the library elsewhere than :func:`library_root`.
    """
    root = root or library_root()
    if root is None:
        return False
    try:
        path.resolve().relative_to(root.resolve())
    except ValueError:
        return False
    return True


def ensure_writable(path: Path, root: Path | None = None) -> Path:
    """Return ``path`` unchanged, or raise if it lies inside the library.

    Every kicklab write goes through this check (BRIEF 0.2). The message carries no path
    because logs can end up in public CI output.

    Parameters
    ----------
    path : Path
        File or directory kicklab is about to create or overwrite.
    root : Path, optional
        Library root to check against (default: :func:`library_root`).

    Returns
    -------
    Path
        The same path, for chaining.

    Raises
    ------
    LibraryWriteError
        If ``path`` is the library root or below it.
    """
    if is_inside_library(path, root):
        raise LibraryWriteError("refusing to write inside the read-only reference library")
    return path
