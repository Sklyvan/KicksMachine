"""P5-PRV-001 rows 1, 2, 7 and 8 in CI: the control, bundles, dumpbin, and the workflow steps.

The planted binaries and listing tools come from test_check_no_network.py. The step of ci.yml runs
here in a real bash with a stand-in for python, so its exit code and its summary are tested too.
"""

from __future__ import annotations

import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
import yaml

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
WORKFLOWS = REPO / ".github" / "workflows"

_spec = importlib.util.spec_from_file_location(
    "planted_binaries", HERE / "test_check_no_network.py"
)
assert _spec and _spec.loader
planted = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(planted)
net = planted.net

NETWORK_DLLS = (*planted.CLEAN_DLLS, "WS2_32.dll")
CURL_LIBRARY = "\t/usr/lib/libcurl.4.dylib (compatibility version 7.0.0)\n"


def run(
    capsys: pytest.CaptureFixture[str],
    listings: dict[str, dict[str, str]],
    *args: str | Path,
) -> tuple[int, str]:
    """The checker with fake tools: ``listings[tool][file name]`` is what the tool prints."""

    def fake(command: list[str], **_: object) -> subprocess.CompletedProcess[bytes]:
        text = listings[command[0]][Path(command[-1]).name]
        return subprocess.CompletedProcess(command, 0, text.encode("utf-8"), b"")

    with pytest.MonkeyPatch.context() as patch:
        patch.setattr(net.shutil, "which", lambda n: n if n in listings else None)
        patch.setattr(net.subprocess, "run", fake)
        code = net.main([str(a) for a in args])
    return code, capsys.readouterr().out


# Row 2: the control.


