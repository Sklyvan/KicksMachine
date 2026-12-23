"""scripts/print_readings.py: measured readings of passing ctest cases reach the CI job log.

ctest prints nothing of a passing test, so ci.yml prints the marked lines of its JUnit file. Checked
with synthetic files; the last case checks the workflow step. No network.
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

import pytest
import yaml

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "print_readings.py"
CI = REPO / ".github" / "workflows" / "ci.yml"

RESULTS = """<?xml version="1.0" encoding="UTF-8"?>
<testsuite name="x" tests="2" failures="1">
  <testcase name="the worker is quiet" status="run">
    <properties><property name="cmake_labels" value="KM_READING not output"/></properties>
    <system-out>Filters: the worker is quiet
KM_READING idle 0.03 percent, a &lt; b &amp; c
  KM_READING indented by Catch2
KM_READINGS another word
text before KM_READING is not a reading
All tests passed</system-out>
  </testcase>
  <testcase name="a failing case" status="fail">
    <failure message="Failed"/>
    <system-out>CHECK failed
KM_READING still printed</system-out>
  </testcase>
  <testcase name="no output" status="run"/>
</testsuite>
"""


def run(*paths: Path) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), *map(str, paths)],
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )


@pytest.mark.parametrize("newline", ["\n", "\r\n"], ids=["lf", "crlf"])
def test_only_marked_lines_are_printed_with_their_test(
    tmp_path: Path, newline: str
) -> None:
    xml = tmp_path / "r.xml"
    xml.write_bytes(RESULTS.replace("\n", newline).encode("utf-8"))
    proc = run(xml)
    assert proc.returncode == 0, proc.stderr
    assert proc.stdout.splitlines() == [
        "KM_READING idle 0.03 percent, a < b & c [the worker is quiet]",
        "KM_READING indented by Catch2 [the worker is quiet]",
        "KM_READING still printed [a failing case]",
    ]


def test_the_first_existing_path_is_read(tmp_path: Path) -> None:
    xml = tmp_path / "r.xml"
    xml.write_text(RESULTS, encoding="utf-8")
    proc = run(tmp_path / "missing.xml", xml)
    assert proc.returncode == 0
    assert "KM_READING still printed" in proc.stdout


def test_a_missing_file_is_reported_and_exits_zero(tmp_path: Path) -> None:
    proc = run(tmp_path / "a.xml", tmp_path / "b.xml")
    assert proc.returncode == 0, proc.stderr
    assert "no ctest results" in proc.stdout


@pytest.mark.parametrize("content", ["", "<testsuite><testcase>", "\x01"])
def test_an_unreadable_file_is_reported_and_exits_zero(
    tmp_path: Path, content: str
) -> None:
    xml = tmp_path / "r.xml"
    xml.write_text(content, encoding="utf-8")
    proc = run(xml)
    assert proc.returncode == 0, proc.stderr
    assert "cannot read" in proc.stdout


def test_a_file_without_readings_says_so(tmp_path: Path) -> None:
    xml = tmp_path / "r.xml"
    xml.write_text("<testsuite/>", encoding="utf-8")
    proc = run(xml)
    assert proc.returncode == 0
    assert "no KM_READING lines" in proc.stdout


def test_ci_prints_the_readings_right_after_the_tests() -> None:
    jobs = yaml.safe_load(CI.read_text(encoding="utf-8"))["jobs"]
    steps = jobs["build"]["steps"]
    tests = [i for i, s in enumerate(steps) if "ctest " in str(s.get("run", ""))]
    assert len(tests) == 1
    # ctest cuts the output of a passing test to 1024 bytes, in the JUnit file too.
    assert "--test-output-size-passed 1048576" in steps[tests[0]]["run"]
    step = steps[tests[0] + 1]
    assert step["run"] == (
        "python scripts/print_readings.py build/ctest-results.xml ctest-results.xml"
    )
    assert step["if"] == "always()"
    assert step["continue-on-error"] is True
