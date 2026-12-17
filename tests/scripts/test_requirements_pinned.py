"""P0-BLD-006: every Python requirement is an exact == pin, and the venv runs Python 3.12.

Static: parses tools/requirements.txt and tools/requirements-build.txt; never calls pip or the
network. Readings (D-026): Ruff format stands in for Black; the neural pitch tracker is pinned by
P2-ANA-016 under this same test.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
REQUIREMENT_FILES = ["tools/requirements.txt", "tools/requirements-build.txt"]

# name[extras]==version[; marker]; the version is a literal (no wildcard).
PINNED = re.compile(
    r"^(?P<name>[A-Za-z0-9](?:[A-Za-z0-9._-]*[A-Za-z0-9])?)"
    r"(?:\[[A-Za-z0-9._,\s-]+\])?"
    r"\s*==\s*(?P<version>[A-Za-z0-9.+!-]+)"
    r"\s*(?:;\s*[^#]+)?$"
)


def requirement_lines(text: str) -> list[str]:
    """Requirement lines without blank lines, full-line comments and trailing comments."""
    out = []
    for raw in text.splitlines():
        line = re.sub(r"\s+#.*$", "", raw).strip()
        if line and not line.startswith("#"):
            out.append(line)
    return out


def unpinned(lines: list[str]) -> list[str]:
    return [line for line in lines if not PINNED.match(line) or "*" in line]


def normalise(name: str) -> str:
    return re.sub(r"[-_.]+", "-", name).lower()


@pytest.mark.parametrize("rel", REQUIREMENT_FILES)
def test_every_requirement_is_pinned(rel: str) -> None:
    lines = requirement_lines((REPO / rel).read_text(encoding="utf-8"))
    assert lines, f"{rel} lists no requirement"
    assert unpinned(lines) == [], f"{rel} has unpinned lines"


@pytest.mark.parametrize(
    "spec",
    [
        "numpy",
        "numpy>=2",
        "numpy~=2.5",
        "numpy==2.*",
        "numpy<3",
        "-e .",
        "-r other.txt",
        "numpy @ https://example.invalid/numpy-2.5.5.tar.gz",
        "https://example.invalid/pkg.whl",
        "numpy>=2,==2.5.5",
    ],
)
def test_pin_detector_rejects_loose_specs(spec: str) -> None:
    assert unpinned([spec]) == [spec]


@pytest.mark.parametrize(
    "spec",
    ["numpy==2.5.5", "PyYAML==6.0.4", "pkg[extra]==1.0 ; python_version >= '3.12'"],
)
def test_pin_detector_accepts_exact_pins(spec: str) -> None:
    assert unpinned([spec]) == []


def test_required_packages_present() -> None:
    names = {
        normalise(m.group("name"))
        for line in requirement_lines(
            (REPO / "tools" / "requirements.txt").read_text(encoding="utf-8")
        )
        if (m := PINNED.match(line))
    }
    needed = {
        "numpy",
        "scipy",
        "soundfile",
        "librosa",
        "pandas",
        "pyarrow",
        "cma",
        "pytest",
        "ruff",
    }
    assert needed - names == set()


def test_python_is_3_12() -> None:
    assert sys.version_info[:2] == (3, 12), sys.version
