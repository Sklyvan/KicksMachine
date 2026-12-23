"""P1-ENG-011: scripts/dsp_version_mutants.py mutates what it says and counts kills honestly.

The mutant run itself builds C++ and is manual (the evaluator runs it); these tests keep its patterns
matching the sources and its verdicts strict, without a compiler.
"""

from __future__ import annotations

import importlib.util
import re
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "dsp_version_mutants.py"

_spec = importlib.util.spec_from_file_location("dsp_version_mutants", SCRIPT)
assert _spec and _spec.loader
mut = importlib.util.module_from_spec(_spec)
sys.modules["dsp_version_mutants"] = mut
_spec.loader.exec_module(mut)


def test_every_pattern_matches_the_sources_exactly_once() -> None:
    proc = subprocess.run(
        [sys.executable, str(SCRIPT), "--verify"],
        check=False,
        capture_output=True,
        text=True,
        cwd=REPO,
    )
    assert proc.returncode == 0, proc.stderr


def test_the_contract_blocks_are_all_mutated_once_each() -> None:
    files = {Path(m.path).name for m in mut.MUTANTS}
    required = {
        "BlepTables.h",  # oscillator table entry
        "Envelope.cpp",  # envelope tension constant
        "HalfbandCoeffs.h",
        "RbjBiquad.h",  # peak formula
        "TanhTables.h",
        "FdnReverb.h",  # delay line length
        "TruePeak.cpp",  # limiter release
        "Repitch.cpp",  # kernel beta
    }
    assert required <= files
    assert len(files) >= 8
    assert len({m.name for m in mut.MUTANTS}) == len(mut.MUTANTS)
    for m in mut.MUTANTS:
        assert m.path.startswith("plugin/Source/"), m.name
        assert m.old != m.new and "\n" not in m.old + m.new, (
            f"{m.name}: a one-line change"
        )


@pytest.mark.parametrize(
    "content", ["x = 2;\n", "x = 1; x = 1;\n"], ids=["absent", "twice"]
)
def test_a_pattern_that_does_not_match_once_is_refused(
    tmp_path: Path, content: str
) -> None:
    (tmp_path / "f.h").write_bytes(content.encode())
    with pytest.raises(ValueError, match=r"f\.h"):
        mut.apply(tmp_path, mut.Mutant("m", "f.h", "x = 1;", "x = 3;"))
    assert (tmp_path / "f.h").read_bytes() == content.encode()


def fake_tree(tmp_path: Path) -> list:
    (tmp_path / "f.h").write_bytes(b"a = 1;\nb = 1;\n")
    return [
        mut.Mutant("a", "f.h", "a = 1;", "a = 2;"),
        mut.Mutant("b", "f.h", "b = 1;", "b = 2;"),
    ]


def test_kills_survivors_and_restores(tmp_path: Path) -> None:
    mutants = fake_tree(tmp_path)
    seen: list[bytes] = []

    def test() -> str:
        seen.append((tmp_path / "f.h").read_bytes())
        return "failed" if b"a = 2" in seen[-1] else "passed"

    results = mut.run_mutants(
        tmp_path, mutants, lambda: True, test, report=lambda _: None
    )
    assert results == {"a": "killed", "b": "survived"}
    assert seen == [
        b"a = 1;\nb = 1;\n",
        b"a = 2;\nb = 1;\n",
        b"a = 1;\nb = 2;\n",
    ]  # one at a time
    assert (tmp_path / "f.h").read_bytes() == b"a = 1;\nb = 1;\n"


def test_a_build_error_or_a_crash_is_not_a_kill(tmp_path: Path) -> None:
    mutants = fake_tree(tmp_path)
    builds = iter([True, False, True])
    tests = iter(["passed", "error"])
    results = mut.run_mutants(
        tmp_path,
        mutants,
        lambda: next(builds),
        lambda: next(tests),
        report=lambda _: None,
    )
    assert results == {"a": "build error", "b": "error"}


