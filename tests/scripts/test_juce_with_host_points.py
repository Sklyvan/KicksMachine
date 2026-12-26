"""P5-PAR-002 row 8: the build's copy of JUCE's VST3 wrapper reads the automation points (D-650).

``cmake/JuceWithHostPoints.cmake`` runs on small stand-ins for JUCE's two files. No compiler, no network.
"""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "cmake" / "JuceWithHostPoints.cmake"
NAME = "juce_audio_plugin_client_VST3"
INCLUDE = "#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>\n"
PLACE = "        if (data.inputParameterChanges != nullptr)\n"
READ = "            processParameterChanges (*data.inputParameterChanges);\n"
WRAPPER = f'{INCLUDE}// a; b [c] @d@ ${{e}} "f\\n"\n{PLACE}{READ}'
MAC = f'#include "{NAME}.cpp"\n'


def configure(
    tmp_path: Path, wrapper: str = WRAPPER, mac: str = MAC, listed: int = 1
) -> tuple[int, str, Path, str]:
    """Exit code, output on one line, the folder of the copy, and the sources the module lists."""
    cmake = shutil.which("cmake")
    assert cmake, "cmake is not on the path"
    modules = tmp_path / "modules"
    client = modules / "juce_audio_plugin_client"
    client.mkdir(parents=True)
    (client / f"{NAME}.cpp").write_text(wrapper, encoding="utf-8", newline="")
    (client / f"{NAME}.mm").write_text(mac, encoding="utf-8", newline="")
    ours = (client / f"{NAME}.cpp").as_posix()
    sources = ";".join([(client / "other.cpp").as_posix(), *[ours] * listed])
    lines = [
        "cmake_minimum_required(VERSION 3.24)",
        "project(points NONE)",
        f'set(PROJECT_SOURCE_DIR "{REPO.as_posix()}")',
        f'set(JUCE_SOURCE_DIR "{tmp_path.as_posix()}")',
        "add_library(juce_audio_plugin_client INTERFACE)",
        f"add_library({NAME} INTERFACE)",
        f'set_target_properties({NAME} PROPERTIES INTERFACE_SOURCES "{sources}")',
        f'include("{SCRIPT.as_posix()}")',
        "km_juce_with_host_points()",
        f"get_target_property(_s {NAME} INTERFACE_SOURCES)",
        'file(WRITE "${CMAKE_BINARY_DIR}/sources" "${_s}")',
    ]
    source = tmp_path / "source"
    source.mkdir()
    (source / "CMakeLists.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    build = tmp_path / "build"
    done = subprocess.run(
        [cmake, "-S", str(source), "-B", str(build)],
        capture_output=True,
        text=True,
        check=False,
    )
    written = build / "sources"
    listing = written.read_text(encoding="utf-8") if written.is_file() else ""
    output = " ".join((done.stdout + done.stderr).split())
    return done.returncode, output, build / "juce_with_host_points", listing


def test_the_copy_has_the_scope_in_front_of_juces_reading(tmp_path: Path) -> None:
    code, output, out, listing = configure(tmp_path)
    assert code == 0, output
    copy = (out / f"{NAME}.cpp").read_text(encoding="utf-8")
    assert copy.count("HostPointScope.h") == 1
    before, after = copy.split("const km::plugin::HostPointScope")
    assert "processParameterChanges" not in before
    scope, rest = after.split(PLACE.strip(), 1)
    assert scope.count(";") == 2, scope  # of the return and of the declaration
    assert rest.strip() == READ.strip()
    assert '// a; b [c] @d@ ${e} "f\\n"\n' in copy
    assert (out / f"{NAME}.mm").read_text(encoding="utf-8") == MAC
    assert [Path(p).name for p in listing.split(";")] == ["other.cpp", f"{NAME}.cpp"]
    assert "juce_with_host_points" in listing.split(";")[1]


@pytest.mark.parametrize(
    ("change", "why"),
    [
        ({"wrapper": INCLUDE + READ}, "has 0 times 'if (data.input"),
        ({"wrapper": WRAPPER + PLACE}, "has 2 times 'if (data.input"),
        ({"wrapper": PLACE + READ}, "has 0 times '#include"),
        ({"mac": "// nothing\n"}, "does not include"),
        ({"listed": 0}, "lists its source file 0 times"),
        ({"listed": 2}, "lists its source file 2 times"),
    ],
    ids=["gone", "twice", "no include", "macOS", "not listed", "listed twice"],
)
def test_configure_fails_when_juce_moves_the_place(
    tmp_path: Path, change: dict, why: str
) -> None:
    code, output, _, _ = configure(tmp_path, **change)
    assert code != 0
    assert "D-650" in output and why in output
