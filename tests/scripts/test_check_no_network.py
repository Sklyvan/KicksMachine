"""P5-PRV-001 rows 2 to 6 (amendment A4: Linux): the no-network checker on planted trees, planted
tool listings and synthetic binaries, and on the repository.

No binary is committed: a "binary" here is a file with the right magic number, and the listing tools
are small scripts written into the temp folder that print what the test wrote.
"""

from __future__ import annotations

import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_no_network.py"

_spec = importlib.util.spec_from_file_location("check_no_network", SCRIPT)
assert _spec and _spec.loader
net = importlib.util.module_from_spec(_spec)
sys.modules["check_no_network"] = net
_spec.loader.exec_module(net)

# Source, build file and preset scan.

CMAKE = """juce_add_plugin(KicksMachine
    COMPANY_WEBSITE "https://github.com/Sklyvan/KicksMachine"
    VERSION 1.0)
target_compile_definitions(KicksMachine PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(KicksMachine PRIVATE km::engine juce::juce_audio_utils)
"""


def plant(
    root: Path, files: dict[str, bytes] | None = None, cmake: str = CMAKE
) -> Path:
    tree = {
        "plugin/Source/engine/Engine.cpp": b"// A clean file.\nint f() { return 0; }\n",
        "plugin/probe/ProbeMain.cpp": b"int main() {}\n",
        "plugin/presets/one.json": b'{"metadata": {"description": "a kick"}}\n',
        "plugin/CMakeLists.txt": cmake.encode(),
        **(files or {}),
    }
    for name, data in tree.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return root


def sources(root: Path, capsys: pytest.CaptureFixture[str]) -> tuple[int, str]:
    code = net.main(["--sources", "--root", str(root)])
    return code, capsys.readouterr().out


def test_a_clean_tree_passes(tmp_path: Path, capsys) -> None:
    code, out = sources(plant(tmp_path), capsys)
    assert code == 0, out


@pytest.mark.parametrize(
    "name, data, line",
    [
        ("plugin/Source/dsp/a.cpp", b"int HTTP = 1;\n", 1),
        ("plugin/Source/dsp/b.h", b"\n\nclass WebSocket;\n", 3),
        ("plugin/Source/plugin/c.cpp", b"#include <libCurl.h>\n", 1),
        ("plugin/Source/engine/d.cpp", b"int x;\n// see HtTp\n", 2),
        ("plugin/Source/engine/e.cpp", b'auto s = "a socket";\n', 1),
        ("plugin/Source/plugin/f.mm", b"curl\n", 1),
        ("plugin/Source/plugin/g.inl", b"curl\n", 1),
        ("plugin/Source/plugin/NOTES", b"curl\n", 1),
        ("plugin/Source/dsp/h.cpp", b"int x;\r\nint socket_;\r\n", 2),
        ("plugin/Source/dsp/i.cpp", b"\xef\xbb\xbfhttp\n", 1),
        ("plugin/Source/dsp/j.cpp", b"\xff\xfe\x80 \xc3\n\x80socket\xff\n", 2),
        ("plugin/Source/dsp/k.cpp", "int x;\nhttp\n".encode("utf-16"), 2),
        ("plugin/Source/new/deeper/l.cpp", b"http\n", 1),
        ("plugin/probe/RunProbe.cmake", b"# curl\n", 1),
        ("plugin/probe/CMakeLists.txt", b"    JUCE_USE_CURL=0 http\n", 1),
        ("plugin/Source/engine/CMakeLists.txt", b"# no socket here\n", 1),
    ],
)
def test_source_scan_finds_each_planted_word(
    tmp_path: Path, capsys, name: str, data: bytes, line: int
) -> None:
    code, out = sources(plant(tmp_path, {name: data}), capsys)
    assert code == 1, out
    assert f"{name}:{line}:" in out
    assert str(tmp_path) not in out


@pytest.mark.parametrize("kind", ["file", "folder"])
def test_source_scan_follows_symlinks(tmp_path: Path, capsys, kind: str) -> None:
    root = plant(tmp_path / "repo")
    outside = tmp_path / "outside"
    outside.mkdir()
    (outside / "net.cpp").write_bytes(b"socket\n")
    target, link = outside, root / "plugin/Source/linked"
    if kind == "file":
        target, link = outside / "net.cpp", root / "plugin/Source/linked.cpp"
    try:
        link.symlink_to(target, target_is_directory=kind == "folder")
    except OSError:
        pytest.skip("this system does not allow symbolic links")
    code, out = sources(root, capsys)
    assert code == 1, out
    assert "plugin/Source/linked" in out


def test_a_symlink_loop_ends(tmp_path: Path, capsys) -> None:
    root = plant(tmp_path)
    try:
        (root / "plugin/Source/engine/loop").symlink_to(
            root / "plugin/Source", target_is_directory=True
        )
    except OSError:
        pytest.skip("this system does not allow symbolic links")
    code, out = sources(root, capsys)
    assert code == 0, out


