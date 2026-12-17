"""P1-DSP-001: no virtual dispatch and no std::function in the DSP hot paths.

"Hot paths" is every C++ file under plugin/Source/dsp (D-026). Comments and string literals are
removed before the search, so prose that mentions a token does not count. Static: no compiler,
no network, repository-relative paths only.
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
DSP_DIR = REPO / "plugin" / "Source" / "dsp"
CPP_SUFFIXES = {".h", ".hpp", ".hh", ".hxx", ".cpp", ".cc", ".cxx", ".inl", ".ipp"}

TOKENS: dict[str, re.Pattern[str]] = {
    "virtual": re.compile(r"\bvirtual\b"),
    "override": re.compile(r"\boverride\b"),
    "std::function": re.compile(r"\bstd\s*::\s*function\b"),
    "<functional>": re.compile(r"<\s*functional\s*>"),
}


def strip_comments_and_strings(src: str) -> str:
    """Blank out comments and string/char literals, keeping newlines so line numbers survive."""
    out: list[str] = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        nxt = src[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
            j = src.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif c == "/" and nxt == "*":
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", src[i:j]))
            i = j
        elif (
            c == "R"
            and nxt == '"'
            and (i == 0 or not (src[i - 1].isalnum() or src[i - 1] == "_"))
        ):
            open_paren = src.find("(", i + 2)
            delim = src[i + 2 : open_paren] if open_paren >= 0 else ""
            end = src.find(")" + delim + '"', open_paren + 1) if open_paren >= 0 else -1
            j = n if end < 0 else end + len(delim) + 2
            out.append(re.sub(r"[^\n]", " ", src[i:j]))
            i = j
        elif c == '"' or (
            c == "'" and not (i > 0 and src[i - 1].isalnum())
        ):  # 1'000 is a digit separator
            j = i + 1
            while j < n and src[j] != c and src[j] != "\n":
                j += 2 if src[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(re.sub(r"[^\n]", " ", src[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def find_tokens(text: str) -> list[tuple[int, str]]:
    """(line number, token) for every forbidden token outside comments and literals."""
    hits: list[tuple[int, str]] = []
    for lineno, line in enumerate(
        strip_comments_and_strings(text).splitlines(), start=1
    ):
        for name, pattern in TOKENS.items():
            hits.extend((lineno, name) for _ in pattern.finditer(line))
    return hits


def dsp_sources() -> list[Path]:
    return sorted(
        p
        for p in DSP_DIR.rglob("*")
        if p.is_file() and p.suffix.lower() in CPP_SUFFIXES
    )


def test_dsp_sources_are_found() -> None:
    names = {p.name for p in dsp_sources()}
    assert {
        "Shapers.h",
        "Oversampler.h",
        "Oversampler.cpp",
        "NonlinearStage.h",
    } <= names


def test_no_virtual_or_std_function_in_dsp() -> None:
    hits = [
        f"{p.relative_to(REPO).as_posix()}:{line}: {token}"
        for p in dsp_sources()
        for line, token in find_tokens(p.read_text(encoding="utf-8"))
    ]
    assert hits == [], "forbidden in DSP hot paths:\n" + "\n".join(hits)


@pytest.mark.parametrize(
    ("code", "token"),
    [
        ("struct A { virtual void process(float*, int) noexcept; };", "virtual"),
        ("struct B : A { void process(float*, int) noexcept override; };", "override"),
        ("std::function<void()> cb;", "std::function"),
        ("std :: function<void(float)> cb;", "std::function"),
        ("#include <functional>", "<functional>"),
    ],
)
def test_detector_catches_planted_tokens(tmp_path: Path, code: str, token: str) -> None:
    planted = tmp_path / "Planted.h"
    planted.write_text("#pragma once\n" + code + "\n", encoding="utf-8")
    assert find_tokens(planted.read_text(encoding="utf-8")) == [(2, token)]
    commented = tmp_path / "Commented.h"
    commented.write_text(
        f'#pragma once\n// {code}\n/* {code}\n */\nconst char* s = "{code.replace(chr(34), "")}";\n',
        encoding="utf-8",
    )
    assert find_tokens(commented.read_text(encoding="utf-8")) == []


def test_stripper_keeps_code_after_literals_and_digit_separators() -> None:
    src = (
        "int n = 1'000; const char c = '\"'; virtual_like x; /* a */ virtual void f();"
    )
    assert find_tokens(src) == [(1, "virtual")]
