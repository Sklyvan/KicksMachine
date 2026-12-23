"""P5-PRV-001, D-522: no JUCE module hands the linker a framework that the contract denies.

JUCE names the frameworks of a module in its header and passes every one to the linker, whatever the
definitions say; Apple's linker then keeps it in the import list although nothing uses it. The CMake
function runs here on a small project whose targets carry the link lists JUCE makes on macOS, so no
Mac and no JUCE checkout is needed.
"""

from __future__ import annotations

import importlib.util
import re
import shutil
import subprocess
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "cmake" / "JuceWithoutNetwork.cmake"

_spec = importlib.util.spec_from_file_location(
    "check_no_network", REPO / "scripts" / "check_no_network.py"
)
assert _spec and _spec.loader
net = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(net)

DENIED = sorted(name.removesuffix(".framework") for name in net.DENIED_FRAMEWORKS)

# The macOS link lists of the pinned JUCE (9.0.6), as juce_add_module writes them.
JUCE = {
    "juce_core": ["-framework Cocoa", "-framework IOKit", "-framework Security"],
    "juce_gui_basics": ["-framework Cocoa", "-weak_framework Metal", "juce_core"],
    "juce_gui_extra": [
        "-framework WebKit",
        "-weak_framework UserNotifications",
        "juce_gui_basics",
    ],
    "juce_audio_utils": ["-framework CoreAudioKit", "juce_gui_extra"],
}


def configure(
    tmp_path: Path, modules: dict[str, list[str]], system: str = "Darwin"
) -> tuple[int, str, dict[str, list[str]]]:
    """Exit code, output, and the link list of every module afterwards."""
    cmake = shutil.which("cmake")
    assert cmake, "cmake is not on the path"
    lines = [
        "cmake_minimum_required(VERSION 3.24)",
        "project(links NONE)",
        f'set(CMAKE_SYSTEM_NAME "{system}")',
        f'include("{SCRIPT.as_posix()}")',
    ]
    for name, links in modules.items():
        lines.append(f"add_library({name} INTERFACE)")
        for link in links:
            lines.append(f'target_link_libraries({name} INTERFACE "{link}")')
    lines.append("km_juce_without_webkit()")
    for name in modules:
        lines.append(f"get_target_property(_links {name} INTERFACE_LINK_LIBRARIES)")
        lines.append(f'file(WRITE "${{CMAKE_BINARY_DIR}}/{name}.links" "${{_links}}")')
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
    links = {
        name: (build / f"{name}.links").read_text(encoding="utf-8").split(";")
        for name in modules
        if (build / f"{name}.links").is_file()
    }
    return done.returncode, done.stdout + done.stderr, links


def test_no_module_links_a_denied_framework(tmp_path: Path) -> None:
    code, output, links = configure(tmp_path, JUCE)
    assert code == 0, output
    for name, found in links.items():
        for entry in found:
            assert not re.search(rf"\b({'|'.join(DENIED)})\b", entry, re.IGNORECASE), (
                f"{name} links {entry}"
            )


def test_everything_else_is_linked_as_before(tmp_path: Path) -> None:
    code, output, links = configure(tmp_path, JUCE)
    assert code == 0, output
    want = {n: [e for e in v if e != "-framework WebKit"] for n, v in JUCE.items()}
    assert links == want


@pytest.mark.parametrize("times", [0, 2])
def test_configure_fails_unless_webkit_is_named_once(
    tmp_path: Path, times: int
) -> None:
    rest = [e for e in JUCE["juce_gui_extra"] if e != "-framework WebKit"]
    # Two spellings: CMake may merge equal entries.
    extra = ["-framework WebKit", "-weak_framework WebKit"][:times]
    code, output, _ = configure(tmp_path, {**JUCE, "juce_gui_extra": extra + rest})
    assert code != 0
    assert "D-522" in output and "WebKit" in output


@pytest.mark.parametrize("name", DENIED)
@pytest.mark.parametrize("module", ["juce_core", "juce_audio_utils"])
@pytest.mark.parametrize("form", ["-framework {}", "-weak_framework {}"])
def test_configure_fails_for_a_denied_framework_in_any_other_module(
    tmp_path: Path, name: str, module: str, form: str
) -> None:
    entry = form.format(name)
    # The checker compares in lower case; the frameworks have their own spelling.
    entry = entry.replace("webkit", "WebKit").replace("cfnetwork", "CFNetwork")
    entry = entry.replace("network", "Network") if name == "network" else entry
    code, output, _ = configure(tmp_path, {**JUCE, module: [*JUCE[module], entry]})
    assert code != 0, f"{module} may link {entry}"
    assert module in " ".join(output.split()) and "D-522" in output


def test_other_systems_are_left_alone(tmp_path: Path) -> None:
    modules = {name: [e for e in v if "framework" not in e] for name, v in JUCE.items()}
    modules["juce_core"] = ["rt"]
    code, output, links = configure(tmp_path, modules, system="Linux")
    assert code == 0, output
    assert links["juce_audio_utils"] == ["juce_gui_extra"]


def test_the_build_uses_it() -> None:
    text = (REPO / "cmake" / "Dependencies.cmake").read_text(encoding="utf-8")
    assert text.index("FetchContent_MakeAvailable(JUCE)") < text.index(
        "km_juce_without_webkit()"
    )