def test_a_file_that_cannot_be_read_is_not_a_pass(tmp_path: Path, capsys) -> None:
    root = plant(tmp_path)
    try:
        (root / "plugin/Source/gone.cpp").symlink_to(root / "no-such-file")
    except OSError:
        pytest.skip("this system does not allow symbolic links")
    code, out = sources(root, capsys)
    assert code == 2, out


@pytest.mark.parametrize(
    "missing",
    ["plugin/Source", "plugin/probe", "plugin/presets", "plugin/CMakeLists.txt"],
)
def test_nothing_to_scan_is_not_a_pass(tmp_path: Path, capsys, missing: str) -> None:
    root = plant(tmp_path)
    path = root / missing
    if path.is_dir():
        shutil.rmtree(path)
    else:
        path.unlink()
    code, out = sources(root, capsys)
    assert code == 2, out


@pytest.mark.parametrize(
    "cmake",
    [
        CMAKE + 'set(SECOND "https://example.org")\n',
        CMAKE + "# https://example.org\n",
        CMAKE.replace("JUCE_USE_CURL=0", "JUCE_USE_CURL=1"),
        CMAKE.replace("JUCE_USE_CURL=0", "JUCE_USE_CURL=0 # off"),
        CMAKE.replace("JUCE_USE_CURL=0\n", "JUCE_USE_CURL=0)\n"),
        CMAKE.replace("    JUCE_USE_CURL=0\n", ""),
        CMAKE.replace("    JUCE_WEB_BROWSER=0\n", ""),
        CMAKE.replace("JUCE_WEB_BROWSER=0", "# JUCE_WEB_BROWSER=0"),
        CMAKE + "target_compile_definitions(x PUBLIC JUCE_WEB_BROWSER=1)\n",
        CMAKE + "target_link_libraries(KicksMachine PRIVATE juce::juce_osc)\n",
        CMAKE + "target_link_libraries(KicksMachine PRIVATE juce_analytics)\n",
        CMAKE + "target_link_libraries(x PRIVATE juce::juce_product_unlocking)\n",
    ],
)
def test_build_file_scan_fails_each_planted_defect(
    tmp_path: Path, capsys, cmake: str
) -> None:
    code, out = sources(plant(tmp_path, cmake=cmake), capsys)
    assert code == 1, out
    assert "plugin/CMakeLists.txt" in out


def test_a_word_in_a_preset_fails(tmp_path: Path, capsys) -> None:
    data = b'{\n "metadata": {"description": "see HTTP"}\n}\n'
    code, out = sources(plant(tmp_path, {"plugin/presets/bad.json": data}), capsys)
    assert code == 1, out
    assert "plugin/presets/bad.json:2:" in out


def test_cmake_and_scripts_folders_are_not_scanned(tmp_path: Path, capsys) -> None:
    files = {"cmake/Net.cmake": b"socket\n", "scripts/get.py": b"http\n"}
    code, out = sources(plant(tmp_path, files), capsys)
    assert code == 0, out


