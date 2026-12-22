"""P4-ENG-001 row 3: no Catch2 case under tests/ may carry [!shouldfail] or [!mayfail].

Both tags turn a failing case green: [!shouldfail] passes only while the case fails, [!mayfail]
passes whatever happens. The live-voice DC case of P1-ENG-008 sat behind [!shouldfail] until
P4-ENG-001 (BLOCKERS "BLOCKED P4-ENG-001", D-265); removing the tag was the unblock check. This
keeps any case from going back behind either tag. Repository-relative paths only.
"""

from __future__ import annotations

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
TESTS = REPO / "tests"
SOURCE_SUFFIXES = {".cpp", ".cc", ".cxx", ".h", ".hpp", ".inl"}
FORBIDDEN = re.compile(r"\[\s*!\s*(shouldfail|mayfail)\s*\]", re.IGNORECASE)
# Every Catch2 declaration macro: TEST_CASE, TEST_CASE_METHOD, METHOD_AS_TEST_CASE, the TEMPLATE_ forms,
# SCENARIO and SCENARIO_METHOD.
TEST_CASE = re.compile(r"\b(?:[A-Z_]*TEST_CASE[A-Z_]*|SCENARIO(?:_METHOD)?)\s*\(")


def _sources() -> list[Path]:
    return sorted(
        p for p in TESTS.rglob("*") if p.is_file() and p.suffix in SOURCE_SUFFIXES
    )


def _forbidden_tags(text: str) -> list[int]:
    """Line numbers of forbidden tags inside a test-case declaration (tag strings only)."""
    lines: list[int] = []
    for m in TEST_CASE.finditer(text):
        # The declaration runs to the closing parenthesis of the macro call (tags are string literals).
        depth, i = 0, m.end() - 1
        while i < len(text):
            c = text[i]
            if c == '"':
                j = i + 1
                while j < len(text) and text[j] != '"':
                    j += 2 if text[j] == "\\" else 1
                i = j
            elif c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        decl = text[m.start() : i + 1]
        for strings in re.finditer(r'"((?:[^"\\]|\\.)*)"', decl):
            if FORBIDDEN.search(strings.group(1)):
                lines.append(text.count("\n", 0, m.start()) + 1)
    return lines


def test_the_test_tree_has_catch2_sources():
    # Guard: a wrong root would scan nothing and pass.
    files = _sources()
    assert len(files) > 50
    assert any(p.name == "test_live_voice_dc_p4.cpp" for p in files)


def test_the_scanner_sees_both_tags():
    sample = 'TEST_CASE("a", "[fast][!shouldfail]") {}\nTEST_CASE("b",\n  "[x][!mayfail]") {}\nTEST_CASE("c", "[fast]") {}\n'
    assert _forbidden_tags(sample) == [1, 2]
    assert _forbidden_tags('TEST_CASE("d", "[ ! ShouldFail ]") {}') == [1]
    for macro in ("TEST_CASE_METHOD(F, ", "TEMPLATE_PRODUCT_TEST_CASE(", "SCENARIO("):
        assert _forbidden_tags(macro + '"m", "[x][!mayfail]") {}') == [1], macro
    assert (
        _forbidden_tags('// the [!shouldfail] tag is gone\nTEST_CASE("e", "[fast]") {}')
        == []
    )


def test_no_case_under_tests_is_flagged_to_fail_or_may_fail():
    found = []
    for path in _sources():
        text = path.read_text(encoding="utf-8", errors="replace")
        for line in _forbidden_tags(text):
            found.append(f"{path.relative_to(REPO).as_posix()}:{line}")
    assert not found, "[!shouldfail] or [!mayfail] on: " + ", ".join(found)
