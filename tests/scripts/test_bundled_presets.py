"""P5-PRE-001 rows 4 and 6 (D-480): the presets inside the binary are the preset files.

``cmake/EmbedPresets.cmake`` is run in its script mode on temporary folders and the C++ it writes is
read back: ``cmake -DOUT=<file.cpp> -DPRESET_DIR=<dir> -P cmake/EmbedPresets.cmake``.
"""

from __future__ import annotations

import importlib.util
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "cmake" / "EmbedPresets.cmake"
PRESETS = REPO / "plugin" / "presets"
RETIRED = REPO / "tests" / "fixtures" / "retired"

_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)

NUMBER = r"(?:0[xX][0-9a-fA-F]+|\d+)[uU]?"
ARRAY = re.compile(
    rf"\b([A-Za-z_]\w*)\s*(?:\[[^\]\n]*\])?\s*=?\s*\{{\s*\{{?\s*"
    rf"((?:{NUMBER}\s*,\s*)*{NUMBER})\s*,?\s*\}}"
)
ID_LITERAL = re.compile(r'"([a-z0-9_]{1,64})"')


def embed(directory: Path, out: Path) -> subprocess.CompletedProcess[str]:
    assert SCRIPT.is_file(), "cmake/EmbedPresets.cmake is missing"
    cmake = shutil.which("cmake")
    assert cmake, "cmake is needed for this test"
    return subprocess.run(
        [
            cmake,
            f"-DOUT={out.as_posix()}",
            f"-DPRESET_DIR={directory.as_posix()}",
            "-P",
            str(SCRIPT),
        ],
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )


def parse(source: str) -> list[tuple[str, bytes]]:
    """(id, bytes) in the order of the table: each id literal and the next byte array it names."""
    code = glue.code_only(source, keep_strings=True)
    code = "\n".join(
        line for line in code.split("\n") if not line.lstrip().startswith("#")
    )
    arrays = {
        name: bytes(
            int(value.rstrip("uU"), 0 if value[:2].lower() == "0x" else 10)
            for value in re.findall(NUMBER, body)
        )
        for name, body in ARRAY.findall(code)
    }
    out = []
    for match in ID_LITERAL.finditer(code):
        used = next(
            (
                word
                for word in re.findall(r"\b[A-Za-z_]\w*\b", code[match.end() :])
                if word in arrays
            ),
            None,
        )
        assert used, f"no byte array for the id {match.group(1)}"
        out.append((match.group(1), arrays[used]))
    return out


def files_of(directory: Path) -> dict[str, bytes]:
    return {p.stem: p.read_bytes() for p in directory.glob("*.json")}


def embedded(directory: Path, tmp_path: Path) -> list[tuple[str, bytes]]:
    out = tmp_path / "BundledPresets.cpp"
    out.unlink(missing_ok=True)
    done = embed(directory, out)
    assert done.returncode == 0, done.stderr
    return parse(out.read_text(encoding="utf-8"))


def check_round_trip(directory: Path, tmp_path: Path) -> None:
    found = embedded(directory, tmp_path)
    want = files_of(directory)
    assert [name for name, _ in found] == sorted(want), "ids, sorted"
    for name, data in found:
        # One terminating zero after the file is allowed; a preset holds none.
        assert data.removesuffix(b"\0") == want[name], name


def synthetic(tmp_path: Path) -> Path:
    directory = tmp_path / "presets"
    directory.mkdir()
    awkward = '{"d": "a;b \\\\ \\" ${HOME} @OUT@ [x] )( \u00e9\u4e2d", "e": []}\n'
    contents = {
        "b_2": awkward.encode("utf-8"),
        "a10": b'{\n  "x": 1\n}\n',
        "a2": b'{\r\n  "x": 2\r\n}\r\n',
        "_x": b"{}",
        "a": b'{"no_newline": true}',
        "z" * 64: b"{}\n\n\n",
        # Longer than the longest string literal MSVC accepts.
        "big": b'{"text": "' + b"0123456789abcdef" * 4500 + b'"}\n',
    }
    for name, data in contents.items():
        (directory / f"{name}.json").write_bytes(data)
    (directory / "README.md").write_text("not a preset\n", encoding="utf-8")
    return directory


def test_the_shipped_presets_round_trip(tmp_path: Path) -> None:
    assert len(files_of(PRESETS)) >= 6
    check_round_trip(PRESETS, tmp_path)
    check_round_trip(RETIRED, tmp_path)


def test_a_retired_preset_is_not_shipped() -> None:
    retired = files_of(RETIRED)
    assert "zaag_01" in retired
    assert not set(retired) & set(files_of(PRESETS))


def test_any_bytes_round_trip(tmp_path: Path) -> None:
    check_round_trip(synthetic(tmp_path), tmp_path)