def test_the_repository_sources_pass() -> None:
    done = subprocess.run(
        [sys.executable, str(SCRIPT), "--sources"],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    assert done.returncode == 0, done.stdout


# Binaries: planted listings.

PE_MAGIC = b"MZ" + bytes(0x3A) + (0x40).to_bytes(4, "little") + b"PE\0\0" + bytes(64)
ELF_MAGIC = b"\x7fELF\x02\x01\x01" + bytes(64)
MACHO_MAGIC = b"\xcf\xfa\xed\xfe" + bytes(64)
CPU = {"x86_64": (0x01000007, 3), "arm64": (0x0100000C, 0), "arm64e": (0x0100000C, 2)}


def thin(arch: str, order: str = "little") -> bytes:
    magic = b"\xcf\xfa\xed\xfe" if order == "little" else b"\xfe\xed\xfa\xcf"
    return magic + b"".join(n.to_bytes(4, order) for n in CPU[arch]) + bytes(52)


def universal(parts: list[tuple[str, bytes]], wide: bool = False) -> bytes:
    """A universal Mach-O file of (architecture, thin file), as lipo writes it."""
    size = 8 if wide else 4
    head = (b"\xca\xfe\xba\xbf" if wide else b"\xca\xfe\xba\xbe") + len(parts).to_bytes(
        4, "big"
    )
    body, start = b"", 4096
    for arch, data in parts:
        head += b"".join(n.to_bytes(4, "big") for n in CPU[arch])
        head += (start + len(body)).to_bytes(size, "big")
        head += len(data).to_bytes(size, "big") + (12).to_bytes(4, "big")
        head += bytes(4) if wide else b""
        body += data + bytes(-len(data) % 4096)
    return head.ljust(start, b"\0") + body


UNIVERSAL_MAGIC = universal([(a, thin(a)) for a in ("x86_64", "arm64")])


def fake_tool(folder: Path, name: str, listing: str, code: int = 0) -> str:
    """A program called ``name`` that prints ``listing`` and returns ``code``."""
    folder.mkdir(parents=True, exist_ok=True)
    data = folder / f"{name}.txt"
    data.write_bytes(listing.encode("utf-8"))
    program = folder / f"{name}.py"
    program.write_text(
        "import sys\n"
        f"sys.stdout.buffer.write(open({str(data)!r}, 'rb').read())\n"
        f"sys.exit({code})\n",
        encoding="utf-8",
    )
    if os.name == "nt":
        wrapper = folder / f"{name}.cmd"
        wrapper.write_text(f'@"{sys.executable}" "{program}"\n', encoding="utf-8")
    else:
        wrapper = folder / name
        wrapper.write_text(
            f'#!/bin/sh\nexec "{sys.executable}" "{program}"\n', encoding="utf-8"
        )
        wrapper.chmod(0o755)
    return str(wrapper)


@pytest.fixture
def no_tools_on_path(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    empty = tmp_path / "path"
    empty.mkdir()
    monkeypatch.setenv("PATH", str(empty))
    return empty


def binary(
    tmp_path: Path,
    capsys: pytest.CaptureFixture[str],
    data: bytes,
    listings: dict[str, str],
    name: str = "plug.bin",
) -> tuple[int, str]:
    """The checker with only the tools of ``listings`` installed, each printing its text. No process
    is started; the tests that run real tool programs use ``fake_tool``."""
    path = tmp_path / name
    path.write_bytes(data)

    def run(command: list[str], **_: object) -> subprocess.CompletedProcess[bytes]:
        return subprocess.CompletedProcess(
            command, 0, listings[command[0]].encode("utf-8"), b""
        )

    with pytest.MonkeyPatch.context() as patch:
        patch.setattr(net.shutil, "which", lambda n: n if n in listings else None)
        patch.setattr(net.subprocess, "run", run)
        code = net.main(["--binary", str(path)])
    out = capsys.readouterr().out
    assert str(tmp_path) not in out, "a full path was printed"
    return code, out


@pytest.mark.parametrize(
    "data, listings",
    [
        (PE_MAGIC, ["dumpbin"]),
        (MACHO_MAGIC, ["otool", "nm"]),
        (ELF_MAGIC, ["readelf", "nm"]),
    ],
    ids=["pe", "mach-o", "elf"],
)
def test_tools_given_by_path_are_run(
    tmp_path: Path, capsys, no_tools_on_path: Path, data: bytes, listings: list
) -> None:
    texts = {
        "dumpbin": dumpbin(CLEAN_DLLS),
        "otool": OTOOL,
        "readelf": readelf(*CLEAN_SO),
        "nm": NM_MAC if data == MACHO_MAGIC else NM_ELF,
    }
    path = tmp_path / "plug.bin"
    path.write_bytes(data)
    args = ["--binary", str(path)]
    for tool in listings:
        args += ["--tool", fake_tool(tmp_path / "tools", tool, texts[tool])]
    assert net.main(args) == 0, capsys.readouterr().out


def dumpbin(normal: tuple[str, ...], delayed: tuple[str, ...] = ()) -> str:
    def table(names: tuple[str, ...]) -> str:
        return "".join(
            f"    {n}\n             1800A1000 Import Address Table\n"
            "                     0 time date stamp\n\n"
            "                          2B1 GetLastError\n"
            "                        Ordinal   115\n\n"
            for n in names
        )

    text = (
        "Microsoft (R) COFF/PE Dumper Version 14.44.35211.0\n"
        "Copyright (C) Microsoft Corporation.  All rights reserved.\n\n\n"
        "Dump of file D:\\work\\tree\\KicksMachine.vst3\n\n"
        "File Type: DLL\n\n"
        "  Section contains the following imports:\n\n" + table(normal)
    )
    if delayed:
        text += "  Section contains the following delay load imports:\n\n"
        text += table(delayed)
    return (text + "  Summary\n\n        1000 .data\n").replace("\n", "\r\n")


CLEAN_DLLS = ("KERNEL32.dll", "USER32.dll", "api-ms-win-crt-heap-l1-1-0.dll")


def test_a_clean_dumpbin_listing_passes(tmp_path: Path, capsys) -> None:
    code, out = binary(tmp_path, capsys, PE_MAGIC, {"dumpbin": dumpbin(CLEAN_DLLS)})
    assert code == 0, out
    assert "KERNEL32.dll" in out, "the import list is not reported"


@pytest.mark.parametrize(
    "dll",
    [
        "WS2_32.dll",
        "Ws2_32.DLL",
        "wsock32.dll",
        "mswsock.dll",
        "WININET.dll",
        "winhttp.dll",
        "urlmon.dll",
        "IPHLPAPI.DLL",
        "DNSAPI.dll",
        "NETAPI32.dll",
        "HTTPAPI.dll",
        "webservices.dll",
        "RASAPI32.dll",
        "WLDAP32.dll",
        "libcurl-4.dll",
        "curl.dll",
    ],
)
@pytest.mark.parametrize("delayed", [False, True])
def test_a_denied_dll_fails_in_either_table(
    tmp_path: Path, capsys, dll: str, delayed: bool
) -> None:
    listing = dumpbin(CLEAN_DLLS, (dll,)) if delayed else dumpbin((*CLEAN_DLLS, dll))
    code, out = binary(tmp_path, capsys, PE_MAGIC, {"dumpbin": listing})
    assert code == 1, out
    assert dll in out


def test_a_longer_name_that_contains_a_denied_one_passes(
    tmp_path: Path, capsys
) -> None:
    listing = dumpbin((*CLEAN_DLLS, "myws2_32x.dll", "xwininet.dll", "socketry.dll"))
    code, out = binary(tmp_path, capsys, PE_MAGIC, {"dumpbin": listing})
    assert code == 0, out


def test_a_localised_and_reordered_listing_still_parses(tmp_path: Path, capsys) -> None:
    listing = (
        "  Zusammenfassung\n\n        1000 .data\n\n"
        "  Abschnitt mit verzoegert geladenen Importen:\n\n    WINHTTP.dll\n"
        "  Abschnitt enthaelt folgende Importe:\n\n    KERNEL32.dll\n"
    )
    code, out = binary(tmp_path, capsys, PE_MAGIC, {"dumpbin": listing})
    assert code == 1, out
    assert "WINHTTP.dll" in out


@pytest.mark.parametrize("tool", ["objdump", "llvm-objdump"])
def test_objdump_is_the_fallback(tmp_path: Path, capsys, tool: str) -> None:
    clean = "The Import Tables:\n  DLL Name: KERNEL32.dll\n\tHint/Ord  Name\n"
    code, out = binary(tmp_path, capsys, PE_MAGIC, {tool: clean})
    assert code == 0, out
    dirty = clean + "\tDLL Name: WS2_32.dll\n"
    code, out = binary(tmp_path, capsys, PE_MAGIC, {tool: dirty})
    assert code == 1, out


def test_tools_on_the_path_are_found_and_dumpbin_comes_first(
    tmp_path: Path, capsys, no_tools_on_path: Path
) -> None:
    path = tmp_path / "plug.dll"
    path.write_bytes(PE_MAGIC)
    fake_tool(no_tools_on_path, "llvm-objdump", "  DLL Name: WS2_32.dll\n")
    assert net.main(["--binary", str(path)]) == 1
    fake_tool(no_tools_on_path, "dumpbin", dumpbin(CLEAN_DLLS))
    assert net.main(["--binary", str(path)]) == 0


# Row 6: a library loaded by name at run time has no import entry.


def wide(text: str) -> bytes:
    return text.encode("utf-16-le")


@pytest.mark.parametrize("encode", [str.encode, wide], ids=["ascii", "utf16"])
@pytest.mark.parametrize(
    "text",
    [
        "wininet.dll",
        "WinInet.DLL",
        "wininet",
        "C:\\Windows\\System32\\ws2_32.dll",
        "iphlpapi.dll",
        "ws2_32",
        "webservices.dll",
        "libcurl-4.dll",
        "libcurl",
        "please load winhttp.dll now",
    ],
)
def test_a_denied_name_as_a_string_fails(
    tmp_path: Path, capsys, encode, text: str
) -> None:
    blob = PE_MAGIC + b"\x01\x02" + encode(text) + b"\0\0\x03"
    code, out = binary(tmp_path, capsys, blob, {"dumpbin": dumpbin(CLEAN_DLLS)})
    assert code == 1, out


@pytest.mark.parametrize("encode", [str.encode, wide], ids=["ascii", "utf16"])
@pytest.mark.parametrize(
    "text",
    [
        "kernel32.dll",
        "myws2_32x.dll",
        "my-wininet.dll",
        "wininet.dllx",
        "webservices",
        "wininet was taken out",
        "XConnectionNumber",
        "socket",
    ],
)
def test_other_strings_pass(tmp_path: Path, capsys, encode, text: str) -> None:
    blob = PE_MAGIC + b"\x01\x02" + encode(text) + b"\0\0\x03"
    code, out = binary(tmp_path, capsys, blob, {"dumpbin": dumpbin(CLEAN_DLLS)})
    assert code == 0, out


def test_urls_are_listed_and_never_fail(tmp_path: Path, capsys) -> None:
    blob = PE_MAGIC + b"\0http://www.w3.org/2000/svg\0"
    blob += wide("https://example.org/vendor") + b"\0\0"
    code, out = binary(tmp_path, capsys, blob, {"dumpbin": dumpbin(CLEAN_DLLS)})
    assert code == 0, out
    assert "http://www.w3.org/2000/svg" in out
    assert "https://example.org/vendor" in out


# Mach-O: otool -L and nm -u.

OTOOL = """/work/tree/build/KicksMachine:
\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1351.0.0)
\t/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa (compatibility version 1.0.0)
\t/System/Library/Frameworks/NetworkExtension.framework/Versions/A/NetworkExtension (x)
\t@rpath/curlicue.framework/curlicue (compatibility version 1.0.0)
"""
NM_MAC = """_malloc
_socketpair
_XConnectionNumber
_objc_msgSend
_OBJC_CLASS_$_NSObject
"""


def macho(
    tmp_path: Path, capsys, otool: str = OTOOL, nm: str = NM_MAC, data=MACHO_MAGIC
) -> tuple[int, str]:
    return binary(tmp_path, capsys, data, {"otool": otool, "nm": nm})


def test_a_clean_mach_o_passes(tmp_path: Path, capsys) -> None:
    code, out = macho(tmp_path, capsys)
    assert code == 0, out
    assert "/work/tree" not in out


@pytest.mark.parametrize(
    "library",
    [
        "/System/Library/Frameworks/CFNetwork.framework/Versions/A/CFNetwork",
        "/System/Library/Frameworks/Network.framework/Versions/A/Network",
        "/System/Library/Frameworks/WebKit.framework/Versions/A/WebKit",
        "/usr/lib/libcurl.4.dylib",
    ],
)
def test_a_denied_mac_library_fails(tmp_path: Path, capsys, library: str) -> None:
    line = f"\t{library} (compatibility version 1.0.0, current version 2.0.0)\n"
    code, out = macho(tmp_path, capsys, otool=OTOOL + line)
    assert code == 1, out


@pytest.mark.parametrize(
    "symbol",
    [
        "_socket",
        "_connect",
        "_connect$UNIX2003",
        "_getaddrinfo",
        "_gethostbyname",
        "_CFReadStreamCreateForHTTPRequest",
        "_OBJC_CLASS_$_NSURLSession",
        "_OBJC_CLASS_$_NSURLSessionConfiguration",
    ],
)
def test_a_denied_mac_symbol_fails(tmp_path: Path, capsys, symbol: str) -> None:
    code, out = macho(tmp_path, capsys, nm=f"{NM_MAC}                 U {symbol}\n")
    assert code == 1, out


def test_a_universal_binary_is_read_per_architecture(tmp_path: Path, capsys) -> None:
    nm = "".join(
        f"\n/work/tree/plug (for architecture {a}):\n{NM_MAC}"
        for a in ("x86_64", "arm64")
    )
    otool = OTOOL + OTOOL.replace(":\n", " (architecture arm64):\n", 1)
    code, out = macho(tmp_path, capsys, otool, nm, UNIVERSAL_MAGIC)
    assert code == 0, out
    code, out = macho(tmp_path, capsys, otool, nm + "_socket\n", UNIVERSAL_MAGIC)
    assert code == 1, out


def universal_run(
    tmp_path: Path, capsys, data: bytes, extra: dict[tuple[str, str], str]
) -> tuple[int, str, set[tuple[str, str]]]:
    """The checker with tools that read the file they are given, as the real ones do when they ignore
    or lack an architecture option: a thin file gives its own listing plus ``extra[tool, arch]``, a
    universal file gives the first architecture only. Also returns what each tool was asked to read."""
    path = tmp_path / "plug"
    path.write_bytes(data)
    asked: set[tuple[str, str]] = set()
    names = {thin(a)[:12]: a for a in CPU} | {thin(a, "big")[:12]: a for a in CPU}

    def run(command: list[str], **_: object) -> subprocess.CompletedProcess[bytes]:
        given = Path(command[-1]).read_bytes()
        start = 4096 if given[:3] == b"\xca\xfe\xba" else 0
        arch = names[given[start : start + 12]]
        asked.add((command[0], arch if start == 0 else "universal"))
        text = {"otool": OTOOL, "nm": NM_MAC}[command[0]]
        text += extra.get((command[0], arch), "")
        return subprocess.CompletedProcess(command, 0, text.encode("utf-8"), b"")

    with pytest.MonkeyPatch.context() as patch:
        patch.setattr(
            net.shutil, "which", lambda n: n if n in ("otool", "nm") else None
        )
        patch.setattr(net.subprocess, "run", run)
        code = net.main(["--binary", str(path)])
    out = capsys.readouterr().out
    assert str(tmp_path) not in out, "a full path was printed"
    return code, out, asked


@pytest.mark.parametrize("wide", [False, True], ids=["fat", "fat64"])
def test_every_architecture_is_given_to_both_tools(
    tmp_path: Path, capsys, wide: bool
) -> None:
    archs = ("x86_64", "arm64", "arm64e")
    data = universal([(a, thin(a)) for a in archs], wide)
    code, out, asked = universal_run(tmp_path, capsys, data, {})
    assert code == 0, out
    assert asked == {(tool, a) for tool in ("otool", "nm") for a in archs}
    for a in archs:
        assert f"plug (Mach-O, {a}) libraries: " in out


@pytest.mark.parametrize("bad", ["x86_64", "arm64"])
@pytest.mark.parametrize(
    "tool, line, reason",
    [
        ("nm", "_socket\n", "imports the call socket"),
        ("nm", "_OBJC_CLASS_$_NSURLSession\n", "imports the call"),
        (
            "otool",
            "\t/System/Library/Frameworks/WebKit.framework/Versions/A/WebKit (x)\n",
            "imports the library WebKit",
        ),
    ],
)
@pytest.mark.parametrize("first", ["x86_64", "arm64"])
def test_a_network_import_in_one_half_is_found(
    tmp_path: Path, capsys, bad: str, tool: str, line: str, reason: str, first: str
) -> None:
    second = "arm64" if first == "x86_64" else "x86_64"
    data = universal([(a, thin(a)) for a in (first, second)])
    code, out, _ = universal_run(tmp_path, capsys, data, {(tool, bad): line})
    assert code == 1, out
    found = [x for x in out.splitlines() if reason in x]
    assert found and all(f"({bad})" in x for x in found), out


GOOD = [(a, thin(a)) for a in ("x86_64", "arm64")]


def hidden(wide: bool = False) -> bytes:
    """Two parts, of which the table counts one."""
    data = universal(GOOD, wide)
    return data[:4] + (1).to_bytes(4, "big") + data[8:]


def test_a_part_that_cannot_be_written_is_not_a_pass(
    tmp_path: Path, capsys, monkeypatch: pytest.MonkeyPatch
) -> None:
    class Full:
        def __enter__(self) -> str:
            return str(tmp_path / "missing")

        def __exit__(self, *_: object) -> None:
            pass

    monkeypatch.setattr(net.tempfile, "TemporaryDirectory", Full)
    code, out, _ = universal_run(tmp_path, capsys, universal(GOOD), {})
    assert code == 2, out


@pytest.mark.parametrize("halves", [("x86_64",), ("arm64",), ("x86_64", "arm64")])
def test_the_control_must_be_refused_in_every_architecture(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, halves: tuple[str, ...]
) -> None:
    curl = tmp_path / "curl"
    curl.write_bytes(universal(GOOD))
    reasons = [f"curl: imports the library libcurl.4.dylib ({a})" for a in halves]
    monkeypatch.setattr(net, "control_binary", lambda: (curl, "libcurl"))
    monkeypatch.setattr(net, "check_binary", lambda *_: ([], reasons))
    assert bool(net.check_control({})) == (len(halves) < 2)


@pytest.mark.parametrize(
    "data",
    [
        universal(GOOD)[:4100],  # the first part is cut off
        universal(GOOD)[:-4090],  # the second part is cut off
        hidden(),  # an arm64 entry after the counted ones (lipo -hideARM64)
        hidden(wide=True),
        universal(GOOD)[:20],  # the table is cut off
        universal([GOOD[0], ("arm64", b"?" * 64)]),  # not a Mach-O file
        universal([GOOD[0], ("arm64", thin("x86_64"))]),  # the table names another one
        universal([GOOD[0], GOOD[0]]),  # one architecture twice
        universal([GOOD[0], ("arm64", b"")]),
        universal([GOOD[0], ("arm64", universal(GOOD))]),  # nested
    ],
    ids=[
        "cut",
        "cut second",
        "hidden",
        "hidden64",
        "cut table",
        "foreign",
        "mislabelled",
        "twice",
        "empty",
        "nested",
    ],
)
def test_a_universal_file_that_cannot_be_read_whole_is_not_a_pass(
    tmp_path: Path, capsys, data: bytes
) -> None:
    code, out, _ = universal_run(tmp_path, capsys, data, {})
    assert code == 2, out


def llvm(name: str) -> str | None:
    folders = sorted(Path("/usr/lib").glob("llvm-*/bin"), reverse=True)
    path = os.pathsep.join([os.environ.get("PATH", ""), *map(str, folders)])
    return shutil.which(name, path=path)


LLVM = {n: llvm(n) for n in ("clang", "ld64.lld", "llvm-otool", "llvm-nm")}


@pytest.mark.skipif(not all(LLVM.values()), reason="needs clang, lld and llvm tools")
@pytest.mark.parametrize("bad", ["x86_64", "arm64", None])
def test_real_universal_libraries(tmp_path: Path, capsys, bad: str | None) -> None:
    """Built and listed by LLVM: socket() in one half only, or in none."""
    (tmp_path / "system.tbd").write_text(
        "--- !tapi-tbd\ntbd-version: 4\ntargets: [ x86_64-macos, arm64-macos ]\n"
        "install-name: /usr/lib/libSystem.B.dylib\nexports:\n"
        "  - targets: [ x86_64-macos, arm64-macos ]\n"
        "    symbols: [ _malloc, _socket, dyld_stub_binder ]\n...\n",
        encoding="utf-8",
    )
    parts = []
    for arch in ("x86_64", "arm64"):
        call = "socket(1, 1, 0);" if arch == bad else ""
        (tmp_path / "f.c").write_text(
            "int socket(int, int, int); void* malloc(unsigned long);\n"
            f"void* f(void) {{ {call} return malloc(4); }}\n",
            encoding="utf-8",
        )
        for tool, options in (
            ("clang", f"-target {arch}-apple-macos11 -c f.c -o f.o"),
            (
                "ld64.lld",
                f"-dylib -arch {arch} -platform_version macos 11 11"
                + " -install_name /x/f.dylib -o f.dylib f.o system.tbd",
            ),
        ):
            done = subprocess.run(
                [str(LLVM[tool]), *options.split()],
                cwd=tmp_path,
                capture_output=True,
                check=False,
            )
            assert done.returncode == 0, done.stderr
        parts.append((arch, (tmp_path / "f.dylib").read_bytes()))
    path = tmp_path / "plug.dylib"
    path.write_bytes(universal(parts))
    tools = ["--tool", str(LLVM["llvm-otool"]), "--tool", str(LLVM["llvm-nm"])]
    code = net.main(["--binary", str(path), *tools])
    out = capsys.readouterr().out
    assert code == (1 if bad else 0), out
    if bad:
        assert f"plug.dylib: imports the call socket ({bad})" in out


# ELF: readelf -d -W and nm -D -u.


def readelf(*libraries: str) -> str:
    text = (
        "\nDynamic section at offset 0x2d88 contains 27 entries:\n"
        "  Tag        Type                         Name/Value\n"
    )
    for name in libraries:
        text += f" 0x0000000000000001 (NEEDED)             Shared library: [{name}]\n"
    return text + " 0x000000000000000c (INIT)               0x1000\n"


CLEAN_SO = ("libfontconfig.so.1", "libasound.so.2", "libc.so.6")
NM_ELF = """                 w __cxa_finalize@GLIBC_2.2.5
                 U malloc@GLIBC_2.2.5
                 U socketpair@GLIBC_2.2.5
                 U XConnectionNumber
                 U snd_seq_connect_from@ALSA_0.9
                 U poll@GLIBC_2.2.5
                 U dladdr@GLIBC_2.34
"""


def elf(
    tmp_path: Path, capsys, libraries=CLEAN_SO, nm: str = NM_ELF
) -> tuple[int, str]:
    listings = {"readelf": readelf(*libraries), "nm": nm}
    return binary(tmp_path, capsys, ELF_MAGIC, listings)


def test_a_clean_elf_with_socketpair_passes(tmp_path: Path, capsys) -> None:
    assert "socketpair@GLIBC_2.2.5" in NM_ELF
    code, out = elf(tmp_path, capsys)
    assert code == 0, out


@pytest.mark.parametrize(
    "symbol",
    [
        "socket",
        "connect",
        "bind",
        "listen",
        "accept",
        "accept4",
        "getaddrinfo",
        "gethostbyname",
        "gethostbyaddr",
        "getnameinfo",
        "getifaddrs",
        "sendto",
        "recvfrom",
        "setsockopt",
        "curl_easy_init",
    ],
)
@pytest.mark.parametrize("suffix", ["", "@GLIBC_2.2.5", "@@GLIBC_2.34"])
def test_a_denied_elf_call_fails(
    tmp_path: Path, capsys, symbol: str, suffix: str
) -> None:
    code, out = elf(
        tmp_path, capsys, nm=f"{NM_ELF}                 U {symbol}{suffix}\n"
    )
    assert code == 1, out
    assert f"call {symbol}\n" in out
    assert "socketpair" not in out


@pytest.mark.parametrize("library", ["libcurl.so.4", "libssl.so.3", "libresolv.so.2"])
def test_a_denied_elf_library_fails(tmp_path: Path, capsys, library: str) -> None:
    code, out = elf(tmp_path, capsys, libraries=(*CLEAN_SO, library))
    assert code == 1, out
    assert library in out


# A check that could not run is never a pass.


@pytest.mark.parametrize(
    "data, listings",
    [
        (PE_MAGIC, {"dumpbin": ""}),
        (PE_MAGIC, {"dumpbin": "\r\n\r\n"}),
        (PE_MAGIC, {"dumpbin": "LINK : fatal error LNK1181: cannot open input file\n"}),
        (MACHO_MAGIC, {"otool": "", "nm": NM_MAC}),
        (MACHO_MAGIC, {"otool": "plug: is not an object file\n", "nm": NM_MAC}),
        (MACHO_MAGIC, {"otool": OTOOL, "nm": ""}),
        (MACHO_MAGIC, {"otool": OTOOL}),
        (ELF_MAGIC, {"readelf": "", "nm": NM_ELF}),
        (
            ELF_MAGIC,
            {"readelf": "There is no dynamic section in this file.\n", "nm": NM_ELF},
        ),
        (ELF_MAGIC, {"readelf": readelf(*CLEAN_SO), "nm": ""}),
        (ELF_MAGIC, {"readelf": readelf(*CLEAN_SO)}),
        (ELF_MAGIC, {"nm": NM_ELF}),
        (ELF_MAGIC, {}),
        (PE_MAGIC, {}),
        (MACHO_MAGIC, {}),
    ],
)
def test_an_empty_listing_or_a_missing_tool_is_exit_2(
    tmp_path: Path, capsys, data: bytes, listings: dict
) -> None:
    code, out = binary(tmp_path, capsys, data, listings)
    assert code == 2, out


def test_a_tool_that_fails_is_exit_2(
    tmp_path: Path, capsys, no_tools_on_path: Path
) -> None:
    path = tmp_path / "plug.dll"
    path.write_bytes(PE_MAGIC)
    tool = fake_tool(tmp_path / "tools", "dumpbin", dumpbin(CLEAN_DLLS), code=3)
    assert net.main(["--binary", str(path), "--tool", tool]) == 2


@pytest.mark.parametrize("tool", ["nowhere/dumpbin", "nowhere/strings"])
def test_a_given_tool_that_cannot_be_used_is_exit_2(
    tmp_path: Path, capsys, no_tools_on_path: Path, tool: str
) -> None:
    # A clean dumpbin on the path does not stand in for the one that was asked for.
    fake_tool(no_tools_on_path, "dumpbin", dumpbin(CLEAN_DLLS))
    path = tmp_path / "plug.dll"
    path.write_bytes(PE_MAGIC)
    assert net.main(["--binary", str(path), "--tool", str(tmp_path / tool)]) == 2
    assert str(tmp_path) not in capsys.readouterr().out


@pytest.mark.parametrize(
    "data",
    [
        b"",
        b"#!/bin/sh\nexec curl\n",
        b"!<arch>\n" + bytes(64),
        b"MZ" + bytes(100),
        b"\xca\xfe\xba\xbe\x00\x00\x00\x41" + bytes(64),  # a Java class file
    ],
)
def test_an_unknown_format_is_exit_2(tmp_path: Path, capsys, data: bytes) -> None:
    listings = {
        "dumpbin": dumpbin(CLEAN_DLLS),
        "readelf": readelf(*CLEAN_SO),
        "otool": OTOOL,
        "nm": NM_ELF,
    }
    code, out = binary(tmp_path, capsys, data, listings)
    assert code == 2, out


def test_an_unreadable_file_is_exit_2_even_next_to_a_good_one(
    tmp_path: Path, capsys, no_tools_on_path: Path
) -> None:
    good = tmp_path / "good.dll"
    good.write_bytes(PE_MAGIC)
    tool = fake_tool(tmp_path / "tools", "dumpbin", dumpbin(CLEAN_DLLS))
    for other in (tmp_path / "missing.dll", tmp_path / "tools"):
        args = ["--binary", str(good), str(other), "--tool", tool]
        assert net.main(args) == 2
    assert str(tmp_path) not in capsys.readouterr().out


def test_no_file_or_no_mode_is_exit_2(capsys) -> None:
    for args in (["--binary"], []):
        with pytest.raises(SystemExit) as exit_info:
            net.main(args)
        assert exit_info.value.code == 2


# Real binaries of the machine running the tests (row 2: the check can fail).


def check_real(path: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--binary", str(path)],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )


def test_the_systems_curl_fails() -> None:
    if sys.platform == "win32":
        curl = Path(os.environ["SystemRoot"]) / "System32" / "curl.exe"
        assert curl.is_file(), "the control binary is missing"
        tools = ("dumpbin", "llvm-objdump", "objdump")
        if not any(shutil.which(t) for t in tools):
            pytest.skip("no PE listing tool on the path")
    else:
        tools = ("otool", "nm") if sys.platform == "darwin" else ("readelf", "nm")
        # A wrapper script in front of curl is not a binary.
        candidates = [Path("/usr/bin/curl"), Path(shutil.which("curl") or "")]
        curl = next(
            (p for p in candidates if p.is_file() and p.read_bytes()[:2] != b"#!"),
            None,
        )
        if curl is None or not all(shutil.which(t) for t in tools):
            pytest.skip("no curl binary or no listing tools")
    done = check_real(curl)
    assert done.returncode == 1, done.stdout
    if sys.platform == "win32":
        assert "ws2_32" in done.stdout.lower()


@pytest.mark.skipif(sys.platform != "linux", reason="a Linux system binary")
def test_a_small_system_binary_passes() -> None:
    small = Path("/usr/bin/true")
    if not small.is_file() or not all(shutil.which(t) for t in ("readelf", "nm")):
        pytest.skip("no /usr/bin/true or no binutils")
    done = check_real(small)
    assert done.returncode == 0, done.stdout
