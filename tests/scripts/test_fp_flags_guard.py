"""D-152: configure fails when the global compiler flags would break float determinism.

Runs cmake/CompilerOptions.cmake in script mode (no compiler, no network): the flag check runs
first and the script stops before any target is created. Also checks that the GCC and clang
branch turns floating-point contraction off. Repository-relative paths only.
"""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
OPTIONS = REPO / "cmake" / "CompilerOptions.cmake"


def _cmake() -> str:
    found = shutil.which("cmake")
    if found:
        return found
    scripts = Path(sys.executable).parent
    for name in ("cmake.exe", "cmake"):
        if (scripts / name).exists():
            return str(scripts / name)
    raise AssertionError("cmake not found on PATH or next to the Python interpreter")


def _run(*defines: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [_cmake(), *defines, "-P", str(OPTIONS.relative_to(REPO))],
        cwd=REPO,
        capture_output=True,
        text=True,
        check=False,
    )


FORBIDDEN = [
    "-ffast-math",
    "-Ofast",
    "-ffp-contract=fast",
    "-ffp-contract=fast-honor-pragmas",
    "-funsafe-math-optimizations",
    "-fassociative-math",
    "-freciprocal-math",
    "/fp:fast",
    "-fp:fast",
]


@pytest.mark.parametrize("flag", FORBIDDEN)
@pytest.mark.parametrize(
    "variable",
    [
        "CMAKE_CXX_FLAGS",
        "CMAKE_C_FLAGS",
        "CMAKE_CXX_FLAGS_RELEASE",
        "CMAKE_C_FLAGS_DEBUG",
        "CMAKE_CXX_FLAGS_RELWITHDEBINFO",
        "CMAKE_CXX_FLAGS_MINSIZEREL",
    ],
)
def test_forbidden_flag_fails(variable: str, flag: str) -> None:
    result = _run(f"-D{variable}=-O2 {flag} -g")
    assert result.returncode != 0
    assert variable in result.stderr
    assert flag in result.stderr
    assert "D-152" in result.stderr


def test_custom_build_type_flags_are_checked() -> None:
    result = _run(
        "-DCMAKE_BUILD_TYPE=Profile", "-DCMAKE_CXX_FLAGS_PROFILE=-O2 -ffast-math"
    )
    assert result.returncode != 0
    assert "CMAKE_CXX_FLAGS_PROFILE" in result.stderr


def test_configuration_types_flags_are_checked() -> None:
    result = _run(
        "-DCMAKE_CONFIGURATION_TYPES=Debug;Bench", "-DCMAKE_CXX_FLAGS_BENCH=-Ofast"
    )
    assert result.returncode != 0
    assert "CMAKE_CXX_FLAGS_BENCH" in result.stderr


@pytest.mark.parametrize(
    "flags",
    [
        "",
        "-O3 -DNDEBUG",
        "-fno-fast-math",
        "-ffp-contract=off",
        "-ffp-contract=on",
        "-fno-unsafe-math-optimizations",
        "/O2 /Ob2 /DNDEBUG /fp:precise",
        "-march=x86-64 -mfma",
    ],
)
def test_allowed_flags_configure(flags: str) -> None:
    result = _run(
        f"-DCMAKE_CXX_FLAGS={flags}",
        f"-DCMAKE_C_FLAGS={flags}",
        f"-DCMAKE_CXX_FLAGS_RELEASE={flags}",
    )
    assert result.returncode == 0, result.stderr


def test_gnu_like_branch_turns_contraction_off() -> None:
    text = OPTIONS.read_text(encoding="utf-8")
    gnu_branch = text[text.index("if(MSVC)") :]
    gnu_branch = gnu_branch[
        gnu_branch.index("else()") : gnu_branch.index("endif()\n\n")
    ]
    assert re.search(r"add_compile_options\(\s*-ffp-contract=off\s*\)", gnu_branch)
    assert "-fno-fast-math" in gnu_branch


def test_check_runs_before_any_target() -> None:
    text = OPTIONS.read_text(encoding="utf-8")
    assert text.index("FATAL_ERROR") < text.index("add_library(km_options")
    top = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
    assert top.index("include(CompilerOptions)") < top.index("include(Dependencies)")
