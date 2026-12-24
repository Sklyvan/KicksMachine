"""A failing test must not take the plugin evidence of the ci.yml build job with it.

macOS is only built on main, nightly and by hand, and one timing test once skipped every plugin step
there. The cases below replay GitHub's step selection: a step without a status function in its
condition runs only while the job is green. Static checks, no network.
"""

from __future__ import annotations

from pathlib import Path

import pytest
import yaml

CI = Path(__file__).resolve().parents[2] / ".github" / "workflows" / "ci.yml"

BUILD = "Build"
TESTS = "Tests (unit, golden, tolerance, aliasing)"
SMOKE = "Render smoke test"
VST3 = "Locate VST3 bundle"
PLUGINVAL = "pluginval (strictness 10)"
PARAMS = "Plugin probe, parameter list (P5-PAR-001 row 1, P5-PLG-001 row 9)"
STATE = "Plugin probe, state round trip (P5-PAR-001 row 8)"
NETWORK = "No network code in the built binaries (P5-PRV-001)"
UP_VST3 = "Upload VST3"
STANDALONE = "Locate Standalone app"
UP_STANDALONE = "Upload Standalone"
EVIDENCE = [
    SMOKE,
    VST3,
    PLUGINVAL,
    PARAMS,
    STATE,
    NETWORK,
    UP_VST3,
    STANDALONE,
    UP_STANDALONE,
]
ALWAYS = [
    "Measured readings (KM_READING lines of the tests)",
    "Aliasing figures in the job summary",
    "Upload pluginval log and probe output",
    "Job summary",
]


def build_job() -> dict:
    return yaml.safe_load(CI.read_text(encoding="utf-8"))["jobs"]["build"]


def name_of(step: dict) -> str:
    return step.get("name") or step["uses"].split("@")[0]


def holds(term: str, green: bool, cancelled: bool, outcomes: dict[str, str]) -> bool:
    """One term of a step condition; an unknown form fails the test."""
    simple = {
        "always()": True,
        "success()": green and not cancelled,
        "!cancelled()": not cancelled,
        "runner.os == 'Windows'": True,
    }
    if term in simple:
        return simple[term]
    left, _, right = term.partition(" == ")
    parts = left.split(".")
    assert len(parts) == 3 and parts[0] == "steps" and parts[2] == "outcome", term
    assert parts[1] in outcomes, f"{term}: no earlier step has this id"
    return outcomes[parts[1]] == right.strip("'")


def simulate(
    failing: set[str], cancel_at: str | None = None
) -> tuple[dict[str, str], str]:
    """The outcome of every step and the result of the job."""
    result: dict[str, str] = {}
    outcomes: dict[str, str] = {}
    green, cancelled = True, False
    for step in build_job()["steps"]:
        name = name_of(step)
        cancelled = cancelled or name == cancel_at
        condition = str(step.get("if", "success()")).strip()
        condition = condition.removeprefix("${{").removesuffix("}}").strip()
        terms = [t.strip() for t in condition.split("&&")]
        if not any(t.endswith("()") for t in terms):
            terms.append("success()")
        runs = all(holds(t, green, cancelled, outcomes) for t in terms)
        outcome = "skipped"
        if runs:
            outcome = "failure" if name in failing else "success"
        result[name] = outcome
        if "id" in step:
            outcomes[step["id"]] = outcome
        if outcome == "failure" and not step.get("continue-on-error"):
            green = False
    if cancelled:
        return result, "cancelled"
    return result, "success" if green else "failure"


def ran(result: dict[str, str]) -> set[str]:
    return {name for name, outcome in result.items() if outcome != "skipped"}


def test_every_step_named_here_exists_once() -> None:
    names = [name_of(s) for s in build_job()["steps"]]
    for name in [BUILD, TESTS, *EVIDENCE, *ALWAYS]:
        assert names.count(name) == 1, name


def test_a_green_run_runs_everything() -> None:
    result, job = simulate(set())
    assert job == "success"
    assert set(result.values()) == {"success"}


def test_failed_tests_keep_all_plugin_evidence_and_the_job_red() -> None:
    result, job = simulate({TESTS})
    assert job == "failure"
    assert {BUILD, TESTS, *EVIDENCE, *ALWAYS} <= ran(result)


@pytest.mark.parametrize("failing", ["Configure", BUILD])
def test_without_a_build_nothing_follows(failing: str) -> None:
    result, job = simulate({failing})
    assert job == "failure"
    assert not ran(result) & {TESTS, *EVIDENCE}
    assert set(ALWAYS) <= ran(result)


@pytest.mark.parametrize("failing", [SMOKE, PLUGINVAL, PARAMS, STATE, UP_VST3])
def test_these_failures_skip_no_other_evidence(failing: str) -> None:
    result, job = simulate({failing})
    assert job == "failure"
    assert {TESTS, *EVIDENCE, *ALWAYS} <= ran(result)


def test_a_failed_network_check_skips_pluginval_only() -> None:
    # pluginval and the network check may carry no condition (test_ci_pluginval_gui.py,
    # test_no_network_ci.py), so the later of the two needs the earlier one green.
    result, job = simulate({NETWORK})
    assert job == "failure"
    assert {TESTS, *EVIDENCE, *ALWAYS} - ran(result) == {PLUGINVAL}


def test_without_the_bundle_its_users_are_skipped() -> None:
    result, job = simulate({VST3})
    assert job == "failure"
    assert not ran(result) & {PLUGINVAL, NETWORK, UP_VST3}
    assert {TESTS, SMOKE, PARAMS, STATE, UP_STANDALONE} <= ran(result)
    # pluginval did not run, so the probe step makes its own output folder.
    step = next(s for s in build_job()["steps"] if s.get("name") == PARAMS)
    assert step["run"].index("mkdir -p plugin-checks") < step["run"].index(
        "schema.json"
    )


def test_without_the_standalone_there_is_no_upload_of_it() -> None:
    result, job = simulate({STANDALONE})
    assert job == "failure"
    assert result[UP_STANDALONE] == "skipped"
    assert result[TESTS] == "success"


@pytest.mark.parametrize("at", [BUILD, VST3, PLUGINVAL, PARAMS, UP_VST3, TESTS])
def test_a_cancelled_run_starts_nothing_more(at: str) -> None:
    result, job = simulate(set(), cancel_at=at)
    assert job == "cancelled"
    names = [name_of(s) for s in build_job()["steps"]]
    after = set(names[names.index(at) :])
    assert ran(result) & after == after & set(ALWAYS)


def test_no_check_may_turn_red_into_green() -> None:
    job = build_job()
    assert "continue-on-error" not in job
    allowed = [s["name"] for s in job["steps"] if "continue-on-error" in s]
    assert allowed == [ALWAYS[0]]


def test_a_hung_pluginval_leaves_the_tests_their_time() -> None:
    # Longest durations in seconds of the runs 51518500544 and 51501800002, Windows and macOS.
    build, tests, pluginval, rest = 776, 1800, 60, 120
    job = build_job()
    step = next(s for s in job["steps"] if s.get("name") == PLUGINVAL)
    limit = step.get("timeout-minutes")
    assert limit is not None, "a hang would use up the job's time"
    # Room for a slow runner, and the job still finishes when pluginval hits its limit.
    assert limit * 60 >= 3 * pluginval
    assert build + limit * 60 + tests + rest <= job["timeout-minutes"] * 60
