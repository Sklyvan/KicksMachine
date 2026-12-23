"""First sound wiring (P5-PLG-001 rows 1, 6 and 9, P5-PAR-001 rows 1 and 8, D-424).

Text checks of the workflow, the CMake files and the facade sources: the Windows job builds and
uploads the VST3 and the Standalone and runs the probe through its checker, the probe is a console
target, and the facade's audio functions are marked for RealtimeSanitizer and take no lock.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
ENGINE = REPO / "plugin" / "Source" / "engine"
_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)


def workflow_steps() -> list[str]:
    text = (REPO / ".github" / "workflows" / "ci.yml").read_text(encoding="utf-8")
    lines = [line for line in text.splitlines() if not line.lstrip().startswith("#")]
    return re.split(r"\n      - ", "\n".join(lines))


def step_with(*words: str) -> bool:
    return any(all(word in step for word in words) for step in workflow_steps())


def test_ci_builds_and_uploads_the_vst3_and_the_standalone() -> None:
    assert step_with("actions/upload-artifact@", "vst3")
    assert step_with("actions/upload-artifact@", "Standalone")


def test_ci_runs_the_probe_through_its_checker() -> None:
    assert step_with("km_plugin_probe", "--params", "check_plugin_probe.py")
    assert step_with("km_plugin_probe", "--state-roundtrip", "check_plugin_probe.py")
    assert step_with("--param-schema", "check_plugin_probe.py")


def test_the_probe_is_a_target_of_the_plugin_build() -> None:
    probe = REPO / "plugin" / "probe" / "CMakeLists.txt"
    assert probe.is_file()
    assert "km_plugin_probe" in probe.read_text(encoding="utf-8")
    plugin = (REPO / "plugin" / "CMakeLists.txt").read_text(encoding="utf-8")
    assert re.search(r"^\s*add_subdirectory\s*\(\s*probe\s*\)", plugin, re.MULTILINE)


def test_the_facade_audio_functions_are_realtime() -> None:
    header = glue.code_only((ENGINE / "KickEngine.h").read_text(encoding="utf-8"))
    assert re.search(r"\bprocessBlock\s*\([^;{]*\)\s*noexcept\s+KM_REALTIME\b", header)
    assert re.search(r"\breset\s*\(\s*\)\s*noexcept\s+KM_REALTIME\b", header)


def test_the_facade_process_path_takes_no_lock() -> None:
    code = glue.code_only((ENGINE / "KickEngine.cpp").read_text(encoding="utf-8"))
    bodies = glue.function_bodies(code, glue.PROCESS_BLOCK)
    assert len(bodies) == 1
    assert not re.search(
        r"mutex|lock_guard|unique_lock|scoped_lock|condition_variable|\.\s*lock\s*\(|"
        r"\.\s*wait\w*\s*\(|\bpublish\s*\(|\bsleep",
        bodies[0][2],
    )


def test_the_facade_has_no_network_or_file_code() -> None:
    for name in (
        "KickEngine.h",
        "KickEngine.cpp",
        "HostParams.h",
        "HostParams.cpp",
    ):
        code = (ENGINE / name).read_text(encoding="utf-8")
        assert not re.search(
            r"#\s*include\s*<(?:fstream|cstdio|stdio\.h|iostream|filesystem|sys/socket\.h|winsock2\.h)>",
            code,
        ), name
