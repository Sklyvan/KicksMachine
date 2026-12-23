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

# The plugin's part of the link graph of the pinned JUCE (9.0.6) on macOS, as its CMake code writes it.
# KicksMachine and its VST3 target are ordinary targets; the rest are interface libraries.
PLUGIN = {
    "KicksMachine_VST3": ["KicksMachine", "juce_audio_plugin_client_VST3"],
    "KicksMachine": ["juce_audio_plugin_client", "juce_audio_utils"],
}
JUCE = {
    "juce_core": [
        "-framework Cocoa",
        "-framework Foundation",
        "-framework IOKit",
        "-framework Security",
    ],
    "juce_gui_basics": [
        "-framework Cocoa",
        "-framework QuartzCore",
        "-weak_framework Metal",
        "-weak_framework MetalKit",
        "juce_core",
    ],
    "juce_gui_extra": ["-framework WebKit", "juce_gui_basics"],
    "juce_audio_processors": ["juce_gui_extra"],
    "juce_audio_utils": [
        "-framework CoreAudioKit",
        "-framework DiscRecording",
        "juce_audio_processors",
    ],
    "juce_audio_plugin_client": ["juce_audio_processors"],
    "juce_audio_plugin_client_VST3": [],
}
NAMED_ONCE = "expected '-framework WebKit' once"


def configure(
    tmp_path: Path, modules: dict[str, list[str]], system: str = "Darwin"
) -> tuple[int, str, dict[str, list[str]]]:
    """Exit code, output on one line, and the link list of every module afterwards."""
    cmake = shutil.which("cmake")
    assert cmake, "cmake is not on the path"
    lines = [
        "cmake_minimum_required(VERSION 3.24)",
        "project(links NONE)",
        f'set(CMAKE_SYSTEM_NAME "{system}")',
        f'include("{SCRIPT.as_posix()}")',
    ]
    lines += [f"add_library({name} INTERFACE)" for name in modules]
    # Custom targets keep LINK_LIBRARIES without a compiler, like the plugin's own targets.
    lines += [f"add_custom_target({name})" for name in PLUGIN]
    for name, links in modules.items():
        lines.append(
            f"set_target_properties({name} PROPERTIES "
            f'INTERFACE_LINK_LIBRARIES "{";".join(links)}")'
        )
    for name, links in PLUGIN.items():
        lines.append(
            f'set_target_properties({name} PROPERTIES LINK_LIBRARIES "{";".join(links)}")'
        )
    lines.append("km_juce_without_webkit()")
    lines.append("km_refuse_network_links(KicksMachine_VST3)")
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
    links = {}
    for name in modules:
        written = build / f"{name}.links"
        if written.is_file():
            text = written.read_text(encoding="utf-8")
            links[name] = [e for e in text.split(";") if e]
    return done.returncode, " ".join((done.stdout + done.stderr).split()), links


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


@pytest.mark.parametrize(
    "webkit",
    [
        [],
        ["-framework WebKit", "-framework WebKit"],
        ["-framework WebKit", "-weak_framework WebKit"],
        ["-weak_framework WebKit"],
    ],
    ids=["none", "twice", "also weak", "only weak"],
)
def test_configure_fails_unless_webkit_is_named_once(
    tmp_path: Path, webkit: list[str]
) -> None:
    modules = {**JUCE, "juce_gui_extra": [*webkit, "juce_gui_basics"]}
    code, output, _ = configure(tmp_path, modules)
    assert code != 0
    assert "D-522" in output and NAMED_ONCE in output


@pytest.mark.parametrize("module", [m for m in JUCE if m != "juce_gui_extra"])
def test_the_guard_reaches_every_module_the_plugin_links(
    tmp_path: Path, module: str
) -> None:
    modules = {**JUCE, module: [*JUCE[module], "-framework Network"]}
    code, output, _ = configure(tmp_path, modules)
    assert code != 0, f"{module} may link Network"
    assert f"{module} links '-framework Network'" in output


@pytest.mark.parametrize(
    "entry",
    [form.format(n) for n in DENIED for form in ("-framework {}", "-weak_framework {}")]
    + ["-framework CFNetwork", "-Wl,-framework,WebKit", "$<LINK_ONLY:curl>"]
    + ["curl", "-lcurl", "/usr/lib/libcurl.4.dylib"]
    + [form.format(n) for n in net.WINDOWS_LIBRARIES for form in ("{}", "{}.lib")],
)
def test_configure_fails_for_every_denied_name(tmp_path: Path, entry: str) -> None:
    code, output, _ = configure(
        tmp_path, {**JUCE, "juce_core": [*JUCE["juce_core"], entry]}
    )
    assert code != 0, f"juce_core may link {entry}"
    assert "juce_core links" in output and "D-522" in output


@pytest.mark.parametrize("entry", ["-framework NetworkExtension", "curlicue"])
def test_a_longer_name_is_not_refused(tmp_path: Path, entry: str) -> None:
    code, output, _ = configure(
        tmp_path, {**JUCE, "juce_core": [*JUCE["juce_core"], entry]}
    )
    assert code == 0, output


def test_other_systems_keep_their_links(tmp_path: Path) -> None:
    modules = {n: [e for e in v if "framework" not in e] for n, v in JUCE.items()}
    modules["juce_core"] = ["rt", "dl", "pthread"]
    code, output, links = configure(tmp_path, modules, system="Linux")
    assert code == 0, output
    assert links == modules


def test_the_build_uses_both() -> None:
    text = (REPO / "cmake" / "Dependencies.cmake").read_text(encoding="utf-8")
    assert text.index("FetchContent_MakeAvailable(JUCE)") < text.index(
        "km_juce_without_webkit()"
    )
    plugin = (REPO / "plugin" / "CMakeLists.txt").read_text(encoding="utf-8")
    assert plugin.index("target_link_libraries(KicksMachine") < plugin.index(
        "km_refuse_network_links(KicksMachine KicksMachine_VST3 KicksMachine_Standalone)"
    )
