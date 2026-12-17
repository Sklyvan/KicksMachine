"""P0-BLD-002: the DSP-only build mode needs no JUCE.

Static checks: the JUCE fetch and the plugin subdirectory sit behind KM_BUILD_PLUGIN, the
-DspOnly switch turns it off, and no JUCE header or juce:: name appears in the DSP core, engine,
render_cli, tests or benchmarks. No compiler, no network, repository-relative paths only.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
CPP_SUFFIXES = {
    ".h",
    ".hpp",
    ".hh",
    ".hxx",
    ".cpp",
    ".cc",
    ".cxx",
    ".c",
    ".inl",
    ".ipp",
}

_spec = importlib.util.spec_from_file_location(
    "dsp_hot_paths", Path(__file__).with_name("test_dsp_hot_paths.py")
)
assert _spec and _spec.loader
_hot = importlib.util.module_from_spec(_spec)
sys.modules["dsp_hot_paths"] = _hot
_spec.loader.exec_module(_hot)
strip_comments_and_strings = _hot.strip_comments_and_strings

INCLUDE = re.compile(r"^\s*#\s*include\s*[<\"]([^>\"]+)[>\"]", re.MULTILINE)
JUCE_HEADER = re.compile(r"(^|/)juce_|(^|/)juceheader\.h$", re.IGNORECASE)
JUCE_NAME = re.compile(r"\bjuce\s*::", re.IGNORECASE)


def juce_hits(text: str) -> list[str]:
    """JUCE include lines (any case) and juce:: names outside comments and string literals."""
    hits = [
        f"include {m.group(1)}"
        for m in INCLUDE.finditer(text)
        if JUCE_HEADER.search(m.group(1))
    ]
    hits += [
        f"name {m.group(0)}"
        for m in JUCE_NAME.finditer(strip_comments_and_strings(text))
    ]
    return hits


def scan_dir(rel: str) -> list[str]:
    out: list[str] = []
    for p in sorted((REPO / rel).rglob("*")):
        if p.is_file() and p.suffix.lower() in CPP_SUFFIXES:
            out += [
                f"{p.relative_to(REPO).as_posix()}: {h}"
                for h in juce_hits(p.read_text(encoding="utf-8"))
            ]
    return out


def cmake_lines(path: Path) -> list[str]:
    """CMake lines with line comments removed."""
    return [
        re.sub(r"#.*$", "", line)
        for line in path.read_text(encoding="utf-8").splitlines()
    ]


def enclosing_conditions(lines: list[str], pattern: re.Pattern[str]) -> list[list[str]]:
    """For every line matching pattern, the stack of if() conditions that encloses it."""
    stack: list[str] = []
    found: list[list[str]] = []
    for line in lines:
        s = line.strip()
        if m := re.match(r"if\s*\((.*)\)\s*$", s, re.IGNORECASE):
            stack.append(m.group(1).strip())
        elif re.match(r"endif\s*\(", s, re.IGNORECASE):
            stack.pop()
        if pattern.search(s):
            found.append(list(stack))
    return found


def test_juce_fetch_is_gated_by_plugin_option() -> None:
    deps = cmake_lines(REPO / "cmake" / "Dependencies.cmake")
    for pat in (
        r"FetchContent_Declare\s*\(\s*JUCE\b",
        r"FetchContent_MakeAvailable\s*\(\s*JUCE\b",
    ):
        stacks = enclosing_conditions(deps, re.compile(pat, re.IGNORECASE))
        assert stacks, f"{pat} not found"
        assert all("KM_BUILD_PLUGIN" in st for st in stacks), stacks

    top = cmake_lines(REPO / "CMakeLists.txt")
    stacks = enclosing_conditions(
        top, re.compile(r"add_subdirectory\s*\(\s*plugin\s*\)")
    )
    assert stacks, "add_subdirectory(plugin) not found"
    assert all("KM_BUILD_PLUGIN" in st for st in stacks), stacks

    build = (REPO / "scripts" / "build.ps1").read_text(encoding="utf-8")
    assert re.search(
        r"\$pluginFlag\s*=\s*if\s*\(\s*\$DspOnly\s*\)\s*\{\s*'OFF'\s*\}", build
    )
    assert "-DKM_BUILD_PLUGIN=$pluginFlag" in build


def test_no_juce_includes_in_dsp() -> None:
    assert scan_dir("plugin/Source/dsp") == []
    # The DSP library links no JUCE target (its "No JUCE dependency" comment does not count).
    code = "\n".join(cmake_lines(REPO / "plugin" / "Source" / "dsp" / "CMakeLists.txt"))
    links = re.findall(r"target_link_libraries\s*\(([^)]*)\)", code, re.IGNORECASE)
    assert links, "target_link_libraries not found for km_dsp"
    assert not any(re.search(r"juce", body, re.IGNORECASE) for body in links), links


@pytest.mark.parametrize(
    "rel", ["plugin/Source/engine", "render_cli", "tests", "bench"]
)
def test_no_juce_includes_in_engine_cli_tests_bench(rel: str) -> None:
    assert scan_dir(rel) == []


def test_detector_catches_a_planted_include(tmp_path: Path) -> None:
    a = tmp_path / "A.h"
    a.write_text("#pragma once\n#include <juce_core/juce_core.h>\n", encoding="utf-8")
    b = tmp_path / "B.cpp"
    b.write_text('#include "JuceHeader.h"\nint x;\n', encoding="utf-8")
    c = tmp_path / "C.cpp"
    c.write_text(
        '// juce::String in a comment\nconst char* s = "juce::";\nint y;\n',
        encoding="utf-8",
    )
    d = tmp_path / "D.cpp"
    d.write_text("void f() { juce::String s; }\n", encoding="utf-8")
    assert len(juce_hits(a.read_text(encoding="utf-8"))) == 1
    assert len(juce_hits(b.read_text(encoding="utf-8"))) == 1
    assert juce_hits(c.read_text(encoding="utf-8")) == []
    assert len(juce_hits(d.read_text(encoding="utf-8"))) == 1
