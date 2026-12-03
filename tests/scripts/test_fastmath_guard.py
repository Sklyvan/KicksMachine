"""P1-DSP-003 (D-026): configuring KM_FASTMATH_REFERENCE=ON together with KM_BUILD_PLUGIN=ON fails.

Runs cmake/FastMathGuard.cmake in script mode (no compiler, no network) and checks that the
top-level configure includes it before any dependency is fetched. Repository-relative paths only.
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
GUARD = REPO / "cmake" / "FastMathGuard.cmake"


def _cmake() -> str:
    found = shutil.which("cmake")
    if found:
        return found
    scripts = Path(sys.executable).parent
    for name in ("cmake.exe", "cmake"):
        if (scripts / name).exists():
            return str(scripts / name)
    raise AssertionError("cmake not found on PATH or next to the Python interpreter")


def _run(reference: str, plugin: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [
            _cmake(),
            f"-DKM_FASTMATH_REFERENCE={reference}",
            f"-DKM_BUILD_PLUGIN={plugin}",
            "-P",
            str(GUARD.relative_to(REPO)),
        ],
        cwd=REPO,
        capture_output=True,
        text=True,
        check=False,
    )


def test_reference_math_with_plugin_fails() -> None:
    result = _run("ON", "ON")
    assert result.returncode != 0
    assert "KM_FASTMATH_REFERENCE" in result.stderr


@pytest.mark.parametrize(
    ("reference", "plugin"), [("OFF", "ON"), ("ON", "OFF"), ("OFF", "OFF")]
)
def test_other_combinations_configure(reference: str, plugin: str) -> None:
    result = _run(reference, plugin)
    assert result.returncode == 0, result.stderr


def test_guard_runs_before_dependencies() -> None:
    options = (REPO / "cmake" / "CompilerOptions.cmake").read_text(encoding="utf-8")
    top = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "include(FastMathGuard)" in options
    assert top.index("include(CompilerOptions)") < top.index("include(Dependencies)")
