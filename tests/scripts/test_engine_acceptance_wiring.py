"""P1-ENG-005: the CMake wiring of the corpus, the render_cli dependency and the valgrind memcheck tests.

Text checks of tests/CMakeLists.txt (D-258): the corpus directory and glob count reach km_tests,
render_cli is built before it and its path is the target file (no hard-coded location), and the memcheck
tests exist only on Linux with valgrind and no sanitizer, carry the label `memcheck` (never `fast`), run
render_cli under `--error-exitcode=99 --track-origins=yes`, and include the WILL_FAIL self-test.
"""

from __future__ import annotations

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CMAKE = (REPO / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
PROBE = REPO / "tests" / "memcheck" / "uninit_probe.cpp"


def test_corpus_defines_and_render_cli_dependency():
    assert "add_dependencies(km_tests render_cli)" in CMAKE
    assert 'KM_RENDER_CLI_PATH="$<TARGET_FILE:render_cli>"' in CMAKE
    assert "file(GLOB _km_preset_fixtures CONFIGURE_DEPENDS" in CMAKE
    assert "fixtures/presets/*.json" in CMAKE
    assert "KM_FIXTURE_COUNT=" in CMAKE
    assert "KM_PRESET_FIXTURE_DIR=" in CMAKE
    assert "KM_PLUGIN_PRESET_DIR=" in CMAKE


def _memcheck_block() -> str:
    m = re.search(
        r"if\(NOT WIN32 AND NOT APPLE AND NOT KM_SANITIZE\)(.*)", CMAKE, re.DOTALL
    )
    assert m, "the memcheck guard is missing"
    return m.group(1)


def test_memcheck_only_on_linux_with_valgrind_and_no_sanitizer():
    block = _memcheck_block()
    assert "find_program(KM_VALGRIND valgrind)" in block
    assert "if(KM_VALGRIND)" in block
    # nothing of memcheck is registered outside the guard
    guard = CMAKE.index("if(NOT WIN32 AND NOT APPLE AND NOT KM_SANITIZE)")
    pattern = r"(NAME memcheck|_name memcheck)"
    assert (
        len(re.findall(pattern, CMAKE)) == len(re.findall(pattern, CMAKE[guard:])) > 0
    )


def test_memcheck_flags_label_and_cases():
    block = _memcheck_block()
    assert "--error-exitcode=99" in block
    assert "--track-origins=yes" in block
    assert "--errors-for-leak-kinds=none" in block
    assert 'LABELS "memcheck"' in block and "TIMEOUT 60" in block
    assert '"fast"' not in block
    for case in (
        "all_layers_default:reference",
        "heavy_drive_chain:reference",
        "normalise_boost:reference",
        "silent_layers_off:reference",
        "heavy_drive_chain:live",
    ):
        assert case in block, case
    assert "--note F1" in block
    assert "memcheck.selftest" in block and "WILL_FAIL TRUE" in block
    assert "uninit_probe" in block


def test_uninit_probe_reads_uninitialised_heap_memory():
    text = PROBE.read_text(encoding="utf-8")
    assert "malloc" in text and "volatile" in text
    assert "memset" not in text and "calloc" not in text