@pytest.mark.parametrize(
    ("built", "outcome"),
    [(False, "passed"), (True, "failed"), (True, "error")],
    ids=["build", "red", "crash"],
)
def test_a_red_baseline_stops_the_run(
    tmp_path: Path, built: bool, outcome: str
) -> None:
    # Without a green unchanged tree every mutant would look killed.
    mutants = fake_tree(tmp_path)
    with pytest.raises(mut.BaselineError):
        mut.run_mutants(
            tmp_path, mutants, lambda: built, lambda: outcome, report=lambda _: None
        )
    assert (tmp_path / "f.h").read_bytes() == b"a = 1;\nb = 1;\n"


def test_the_file_is_restored_when_the_run_is_interrupted(tmp_path: Path) -> None:
    mutants = fake_tree(tmp_path)
    calls = iter([True])

    def build() -> bool:
        if next(calls, None):
            return True
        raise KeyboardInterrupt

    with pytest.raises(KeyboardInterrupt):
        mut.run_mutants(
            tmp_path, mutants, build, lambda: "passed", report=lambda _: None
        )
    assert (tmp_path / "f.h").read_bytes() == b"a = 1;\nb = 1;\n"


def xml(successes: int, failures: int) -> str:
    return f'<OverallResultsCases successes="{successes}" failures="{failures}" expectedFailures="0"/>'


@pytest.mark.parametrize(
    ("report", "code", "expected"),
    [
        (xml(1, 0), 0, "passed"),
        (xml(0, 1), 42, "failed"),
        (xml(0, 0), 0, "error"),  # no test case matched the name
        ("", -1073741819, "error"),  # crashed before the report
        (xml(1, 0), 3, "error"),
    ],
)
def test_only_a_failing_fingerprint_case_counts(
    report: str, code: int, expected: str
) -> None:
    assert mut.case_result(report, code) == expected


def test_the_case_name_the_script_runs_exists() -> None:
    test = (REPO / "tests" / "unit" / "test_dsp_version.cpp").read_text(
        encoding="utf-8"
    )
    assert f'TEST_CASE("{mut.FINGERPRINT_CASE}"' in test


def registry_list(name: str) -> list[str]:
    """The strings of one `const std::vector<std::string> <name>{...};` in ParamRegistry.cpp."""
    text = (REPO / "plugin" / "Source" / "engine" / "ParamRegistry.cpp").read_text(
        encoding="utf-8"
    )
    found = re.search(
        rf"const std::vector<std::string> {name}\{{([^}}]*)\}};", text, re.DOTALL
    )
    assert found, name
    return re.findall(r'"([^"]+)"', found[1])


def test_every_shaper_type_and_rendered_waveform_has_a_mutant() -> None:
    # Review F1: a type or waveform without a mutant is not proven to move the fingerprint.
    names = {m.name for m in mut.MUTANTS}
    types = registry_list("kShaperTypes")
    assert len(types) == 11
    assert {f"shaper-{t}" for t in types} <= names
    reserved = {"wavetable", "slice"}  # fall back to sine (test_dsp_version.cpp)
    waveforms = [w for w in registry_list("kWaveforms") if w not in reserved]
    assert {f"osc-{w}" for w in waveforms} <= names


def test_an_equivalent_mutant_sits_behind_a_setter_nothing_calls() -> None:
    # Equivalent means no render can move: true only while no engine or CLI code calls the setter.
    names = {m.name for m in mut.MUTANTS}
    for m, setter in mut.EQUIVALENT:
        assert m.name not in names
        callers = []
        for top in ("plugin/Source", "render_cli"):
            for path in (REPO / top).rglob("*"):
                if path.suffix not in {".h", ".hpp", ".cpp"}:
                    continue
                text = path.read_text(encoding="utf-8", errors="replace")
                for line in text.splitlines():
                    if f"{setter}(" in line and "void " + setter not in line:
                        callers.append(
                            f"{path.relative_to(REPO).as_posix()}: {line.strip()}"
                        )
        assert callers == [], (
            f"{m.name}: {setter}() is called now, so the mutant can move a render; "
            "give the kick variants a value away from the default and move it to MUTANTS"
        )