def test_the_bytes_are_arrays_not_string_literals(tmp_path: Path) -> None:
    out = tmp_path / "BundledPresets.cpp"
    assert embed(PRESETS, out).returncode == 0
    code = glue.code_only(out.read_text(encoding="utf-8"), keep_strings=True)
    literals = re.findall(r'R?"(?:\\.|[^"\\\n])*"', code)
    assert literals and max(map(len, literals)) <= 80


@pytest.mark.skipif(sys.platform == "win32", reason="needs a GCC-style compiler")
def test_the_written_file_compiles_and_returns_the_files(tmp_path: Path) -> None:
    compiler = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
    if compiler is None:
        pytest.skip("no C++ compiler on the path")
    directory = synthetic(tmp_path)
    out = tmp_path / "BundledPresets.cpp"
    done = embed(directory, out)
    assert done.returncode == 0, done.stderr
    main = tmp_path / "main.cpp"
    main.write_text(
        '#include "engine/BundledPresets.h"\n'
        "#include <cstdio>\n"
        "int main() {\n"
        "    for (const auto& p : km::engine::bundledPresets()) {\n"
        '        std::printf("%.*s ", static_cast<int>(p.id.size()), p.id.data());\n'
        '        for (const unsigned char c : p.json) std::printf("%02x", c);\n'
        "        std::putchar('\\n');\n"
        "    }\n"
        "}\n",
        encoding="utf-8",
    )
    program = tmp_path / "dump"
    built = subprocess.run(
        [
            compiler,
            "-std=c++20",
            f"-I{REPO / 'plugin' / 'Source'}",
            str(out),
            str(main),
            "-o",
            str(program),
        ],
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )
    assert built.returncode == 0, built.stderr
    ran = subprocess.run(
        [str(program)], capture_output=True, text=True, timeout=30, check=True
    )
    got = [line.split(" ", 1) for line in ran.stdout.splitlines()]
    want = files_of(directory)
    assert [name for name, _ in got] == sorted(want)
    for name, hexed in got:
        assert bytes.fromhex(hexed) == want[name], name


def test_an_added_file_appears_and_a_removed_one_goes(tmp_path: Path) -> None:
    directory = synthetic(tmp_path)
    check_round_trip(directory, tmp_path)
    (directory / "added_later.json").write_bytes(b'{"new": 1}\n')
    check_round_trip(directory, tmp_path)
    (directory / "a.json").unlink()
    check_round_trip(directory, tmp_path)


@pytest.mark.parametrize(
    "stem",
    ["Upper", "with space", "dash-ed", "dot.ted", "x" * 65, "\u00e9t\u00e9", "a;b"],
)
def test_a_bad_file_stem_fails(tmp_path: Path, stem: str) -> None:
    directory = tmp_path / "presets"
    directory.mkdir()
    (directory / "good.json").write_bytes(b"{}\n")
    check_round_trip(directory, tmp_path)  # the folder is fine without the bad file
    (directory / f"{stem}.json").write_bytes(b"{}\n")
    done = embed(directory, tmp_path / "bad.cpp")
    assert done.returncode != 0


@pytest.mark.parametrize("folder", ["empty", "no json", "missing"])
def test_a_folder_without_presets_fails(tmp_path: Path, folder: str) -> None:
    check_round_trip(synthetic(tmp_path), tmp_path)  # the script itself works
    directory = tmp_path / "other"
    if folder != "missing":
        directory.mkdir()
    if folder == "no json":
        (directory / "README.md").write_text("x\n", encoding="utf-8")
    done = embed(directory, tmp_path / "none.cpp")
    assert done.returncode != 0


def test_the_build_embeds_the_preset_folder_without_juce() -> None:
    assert SCRIPT.is_file(), "cmake/EmbedPresets.cmake is missing"
    lists = [
        REPO / "CMakeLists.txt",
        *sorted((REPO / "plugin").rglob("CMakeLists.txt")),
    ]
    text = "\n".join(p.read_text(encoding="utf-8") for p in lists)
    assert re.search(r"include\s*\(\s*\S*EmbedPresets", text), "not included"
    everything = text + SCRIPT.read_text(encoding="utf-8")
    assert re.search(r"add_library\s*\(\s*km_presets\b", everything)
    assert "CONFIGURE_DEPENDS" in everything, "a new preset would not be seen"
    assert "juce_add_binary_data" not in everything


# Row 4: a favourite is a user setting, never part of a preset.


def keys_of(value: object) -> list[str]:
    if isinstance(value, dict):
        return [*value, *(k for child in value.values() for k in keys_of(child))]
    if isinstance(value, list):
        return [k for child in value for k in keys_of(child)]
    return []


def test_no_preset_has_a_favourite_key() -> None:
    files = sorted([*PRESETS.rglob("*.json"), *RETIRED.glob("*.json")])
    assert files
    for path in files:
        keys = keys_of(json.loads(path.read_text(encoding="utf-8")))
        assert not [k for k in keys if "favo" in k.lower()], path.name
