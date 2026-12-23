"""Preset lane wiring (P5-PRE-001, P5-PAR-004, P5-PRV-001; D-520, D-523).

Text checks of the loader, the glue, the CMake files and scripts/test.ps1: the loader's audio
functions are marked for RealtimeSanitizer and take no lock, the plugin goes through the loader, and
the checks run where they are meant to run.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
ENGINE = REPO / "plugin" / "Source" / "engine"
PLUGIN = REPO / "plugin"
_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)

REALTIME_DECLARATION = re.compile(r"\b(\w+)\s*\([^;{}]*?\)\s*noexcept\s+KM_REALTIME\b")
DEFINITION = re.compile(
    r"\b(?!(?:if|for|while|switch|catch)\b)(\w+)\s*\((?:[^;{}()]|\([^()]*\))*\)\s*"
    r"(?:const\s*)?(?:noexcept\s*)?(?:KM_REALTIME\s*)?\{"
)
BLOCKING = re.compile(
    r"\w*mutex\w*|\block_guard\b|\bunique_lock\b|\bscoped_lock\b|\bshared_lock\b|"
    r"\bcondition_variable\b|(?:\.|->)\s*(?:lock|try_lock|wait\w*|publish|join)\s*\(|"
    r"\bsleep\w*|\byield\b"
)


def code(path: Path) -> str:
    return glue.code_only(path.read_text(encoding="utf-8"))


def blocking_calls(header: str, source: str) -> dict[str, list[str]]:
    """What the audio side of the loader calls that can block: every function the header marks
    KM_REALTIME, and every function of the source file that one of them calls."""
    bodies: dict[str, str] = {}
    for _, name, body in glue.function_bodies(source, DEFINITION):
        bodies[name] = bodies.get(name, "") + body
    roots = set(REALTIME_DECLARATION.findall(header))
    assert "processBlock" in roots
    assert roots <= set(bodies), f"not found in the source: {roots - set(bodies)}"
    todo, seen, found = sorted(roots), set(), {}
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        hits = [match.group(0) for match in BLOCKING.finditer(bodies[name])]
        if hits:
            found[name] = hits
        # A call through another object (engine_.processBlock) is not a function of this file.
        todo += [
            other
            for other in bodies
            if re.search(rf"(?<![\w.>]){other}\s*\(", bodies[name])
        ]
    return found


def test_the_loader_block_is_realtime() -> None:
    header = code(ENGINE / "PresetLoader.h")
    assert re.search(r"\bprocessBlock\s*\([^;{]*\)\s*noexcept\s+KM_REALTIME\b", header)


def test_the_loader_audio_side_takes_no_lock() -> None:
    source = ENGINE / "PresetLoader.cpp"
    assert source.is_file(), "engine/PresetLoader.cpp is missing"
    assert blocking_calls(code(ENGINE / "PresetLoader.h"), code(source)) == {}


def test_the_lock_finder_finds_a_planted_lock() -> None:
    header = "void processBlock(int n) noexcept KM_REALTIME; void hold() noexcept KM_REALTIME;"
    clean = """
    bool L::load(int n) { const std::lock_guard lock(mutex_); loads_.publish(n);
        std::this_thread::sleep_for(d); return true; }
    void L::processBlock(int n) noexcept KM_REALTIME { if (n) { helper(n); } engine_.load(n); }
    void L::hold() noexcept KM_REALTIME { x_.store(1); }
    void helper(int n) { use(n); }
    """
    assert blocking_calls(header, clean) == {}
    for planted in (
        "std::lock_guard g(mutex_);",
        "m_.lock();",
        "engine_.publish(s);",
        "done_.wait(false);",
        "std::this_thread::yield();",
        "std::this_thread::sleep_for(d);",
    ):
        for place in ("x_.store(1);", "use(n);", "engine_.load(n);"):
            assert blocking_calls(header, clean.replace(place, planted)), planted


def test_the_glue_loads_presets_through_the_loader() -> None:
    glue_text = "".join(
        glue.code_only(p.read_text(encoding="utf-8"), keep_strings=True)
        for p in glue.glue_files(REPO)
    )
    assert '#include "engine/PresetLoader.h"' in glue_text
    assert re.search(r"\bPresetLoader\s+\w+", glue_text)


def test_the_test_script_scans_the_sources_for_network_words() -> None:
    text = (REPO / "scripts" / "test.ps1").read_text(encoding="utf-8")
    assert re.search(r"check_no_network\.py'?\)?\s+--sources", text)
    assert "$failed += 'no_network'" in text


def cmake_text(path: Path) -> str:
    """The file without comment lines and trailing comments."""
    lines = path.read_text(encoding="utf-8").splitlines()
    return "\n".join(re.sub(r"(^|\s)#.*$", "", line) for line in lines)


def cmake_calls(text: str, command: str) -> list[str]:
    """The argument text of every call of a CMake command."""
    out = []
    for match in re.finditer(rf"\b{command}\s*\(", text):
        depth, end = 1, match.end()
        while end < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[end], 0)
            end += 1
        out.append(text[match.end() : end - 1])
    return out


def test_ctest_runs_the_four_probe_modes_and_checks_them() -> None:
    text = cmake_text(PLUGIN / "probe" / "RunProbe.cmake")
    for mode in ("--params", "--state-roundtrip", "--presets", "--editor"):
        assert re.search(rf'\$\{{PROBE\}}"?\s+{mode}(?![\w-])', text), mode
    checks = [call for call in cmake_calls(text, "km_run") if "${CHECKER}" in call]
    assert checks, "the checker is not run"
    given = " ".join(checks)
    for flag in ("--schema", "--params", "--state", "--presets", "--editor"):
        assert re.search(rf"{flag}(?![\w-])", given), flag
    assert "--preset-dir" in given, "ids and hashes are not compared with the files"


def test_ctest_checks_the_built_binaries_for_network_imports() -> None:
    files = [PLUGIN / "CMakeLists.txt", PLUGIN / "probe" / "CMakeLists.txt"]
    holders = [
        text
        for text in map(cmake_text, files)
        if any(
            re.search(r"\bNAME\s+no_network_binaries\b", call)
            for call in cmake_calls(text, "add_test")
        )
    ]
    assert len(holders) == 1, "no ctest called no_network_binaries"
    for target in ("km_plugin_probe", "KicksMachine_VST3", "KicksMachine_Standalone"):
        assert target in holders[0], f"{target} is not checked"
    everything = "".join(
        cmake_text(p)
        for p in sorted(PLUGIN.rglob("*"))
        if p.name == "CMakeLists.txt" or p.suffix == ".cmake"
    )
    assert "check_no_network.py" in everything
    assert re.search(r"--binary(?![\w-])", everything)
