"""D-509: the ctest steps of ci.yml and release.yml say that their runner is not the reference machine.

With KM_BENCH_REPORT_ONLY=1 the raw worst-block row of tests/unit/test_live_formant.cpp prints its
reading instead of gating. The variable belongs on the test step alone, not on the job or workflow.
Static checks, no network.
"""

from __future__ import annotations

from pathlib import Path

import pytest
import yaml

REPO = Path(__file__).resolve().parents[2]
VARIABLE = "KM_BENCH_REPORT_ONLY"


@pytest.mark.parametrize(
    ("workflow", "step_name"),
    [
        ("ci.yml", "Tests (unit, golden, tolerance, aliasing)"),
        ("release.yml", "Configure and build"),
    ],
)
def test_only_the_ctest_step_is_marked_as_not_the_reference_machine(
    workflow: str, step_name: str
) -> None:
    path = REPO / ".github" / "workflows" / workflow
    parsed = yaml.safe_load(path.read_text(encoding="utf-8"))
    jobs = parsed["jobs"].values()
    steps = [step for job in jobs for step in job.get("steps", [])]

    ctest_steps = [s for s in steps if "ctest " in str(s.get("run", ""))]
    assert [s.get("name") for s in ctest_steps] == [step_name]
    # A string: BenchGate.h accepts exactly "1".
    assert (ctest_steps[0].get("env") or {}).get(VARIABLE) == "1"

    assert [s.get("name") for s in steps if VARIABLE in (s.get("env") or {})] == [
        step_name
    ]
    for scope in (parsed, *jobs):
        assert VARIABLE not in (scope.get("env") or {})
    # km_bench reads the same variable, so its budgets must not be judged in these workflows.
    assert not any("km_bench" in str(s.get("run", "")) for s in steps)
    assert "KM_BUILD_BENCH" not in path.read_text(encoding="utf-8")
