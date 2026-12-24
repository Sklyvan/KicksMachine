"""P4-ENG-002 row 3: the equivalence cases have a ctest label of their own.

They run twice on purpose: once in the fast suite, once as "equivalence: ..." under the label, so the
gate can be run and read alone. No compiler: the registration is read from tests/CMakeLists.txt.
"""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def registrations(target: str) -> list[str]:
    text = (ROOT / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
    return re.findall(rf"catch_discover_tests\({target}\n(.*?)\)\n", text, re.DOTALL)


def test_the_label_covers_every_equivalence_case() -> None:
    labelled = [
        r for r in registrations("km_equivalence_tests") if '"equivalence"' in r
    ]
    assert len(labelled) == 1
    assert 'TEST_SPEC "[p4-eng-002]"' in labelled[0]
    assert 'TEST_PREFIX "equivalence: "' in labelled[0]


def test_the_fast_suite_keeps_them_all() -> None:
    fast = [r for r in registrations("km_equivalence_tests") if '"fast"' in r]
    assert len(fast) == 1
    assert 'TEST_SPEC "~[slow]"' in fast[0]


def test_every_case_carries_the_tag() -> None:
    """A case without the tag would be missing under the label; hidden ones are never registered."""
    found = 0
    for path in sorted((ROOT / "tests" / "unit").glob("test_equivalence*.cpp")):
        for name, tags in re.findall(
            r'TEST_CASE\("([^"]+)",\s*"([^"]+)"\)', path.read_text(encoding="utf-8")
        ):
            found += 1
            assert "[p4-eng-002]" in tags or tags.startswith("[."), (
                f"{path.name}: {name}"
            )
    assert found >= 5
