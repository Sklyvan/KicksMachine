"""Tests that judge a clock run alone under ctest -j (D-611).

ctest ignores a property set for an unknown name, so a renamed case would silently run beside others.
A case counts as reading a clock when its own text does; a helper that only waits with a deadline is not
seen here. Static checks on the sources.
"""

from __future__ import annotations

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CMAKE = (REPO / "tests" / "CMakeLists.txt").read_text("utf-8")
_STRING = r'"(?:[^"\\]|\\.)*"'
_CASE = re.compile(
    rf"^TEST_CASE\(\s*((?:{_STRING}\s*)+)(?:,\s*((?:{_STRING}\s*)+))?\)", re.MULTILINE
)
_CLOCK = re.compile(r"\bnow\(\)|\bthreadCpuMs\(|\btimedUs\(")

# The clock only ends a wait that would otherwise hang (60 s per note).
GIVES_UP_ONLY = {"hits, misses and evictions allocate and free nothing"}


def joined(literals: str | None) -> str:
    parts = re.findall(_STRING, literals or "")
    return "".join(p[1:-1] for p in parts).replace('\\"', '"').replace("\\\\", "\\")


def cases() -> dict[str, tuple[str, str]]:
    """name -> (tags, body)"""
    found = {}
    for path in sorted((REPO / "tests" / "unit").glob("*.cpp")):
        text = path.read_text("utf-8") + "\n"
        for head in _CASE.finditer(text):
            body = text[head.end() : text.index("\n}\n", head.end())]
            found[joined(head[1])] = (joined(head[2]), body)
    return found


def serial_names() -> list[str]:
    block = re.search(r"set\(_km_serial_cases\n(.*?)\"\)\n", CMAKE, re.DOTALL)
    assert block
    return [joined(line) for line in (block[1] + '"').splitlines()]


def test_every_serial_case_exists() -> None:
    names = serial_names()
    assert len(names) == len(set(names)) >= 17
    assert [n for n in names if n not in cases()] == []


def test_every_case_that_reads_a_clock_runs_alone() -> None:
    listed = set(serial_names()) | GIVES_UP_ONLY
    beside_others = [
        name
        for name, (tags, text) in cases().items()
        if _CLOCK.search(text)
        and not re.search(r"\[(timing|perf)\]", tags)
        and name not in listed
    ]
    assert beside_others == []


def test_the_exceptions_are_real() -> None:
    known = cases()
    assert [
        n
        for n in GIVES_UP_ONLY
        if n not in known or not _CLOCK.search(known[n][1]) or n in serial_names()
    ] == []


def test_the_property_is_set_for_the_list() -> None:
    assert "foreach(_km_case IN LISTS _km_serial_cases)" in CMAKE
    assert "PROPERTIES RUN_SERIAL TRUE)\\n" in CMAKE
    # Read by ctest after the discovery scripts: only then the tests exist.
    include = CMAKE.rindex("PROPERTY TEST_INCLUDE_FILES")
    assert include > CMAKE.rindex("\ncatch_discover_tests(")
    for tag in ("timing", "perf"):
        spec = rf'TEST_SPEC "\[{tag}\]"\n\s+PROPERTIES LABELS "\w+" RUN_SERIAL TRUE'
        assert re.search(spec, CMAKE)


def test_the_plugin_probe_runs_alone() -> None:
    text = (REPO / "plugin" / "probe" / "CMakeLists.txt").read_text("utf-8")
    assert re.search(r"set_tests_properties\(plugin_probe [^)]*RUN_SERIAL TRUE\)", text)
