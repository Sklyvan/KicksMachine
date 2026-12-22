"""A per-test TIMEOUT override names a test that exists: ctest ignores an unknown name silently."""

from __future__ import annotations

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def test_the_timeout_override_names_a_real_test_case():
    cmake = (REPO / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
    name = re.search(r'set\(_km_slow_case "([^"]+)"\)', cmake)
    assert name, "the override is gone: delete this test together with it"
    sources = (REPO / "tests" / "unit").glob("*.cpp")
    assert any(
        f'TEST_CASE("{name[1]}"' in p.read_text(encoding="utf-8") for p in sources
    )
    # it must be included after the discovery scripts, or the test does not exist yet
    assert cmake.index("km_test_timeouts.cmake") > cmake.rindex("catch_discover_tests(")
