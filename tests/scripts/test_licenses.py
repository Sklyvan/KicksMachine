"""Every pinned dependency must have a row in docs/LICENSES.md (P0-BLD-004, P0-DOC-009)."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEPENDENCIES = ROOT / "cmake" / "Dependencies.cmake"
REQUIREMENTS = ROOT / "tools" / "requirements.txt"
LICENSES = ROOT / "docs" / "LICENSES.md"
FONTS = ROOT / "plugin" / "Resources" / "fonts"

DECLARE_RE = re.compile(r"FetchContent_Declare\(\s*(\w+)(.*?)\)\s*(?=\n|$)", re.DOTALL)
TAG_RE = re.compile(r"GIT_TAG\s+(\S+)")
SET_RE = re.compile(r"set\((\w+)\s+([0-9a-f]{40})\)")
REQ_RE = re.compile(r"^([A-Za-z0-9_.-]+)==([^\s#]+)", re.MULTILINE)


def _norm(name: str) -> str:
    return re.sub(r"[-_.]+", "-", name).lower()


def fetchcontent_pins(text: str) -> dict[str, str]:
    """Map each FetchContent_Declare name to its pinned commit hash."""
    variables = dict(SET_RE.findall(text))
    pins: dict[str, str] = {}
    for name, body in DECLARE_RE.findall(text):
        tag = TAG_RE.search(body)
        assert tag, f"FetchContent {name} has no GIT_TAG"
        value = tag.group(1)
        var = re.fullmatch(r"\$\{(\w+)\}", value)
        pins[name] = variables[var.group(1)] if var else value
    return pins


def license_rows(text: str) -> list[list[str]]:
    rows = []
    for line in text.splitlines():
        if line.startswith("|") and not set(line) <= set("|- "):
            rows.append([c.strip() for c in line.strip().strip("|").split("|")])
    return rows


def missing_cpp(deps_text: str, licenses_text: str) -> list[str]:
    rows = license_rows(licenses_text)
    return [
        f"{name} ({commit})"
        for name, commit in fetchcontent_pins(deps_text).items()
        if not any(commit in row[1] for row in rows if len(row) >= 3)
    ]


def missing_python(req_text: str, licenses_text: str) -> list[str]:
    rows = [r for r in license_rows(licenses_text) if len(r) >= 3]
    missing = []
    for name, version in REQ_RE.findall(req_text):
        if not any(
            _norm(r[0]) == _norm(name) and version in r[1] and r[2] for r in rows
        ):
            missing.append(f"{name}=={version}")
    return missing


def test_dependencies_are_parsed() -> None:
    pins = fetchcontent_pins(DEPENDENCIES.read_text(encoding="utf-8"))
    assert {"xxhash", "xsimd", "Catch2", "benchmark", "pybind11", "JUCE"} <= set(pins)
    assert all(re.fullmatch(r"[0-9a-f]{40}", v) for v in pins.values())


def test_every_fetchcontent_pin_has_a_licence_row() -> None:
    missing = missing_cpp(
        DEPENDENCIES.read_text(encoding="utf-8"), LICENSES.read_text(encoding="utf-8")
    )
    assert not missing, f"FetchContent pins without a docs/LICENSES.md row: {missing}"


def test_every_python_requirement_has_a_licence_row() -> None:
    missing = missing_python(
        REQUIREMENTS.read_text(encoding="utf-8"), LICENSES.read_text(encoding="utf-8")
    )
    assert not missing, f"requirements without a docs/LICENSES.md row: {missing}"


def test_unlisted_fetchcontent_entry_is_detected() -> None:
    deps = DEPENDENCIES.read_text(encoding="utf-8")
    deps += (
        "\nset(KM_NEWLIB_COMMIT " + "ab" * 20 + ")\n"
        "FetchContent_Declare(newlib\n"
        "    GIT_REPOSITORY https://example.invalid/newlib.git\n"
        "    GIT_TAG ${KM_NEWLIB_COMMIT})\n"
    )
    missing = missing_cpp(deps, LICENSES.read_text(encoding="utf-8"))
    assert missing == ["newlib (" + "ab" * 20 + ")"]


def test_unlisted_python_package_is_detected() -> None:
    req = REQUIREMENTS.read_text(encoding="utf-8") + "\nnewpkg==1.2.3\n"
    assert missing_python(req, LICENSES.read_text(encoding="utf-8")) == [
        "newpkg==1.2.3"
    ]


def test_wrong_version_row_is_detected() -> None:
    lic = LICENSES.read_text(encoding="utf-8").replace("| 2.5.5 |", "| 9.9.9 |")
    assert "numpy==2.5.5" in missing_python(
        REQUIREMENTS.read_text(encoding="utf-8"), lic
    )


def missing_fonts(files: list[str], licenses_text: str) -> list[str]:
    """Font files without a row that names the file, a version and the OFL (P7-UI-002)."""
    rows = [r for r in license_rows(licenses_text) if len(r) >= 5]
    return [
        name
        for name in files
        if not any(
            f"`{name}`" in r[3]
            and re.search(r"\d", r[1])
            and "OFL" in r[2]
            and r[4] == "yes"
            for r in rows
        )
    ]


def test_every_bundled_font_has_a_licence_row_and_its_licence_text() -> None:
    kinds = {".ttf", ".otf", ".woff2"}
    files = sorted(p.name for p in FONTS.iterdir() if p.suffix.lower() in kinds)
    assert len(files) >= 3
    assert missing_fonts(files, LICENSES.read_text(encoding="utf-8")) == []
    for name in files:
        text = (FONTS / f"OFL-{name.split('-')[0]}.txt").read_text(encoding="utf-8")
        assert "SIL OPEN FONT LICENSE Version 1.1" in text
        # Our files are subsets: a reserved name would forbid keeping the name.
        assert "with Reserved Font Name" not in text


def test_unlisted_font_is_detected() -> None:
    lic = LICENSES.read_text(encoding="utf-8")
    assert missing_fonts(["Other-Regular.ttf"], lic) == ["Other-Regular.ttf"]
    assert missing_fonts(["Inter-Regular.ttf"], lic.replace("OFL", "?")) == [
        "Inter-Regular.ttf"
    ]
