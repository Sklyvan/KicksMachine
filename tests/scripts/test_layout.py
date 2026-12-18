"""P0-BLD-001: repository skeleton (BRIEF section 2) and the C++20 top-level build.

Static and offline: reads repository-relative names only, runs no cmake, no compiler, no network,
and never looks inside git-ignored private directories (D-026 reading for P0-BLD-001).
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]

# BRIEF section 2 directories that are tracked, so they exist on a clean clone.
TRACKED_DIRS = [
    "plugin/Source/dsp",
    "plugin/Source/engine",
    "plugin/Source/plugin",
    "plugin/presets",
    "render_cli",
    "bench",
    "tests",
    "tests/golden",
    "tools/kicklab",
    "tools/config",
    "scripts",
    "data/targets",
    "docs",
    ".claude",
    ".github/workflows",
]

# Git-ignored directories: they cannot exist on a clean checkout, so .gitignore must cover them.
IGNORED_DIRS = ["data/private/", "docs/private/", "renders/", "build/", "tools/.venv/"]

REQUIRED_FILES = [
    "CMakeLists.txt",
    "CLAUDE.md",
    "feature_list.json",
    "tools/requirements.txt",
    "scripts/init.ps1",
    "scripts/build.ps1",
    "scripts/test.ps1",
    "scripts/install_vst3.ps1",
    "scripts/privacy_scan.py",
]


def test_fifteen_tracked_directories_are_listed() -> None:
    assert len(TRACKED_DIRS) == 15
    assert len(set(TRACKED_DIRS)) == 15


@pytest.mark.parametrize("rel", TRACKED_DIRS)
def test_tracked_directories_exist(rel: str) -> None:
    d = REPO / rel
    assert d.is_dir(), f"{rel} is missing"
    assert any(p.is_file() for p in d.rglob("*")), (
        f"{rel} holds no file, so a clean clone would not have it"
    )


def test_ignored_directories_are_ignored() -> None:
    lines = {
        line.strip()
        for line in (REPO / ".gitignore").read_text(encoding="utf-8").splitlines()
        if line.strip()
    }
    missing = [d for d in IGNORED_DIRS if d not in lines]
    assert missing == [], f".gitignore does not cover: {missing}"


@pytest.mark.parametrize("rel", REQUIRED_FILES)
def test_required_files_exist(rel: str) -> None:
    assert (REPO / rel).is_file(), f"{rel} is missing"


def _cmake_code(text: str) -> str:
    """CMake source with line comments removed (bracket comments are not used in this repo)."""
    return "\n".join(re.sub(r"(?<![\"$])#.*$", "", line) for line in text.splitlines())


def test_cmake_declares_cpp20() -> None:
    code = _cmake_code((REPO / "CMakeLists.txt").read_text(encoding="utf-8"))
    m = re.search(
        r"cmake_minimum_required\s*\(\s*VERSION\s+(\d+)\.(\d+)", code, re.IGNORECASE
    )
    assert m, "cmake_minimum_required(VERSION ...) not found"
    assert (int(m.group(1)), int(m.group(2))) >= (3, 25)
    assert re.search(r"set\s*\(\s*CMAKE_CXX_STANDARD\s+20\s*\)", code)
    assert re.search(r"set\s*\(\s*CMAKE_CXX_STANDARD_REQUIRED\s+ON\s*\)", code)
    assert re.search(r"set\s*\(\s*CMAKE_CXX_EXTENSIONS\s+OFF\s*\)", code)
    # "CMAKE_CXX_STANDARD 20 reported": one status line prints the standard at configure time.
    status = re.findall(
        r"message\s*\(\s*STATUS\s+\"([^\"]*)\"\s*\)", code, re.IGNORECASE
    )
    assert any("CMAKE_CXX_STANDARD=${CMAKE_CXX_STANDARD}" in s for s in status), status
