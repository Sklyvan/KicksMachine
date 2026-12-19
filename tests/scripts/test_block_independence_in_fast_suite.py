"""P1-ENG-006: the block-size independence tests are in the fast suite (acceptance text).

Parses tests/CMakeLists.txt: unit/test_block_independence.cpp is a source of km_tests, the TEST_SPEC
that discovers the `fast` label excludes only [sweep] [timing] [perf] [slow] [fuzz], and no case of
the file carries one of those tags or a hidden or may-fail tag, so ctest -L fast always runs them.
The same is checked for the other two files of the change (P1-ENG-005 and P1-ENG-008), except the
one fuzz case that the contract puts in the `fuzz` label. Repository-relative paths only.
"""

from __future__ import annotations

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CMAKE = (REPO / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")

EXCLUDED = {"sweep", "timing", "perf", "slow", "fuzz"}
FORBIDDEN_TAGS = EXCLUDED | {".", "!hide", "!mayfail", "!shouldfail", "!nonportable"}

FILES = {
    "unit/test_block_independence.cpp": "p1-eng-006",
    "unit/test_determinism.cpp": "p1-eng-005",
    "unit/test_render_cli.cpp": "p1-eng-005",
    "unit/test_render_invariants.cpp": "p1-eng-008",
}


def _km_tests_sources() -> str:
    m = re.search(r"add_executable\(km_tests\b(.*?)\n\)", CMAKE, re.DOTALL)
    assert m, "add_executable(km_tests ...) not found"
    return m.group(1)


def _fast_spec() -> str:
    m = re.search(
        r'catch_discover_tests\(km_tests\s+TEST_SPEC\s+"([^"]*)"\s+PROPERTIES\s+LABELS\s+"fast"\s+DISCOVERY',
        CMAKE,
    )
    assert m, (
        'the catch_discover_tests(km_tests TEST_SPEC "..." PROPERTIES LABELS "fast") call not found'
    )
    return m.group(1)


def _cases(path: str) -> list[tuple[str, set[str]]]:
    text = (REPO / "tests" / path).read_text(encoding="utf-8")
    out = []
    for m in re.finditer(r'TEST_CASE\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"([^"]*)"', text):
        tags = {t for t in re.findall(r"\[([^\]]*)\]", m.group(2))}
        out.append((m.group(1), tags))
    return out


def test_block_independence_file_is_in_km_tests():
    assert "unit/test_block_independence.cpp" in _km_tests_sources()


def test_fast_test_spec_excludes_only_the_slow_tags():
    spec = _fast_spec()
    excluded = set(re.findall(r"~\[([^\]]*)\]", spec))
    assert excluded == EXCLUDED, spec
    # nothing in the spec narrows the run to a positive tag
    assert not re.findall(r"(?<!~)\[[^\]]*\]", spec), spec


def test_every_new_file_is_a_km_tests_source():
    sources = _km_tests_sources()
    for f in FILES:
        assert f in sources, f


def test_block_independence_cases_are_fast_and_visible():
    cases = _cases("unit/test_block_independence.cpp")
    assert len(cases) >= 6
    for name, tags in cases:
        assert "fast" in tags and "p1-eng-006" in tags, name
        assert not (tags & FORBIDDEN_TAGS), (name, tags & FORBIDDEN_TAGS)


def test_other_new_cases_are_fast_except_the_one_fuzz_case():
    fuzz = []
    for f, feature in FILES.items():
        for name, tags in _cases(f):
            if "fuzz" in tags:
                fuzz.append(name)
                assert feature in tags
                continue
            assert "fast" in tags and feature in tags, (f, name)
            assert not (tags & FORBIDDEN_TAGS), (f, name, tags & FORBIDDEN_TAGS)
    assert len(fuzz) == 1, fuzz


def test_block_independence_covers_the_nine_sizes_of_the_acceptance_text():
    text = (REPO / "tests" / "unit" / "test_block_independence.cpp").read_text(
        encoding="utf-8"
    )
    m = re.search(r"kSizes\{([^}]*)\}", text)
    assert m
    sizes = [int(s) for s in m.group(1).split(",")]
    assert sizes == [1, 7, 32, 64, 128, 333, 512, 2048, 4096]