@pytest.fixture
def windows(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    """A Windows with a curl.exe; returns the plugin binary next to it."""
    system = tmp_path / "Windows" / "System32"
    system.mkdir(parents=True)
    (system / "curl.exe").write_bytes(planted.PE_MAGIC)
    monkeypatch.setattr(net.sys, "platform", "win32")
    monkeypatch.setenv("SystemRoot", str(tmp_path / "Windows"))
    plug = tmp_path / "plug.vst3"
    plug.write_bytes(planted.PE_MAGIC)
    return plug


def dumps(plug: tuple[str, ...], curl: tuple[str, ...]) -> dict[str, dict[str, str]]:
    files = {"plug.vst3": planted.dumpbin(plug), "curl.exe": planted.dumpbin(curl)}
    return {"dumpbin": files}


def test_the_control_is_refused_and_the_clean_plugin_passes(windows, capsys) -> None:
    tools = dumps(planted.CLEAN_DLLS, NETWORK_DLLS)
    code, out = run(capsys, tools, "--binary", windows, "--control")
    assert code == 0, out
    assert "control: curl.exe: imports the library WS2_32.dll" in out
    assert str(windows.parent) not in out, "a full path was printed"


def test_a_control_that_passes_fails_the_check(windows, capsys) -> None:
    tools = dumps(planted.CLEAN_DLLS, planted.CLEAN_DLLS)
    code, out = run(capsys, tools, "--binary", windows, "--control")
    assert code == 1, out
    assert "control" in out and "WS2_32.dll" in out


def test_a_control_refused_only_for_a_string_fails_the_check(windows, capsys) -> None:
    curl = windows.parent / "Windows" / "System32" / "curl.exe"
    curl.write_bytes(planted.PE_MAGIC + b"\0ws2_32.dll\0")
    tools = dumps(planted.CLEAN_DLLS, planted.CLEAN_DLLS)
    code, out = run(capsys, tools, "--binary", windows, "--control")
    assert code == 1, out


def test_a_good_control_does_not_hide_a_bad_plugin(windows, capsys) -> None:
    tools = dumps(NETWORK_DLLS, NETWORK_DLLS)
    code, out = run(capsys, tools, "--binary", windows, "--control")
    assert code == 1, out
    assert "plug.vst3: imports the library WS2_32.dll" in out


@pytest.mark.parametrize("gone", ["file", "variable"])
def test_a_missing_control_is_exit_2(
    windows, capsys, monkeypatch: pytest.MonkeyPatch, gone: str
) -> None:
    if gone == "file":
        (windows.parent / "Windows" / "System32" / "curl.exe").unlink()
    else:
        monkeypatch.delenv("SystemRoot")
    tools = dumps(planted.CLEAN_DLLS, NETWORK_DLLS)
    code, out = run(capsys, tools, "--binary", windows, "--control")
    assert code == 2, out
    assert "control" in out


def test_the_mac_control_is_the_systems_curl(
    tmp_path: Path, capsys, monkeypatch: pytest.MonkeyPatch
) -> None:
    curl = tmp_path / "curl"
    curl.write_bytes(planted.UNIVERSAL_MAGIC)
    plug = tmp_path / "plug"
    plug.write_bytes(planted.UNIVERSAL_MAGIC)
    monkeypatch.setattr(net.sys, "platform", "darwin")
    monkeypatch.setattr(net, "UNIX_CURL", curl)
    tools = {
        "otool": {"curl": planted.OTOOL + CURL_LIBRARY, "plug": planted.OTOOL},
        "nm": {"curl": planted.NM_MAC, "plug": planted.NM_MAC},
    }
    code, out = run(capsys, tools, "--binary", plug, "--control")
    assert code == 0, out
    assert "control: curl: imports the library libcurl.4.dylib" in out
    tools["otool"]["curl"] = planted.OTOOL
    code, out = run(capsys, tools, "--binary", plug, "--control")
    assert code == 1, out


def test_the_control_needs_binaries_to_check(capsys) -> None:
    with pytest.raises(SystemExit) as exit_info:
        net.main(["--sources", "--control"])
    assert exit_info.value.code == 2


# Row 6 on macOS (row 8): a library or class that is only named.


@pytest.mark.parametrize("encode", [str.encode, planted.wide], ids=["ascii", "utf16"])
@pytest.mark.parametrize(
    ("text", "code"),
    [
        ("/System/Library/Frameworks/CFNetwork.framework/CFNetwork", 1),
        ("/System/Library/Frameworks/Network.framework/Versions/A/Network", 1),
        ("WebKit.framework", 1),
        ("libcurl.4.dylib", 1),
        ("NSURLSession", 1),
        ("/System/Library/Frameworks/NetworkExtension.framework/NetworkExtension", 0),
        ("/System/Library/Frameworks/Cocoa.framework/Cocoa", 0),
        ("the network was taken out", 0),
        ("libcurlicue", 0),
    ],
)
def test_a_name_in_a_mach_o_counts(
    tmp_path: Path, capsys, encode, text: str, code: int
) -> None:
    data = planted.MACHO_MAGIC + b"\x01\x02" + encode(text) + b"\0\0\x03"
    got, out = planted.macho(tmp_path, capsys, data=data)
    assert got == code, out


# Bundles: what is shipped is a folder.


def bundle(root: Path, name: str, files: dict[str, bytes]) -> Path:
    for inner, data in files.items():
        path = root / name / "Contents" / inner
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return root / name


def test_every_binary_of_a_bundle_is_checked(tmp_path: Path, capsys) -> None:
    plug = bundle(
        tmp_path,
        "Kick.vst3",
        {
            "x86_64-win/Kick.vst3": planted.PE_MAGIC,
            "Resources/moduleinfo.json": b"{}",
            "Resources/helper.dll": planted.PE_MAGIC,
        },
    )
    clean = planted.dumpbin(planted.CLEAN_DLLS)
    tools = {"dumpbin": {"Kick.vst3": clean, "helper.dll": clean}}
    code, out = run(capsys, tools, "--binary", plug)
    assert code == 0, out
    assert "Kick.vst3/Kick.vst3 (PE) libraries: KERNEL32.dll" in out
    assert "moduleinfo" not in out
    tools["dumpbin"]["helper.dll"] = planted.dumpbin(NETWORK_DLLS)
    code, out = run(capsys, tools, "--binary", plug)
    assert code == 1, out
    assert "Kick.vst3/helper.dll: imports the library WS2_32.dll" in out


@pytest.mark.parametrize(
    "files",
    [
        {"Resources/moduleinfo.json": b"{}"},
        {"MacOS/Kick": b"not a binary"},
        {"MacOS/Kick": planted.MACHO_MAGIC, "MacOS/other": b"?"},
        {"MacOS/Kick": planted.MACHO_MAGIC, "Frameworks/x.dylib": b"?"},
    ],
    ids=["no-binary", "unknown", "unknown-next-to-a-good-one", "unknown-library"],
)
def test_a_bundle_that_cannot_be_read_whole_is_exit_2(
    tmp_path: Path, capsys, files: dict
) -> None:
    plug = bundle(tmp_path, "Kick.vst3", files)
    tools = {"otool": {"Kick": planted.OTOOL}, "nm": {"Kick": planted.NM_MAC}}
    code, out = run(capsys, tools, "--binary", plug)
    assert code == 2, out


# The listing tool of the ctest no_network_binaries.


def listing_tool(tmp_path: Path, linker: Path | str, msvc: str, path: Path) -> str:
    cmake = shutil.which("cmake")
    if cmake is None:
        pytest.skip("no cmake on the path")
    script = tmp_path / "ask.cmake"
    module = (REPO / "cmake" / "ListingTool.cmake").as_posix()
    script.write_text(
        f'include("{module}")\nkm_listing_tool(_tool)\nmessage(STATUS "got=${{_tool}}")\n',
        encoding="utf-8",
    )
    linker_text = linker.as_posix() if isinstance(linker, Path) else linker
    done = subprocess.run(
        [cmake, f"-DMSVC={msvc}", f"-DCMAKE_LINKER={linker_text}", "-P", str(script)],
        capture_output=True,
        text=True,
        check=False,
        env={**os.environ, "PATH": str(path)},
    )
    assert done.returncode == 0, done.stderr
    return done.stdout.split("got=", 1)[1].strip()


def plant_dumpbin(folder: Path) -> Path:
    folder.mkdir(parents=True)
    tool = folder / ("dumpbin.exe" if os.name == "nt" else "dumpbin")
    tool.write_bytes(b"")
    tool.chmod(0o755)
    return tool


def test_dumpbin_next_to_the_linker_comes_before_the_path(tmp_path: Path) -> None:
    beside = plant_dumpbin(tmp_path / "Host x64")
    other = plant_dumpbin(tmp_path / "path")
    linker = beside.parent / "link.exe"
    got = listing_tool(tmp_path, linker, "1", other.parent)
    assert got == f"--tool;{beside.as_posix()}"
    beside.unlink()
    got = listing_tool(tmp_path, linker, "1", other.parent)
    assert got == f"--tool;{other.as_posix()}"


@pytest.mark.parametrize("linker", ["", "nowhere/link.exe"])
def test_without_dumpbin_msvc_still_asks_for_it(
    tmp_path: Path, capsys, linker: str
) -> None:
    empty = tmp_path / "path"
    empty.mkdir()
    got = listing_tool(tmp_path, linker, "1", empty)
    assert got == "--tool;dumpbin"
    # The checker then fails and does not take the objdump that is there.
    plug = tmp_path / "plug.dll"
    plug.write_bytes(planted.PE_MAGIC)
    tools = {"objdump": {"plug.dll": "  DLL Name: KERNEL32.dll\n"}}
    code, out = run(capsys, tools, "--binary", plug, *got.split(";"))
    assert code == 2, out
    assert "dumpbin is missing" in out


def test_other_compilers_leave_the_choice_to_the_checker(tmp_path: Path) -> None:
    empty = tmp_path / "path"
    empty.mkdir()
    assert listing_tool(tmp_path, "", "", empty) == ""


def test_the_probe_folder_uses_the_module() -> None:
    text = (REPO / "plugin" / "probe" / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "include(ListingTool)" in text
    assert "km_listing_tool(_km_listing_tool)" in text
    assert "${_km_listing_tool})" in text


# The workflow steps.


def steps_of(workflow: str) -> list[dict]:
    parsed = yaml.safe_load((WORKFLOWS / workflow).read_text(encoding="utf-8"))
    return parsed["jobs"]["build"]["steps"]


def the_step(workflow: str) -> tuple[int, dict]:
    found = [
        (i, s)
        for i, s in enumerate(steps_of(workflow))
        if "check_no_network.py" in str(s.get("run", ""))
    ]
    assert len(found) == 1, f"{workflow}: {len(found)} steps run the checker"
    return found[0]


def index_of(workflow: str, text: str) -> int:
    return next(
        i for i, s in enumerate(steps_of(workflow)) if text in str(s.get("name", ""))
    )


@pytest.mark.parametrize("workflow", ["ci.yml", "release.yml"])
def test_the_step_gates_on_both_systems_with_the_control(workflow: str) -> None:
    _, step = the_step(workflow)
    # No condition: the macOS build runs it too (row 8), and nothing lets a failure pass.
    assert "if" not in step and "continue-on-error" not in step
    assert step["shell"] == "bash"
    assert "--binary" in step["run"] and "--control" in step["run"]
    assert "${{ steps.vst3.outputs.path }}" in str(step["env"])


def test_ci_checks_all_three_binaries_before_the_upload() -> None:
    index, step = the_step("ci.yml")
    assert "km_plugin_probe" in step["run"] and "Standalone" in step["run"]
    assert index_of("ci.yml", "Locate VST3") < index < index_of("ci.yml", "Upload VST3")


def test_release_checks_the_bundle_before_it_is_packaged() -> None:
    index, _ = the_step("release.yml")
    packages = [
        i
        for i, s in enumerate(steps_of("release.yml"))
        if str(s.get("name", "")).startswith("Package")
    ]
    assert packages and index < min(packages)


@pytest.mark.skipif(os.name == "nt", reason="the stand-in for python is a sh script")
@pytest.mark.parametrize("workflow", ["ci.yml", "release.yml"])
@pytest.mark.parametrize("system", ["Windows", "macOS"])
@pytest.mark.parametrize("code", [0, 1, 2])
def test_the_step_reports_and_keeps_the_exit_code(
    tmp_path: Path, workflow: str, system: str, code: int
) -> None:
    fake = tmp_path / "bin" / "python"
    fake.parent.mkdir()
    fake.write_text(
        f'#!/bin/sh\nfor a in "$@"; do echo "arg:$a"; done\nexit {code}\n',
        encoding="utf-8",
    )
    fake.chmod(0o755)
    out = "build/plugin/KicksMachine_artefacts/Release"
    for path in (
        [f"{out}/Standalone/KicksMachine.exe", "build/plugin/probe/km_plugin_probe.exe"]
        if system == "Windows"
        else [
            f"{out}/Standalone/KicksMachine.app/x",
            "build/plugin/probe/km_plugin_probe",
        ]
    ):
        (tmp_path / path).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / path).write_bytes(b"")
    summary = tmp_path / "summary.md"
    _, step = the_step(workflow)
    done = subprocess.run(
        ["bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", step["run"]],
        cwd=tmp_path,
        capture_output=True,
        text=True,
        check=False,
        env={
            **os.environ,
            "PATH": f"{fake.parent}{os.pathsep}{os.environ['PATH']}",
            "RUNNER_OS": system,
            "VST3": "build/a dir/KicksMachine.vst3",
            "GITHUB_STEP_SUMMARY": str(summary),
        },
    )
    assert done.returncode == code, done.stderr
    args = [a.removeprefix("arg:") for a in done.stdout.splitlines()]
    expected = [
        "scripts/check_no_network.py",
        "--binary",
        "build/a dir/KicksMachine.vst3",
    ]
    if workflow == "ci.yml" and system == "Windows":
        expected += [
            f"{out}/Standalone/KicksMachine.exe",
            "build/plugin/probe/km_plugin_probe.exe",
        ]
    elif workflow == "ci.yml":
        expected += [
            f"{out}/Standalone/KicksMachine.app",
            "build/plugin/probe/km_plugin_probe",
        ]
    expected += ["--control"]
    # On Windows dumpbin is asked for by name, so an objdump on the path never stands in.
    expected += ["--tool", "dumpbin"] if system == "Windows" else []
    assert args == expected
    # Row 7: the whole report is in the job summary, also when the check failed.
    text = summary.read_text(encoding="utf-8")
    assert all(line in text for line in done.stdout.splitlines())


def test_this_file_runs_the_real_control_where_it_can() -> None:
    """The control on this machine's own curl, with this machine's tools (row 2)."""
    if sys.platform not in ("win32", "darwin"):
        pytest.skip("the control is defined for Windows and macOS")
    if sys.platform == "win32" and shutil.which("dumpbin") is None:
        pytest.skip("no dumpbin outside the developer environment")
    done = subprocess.run(
        [sys.executable, str(net.__file__), "--binary", sys.executable, "--control"],
        capture_output=True,
        text=True,
        check=False,
        timeout=120,
    )
    # The interpreter itself may be a stub or use the network; only the control counts here.
    assert "control: curl" in done.stdout
    assert "imports the library" in done.stdout.split("control: curl", 1)[1]
