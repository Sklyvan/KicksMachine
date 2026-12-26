"""ci.yml runs ctest on every core of the runner and checks that every listed test ran (D-611).

One test at a time, the Windows job hit its 60 minute limit. Reads the workflow only.
"""

from __future__ import annotations

import shlex
from pathlib import Path

import yaml

CI = Path(__file__).resolve().parents[2] / ".github" / "workflows" / "ci.yml"
CHECK = (
    "python scripts/check_ctest_complete.py --test-list freeze-tests.txt"
    " --results build/ctest-results.xml ctest-results.xml"
)


def build_job() -> dict:
    return yaml.safe_load(CI.read_text(encoding="utf-8"))["jobs"]["build"]


def step_and_lines() -> tuple[dict, list[str]]:
    steps = [s for s in build_job()["steps"] if "ctest " in str(s.get("run", ""))]
    assert len(steps) == 1
    return steps[0], [line.strip() for line in steps[0]["run"].splitlines()]


def test_ctest_runs_one_job_per_core_and_every_test() -> None:
    _, lines = step_and_lines()
    (run,) = [i for i, line in enumerate(lines) if "--output-junit" in line]
    # The whole list of arguments, so that no test filter can slip in.
    assert shlex.split(lines[run]) == [
        *("ctest", "--test-dir", "build", "-j", "$jobs", "--output-on-failure"),
        *("--timeout", "600", "--output-junit", "ctest-results.xml"),
        *("--test-output-size-passed", "1048576"),
    ]
    # Not nproc (macOS has none), and no line end for $(...) to leave behind on Windows.
    count = """jobs=$(python -c 'import os; print(os.cpu_count() or 1, end="")')"""
    assert lines.index(count) < lines.index('echo "ctest jobs: $jobs"') < run


def test_the_completeness_check_gates_after_the_list() -> None:
    step, lines = step_and_lines()
    listing = lines.index("ctest --test-dir build -N > freeze-tests.txt")
    assert lines.index(CHECK) > listing
    # bash stops at the first failing command, so nothing may swallow a failure.
    assert step["shell"] == "bash"
    assert "continue-on-error" not in step
    assert not any("||" in line or "set +e" in line for line in lines[listing:])


def test_the_job_limit_stays_at_60_minutes() -> None:
    job = build_job()
    assert job["timeout-minutes"] == 60
    assert "continue-on-error" not in job
