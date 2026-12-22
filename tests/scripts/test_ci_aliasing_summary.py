"""P3-DSP-026: the CI job summary states the worst alias figure of every gated block.

The aliasing cases write one markdown row per reading into $KM_AA_SUMMARY_DIR (tests/TestUtils.h,
reportAliasing). The workflow must set that directory for the test step and append the files to
$GITHUB_STEP_SUMMARY in a step that also runs when a test failed. Static checks, no network.
"""

from __future__ import annotations

from pathlib import Path

import yaml

REPO = Path(__file__).resolve().parents[2]
VARIABLE = "KM_AA_SUMMARY_DIR"
CI = REPO / ".github" / "workflows" / "ci.yml"


def build_job_steps() -> tuple[dict, list[dict]]:
    workflow = yaml.safe_load(CI.read_text(encoding="utf-8"))
    for job in workflow["jobs"].values():
        steps = job.get("steps", [])
        if any("ctest " in str(s.get("run", "")) for s in steps):
            env = {**(workflow.get("env") or {}), **(job.get("env") or {})}
            return env, steps
    raise AssertionError("no job of ci.yml runs ctest")


def test_the_helper_and_the_gates_write_the_rows() -> None:
    utils = (REPO / "tests" / "TestUtils.h").read_text(encoding="utf-8")
    assert VARIABLE in utils
    for name in (
        "test_aliasing_gate_blocks.cpp",
        "test_voice_aliasing_rich_layers.cpp",
        "test_live_group_sweep.cpp",
    ):
        assert "reportAliasing" in (REPO / "tests" / "unit" / name).read_text(
            encoding="utf-8"
        ), name


def test_ci_sets_an_absolute_summary_directory_for_the_tests() -> None:
    env, steps = build_job_steps()
    test_steps = [s for s in steps if "ctest " in str(s.get("run", ""))]
    for step in test_steps:
        value = str({**env, **(step.get("env") or {})}.get(VARIABLE, ""))
        assert value, f"the step '{step.get('name')}' runs ctest without {VARIABLE}"
        # ctest runs each case from the build tree, so a relative directory would scatter the files.
        anchored = (
            "github.workspace",
            "runner.temp",
            "GITHUB_WORKSPACE",
            "RUNNER_TEMP",
        )
        assert any(a in value for a in anchored) or value.startswith("/"), value


def test_ci_appends_the_rows_to_the_job_summary_even_after_a_failure() -> None:
    _, steps = build_job_steps()
    last_test = max(i for i, s in enumerate(steps) if "ctest " in str(s.get("run", "")))
    appending = [
        s
        for s in steps[last_test + 1 :]
        if VARIABLE in str(s.get("run", ""))
        and "GITHUB_STEP_SUMMARY" in str(s.get("run", ""))
    ]
    assert appending, (
        f"no step after the tests appends ${VARIABLE} to $GITHUB_STEP_SUMMARY"
    )
    assert any("always()" in str(s.get("if", "")) for s in appending), (
        "the summary step must use if: always()"
    )
