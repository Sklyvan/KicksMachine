"""pluginval runs its GUI tests in ci.yml and release.yml (the plugin has a real editor).

The steps run here in a real bash with stand-ins for the download, the unpacking and pluginval, so
the arguments, the exit code (through tee in ci.yml) and the log are tested, not only the text.
"""

from __future__ import annotations

import os
import subprocess
from pathlib import Path

import pytest
import yaml

WORKFLOWS = Path(__file__).resolve().parents[2] / ".github" / "workflows"
STEP_NAME = "pluginval (strictness 10)"
BUNDLE = "build/a dir/KicksMachine.vst3"
BINARIES = {
    "Windows": "pluginval.exe",
    "macOS": "pluginval.app/Contents/MacOS/pluginval",
}
ARGUMENTS = [
    "--strictness-level",
    "10",
    "--validate-in-process",
    "--timeout-ms",
    "600000",
    "--random-seed",
    "1",
    "--sample-rates",
    "44100,48000,96000,192000",
    "--block-sizes",
    "32,64,128,256,512,1024,2048",
    "--validate",
    BUNDLE,
]
# What pluginval 1.0.4 does on a path that holds no plugin.
REFUSAL = 'echo "!!! Test 1 failed: FAILURE"; echo "*** FAILED"; exit 1'


def build_job(workflow: str) -> dict:
    parsed = yaml.safe_load((WORKFLOWS / workflow).read_text(encoding="utf-8"))
    return parsed["jobs"]["build"]


def the_step(workflow: str) -> dict:
    found = [s for s in build_job(workflow)["steps"] if s.get("name") == STEP_NAME]
    assert len(found) == 1, f"{workflow}: {len(found)} steps named {STEP_NAME!r}"
    return found[0]


def script(path: Path, body: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(f"#!/bin/sh\n{body}\n", encoding="utf-8")
    path.chmod(0o755)


def run_step(
    tmp_path: Path, workflow: str, system: str, pluginval: str, control: str = REFUSAL
) -> subprocess.CompletedProcess[str]:
    """The step of ``workflow`` as the runner runs it.

    ``pluginval`` is the stand-in's body for the real bundle, ``control`` for any other path.
    """
    for tool in ("curl", "7z", "unzip"):
        script(tmp_path / "bin" / tool, "exit 0")
    body = f"""for last; do :; done
if [ "$last" != '{BUNDLE}' ]; then
{control}
fi
{pluginval}"""
    script(tmp_path / BINARIES[system], body)
    text = the_step(workflow)["run"]
    text = text.replace("${{ runner.os }}", system)
    text = text.replace("${{ steps.vst3.outputs.path }}", BUNDLE)
    assert "${{" not in text, "an expression this test does not fill in"
    return subprocess.run(
        ["bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", text],
        cwd=tmp_path,
        capture_output=True,
        text=True,
        check=False,
        env={
            **os.environ,
            "PATH": f"{tmp_path / 'bin'}{os.pathsep}{os.environ['PATH']}",
            "PLUGINVAL_VERSION": "v0.0.0",
        },
    )


both = pytest.mark.parametrize("workflow", ["ci.yml", "release.yml"])
systems = pytest.mark.parametrize("system", ["Windows", "macOS"])
posix = pytest.mark.skipif(os.name == "nt", reason="the stand-ins are sh scripts")


@both
def test_no_step_skips_the_gui_tests(workflow: str) -> None:
    for step in build_job(workflow)["steps"]:
        assert "--skip-gui-tests" not in str(step.get("run", "")), step.get("name")


@both
def test_nothing_lets_a_failure_pass(workflow: str) -> None:
    job, step = build_job(workflow), the_step(workflow)
    assert "if" not in step
    assert "continue-on-error" not in step and "continue-on-error" not in job
    # bash sets pipefail; the default shell of a Windows runner would not.
    assert step["shell"] == "bash"


@posix
@both
@systems
def test_pluginval_gets_these_arguments_and_no_others(
    tmp_path: Path, workflow: str, system: str
) -> None:
    done = run_step(tmp_path, workflow, system, 'for a in "$@"; do echo "arg:$a"; done')
    assert done.returncode == 0, done.stderr
    lines = done.stdout.splitlines()
    assert [a.removeprefix("arg:") for a in lines] == ARGUMENTS


# 139: a crash in the editor, which --validate-in-process turns into the death of pluginval.
@posix
@both
@systems
@pytest.mark.parametrize("code", [0, 1, 139])
def test_the_exit_code_and_the_result_line_survive(
    tmp_path: Path, workflow: str, system: str, code: int
) -> None:
    result = "SUCCESS" if code == 0 else "*** FAILED: 1 TESTS"
    body = f'echo "Starting tests in: pluginval / Editor"; echo "{result}" >&2; exit {code}'
    done = run_step(tmp_path, workflow, system, body)
    assert done.returncode == code, done.stderr
    if workflow == "ci.yml":
        log = (tmp_path / "plugin-checks" / "pluginval.log").read_text(encoding="utf-8")
        assert log.splitlines() == ["Starting tests in: pluginval / Editor", result]
        assert result in done.stdout
    else:
        assert result in done.stderr


@posix
@both
@systems
def test_a_failure_is_not_retried(tmp_path: Path, workflow: str, system: str) -> None:
    # Fails the first time only: a retry would turn the step green.
    body = 'echo run >> calls; [ "$(wc -l < calls)" -gt 1 ]'
    done = run_step(tmp_path, workflow, system, body)
    assert done.returncode != 0
    assert (tmp_path / "calls").read_text(encoding="utf-8") == "run\n"


# P5-PLG-003 row 10: the same binary and options must refuse a path without a plugin.
@posix
@both
@systems
def test_the_control_runs_with_the_same_options_on_a_path_without_a_plugin(
    tmp_path: Path, workflow: str, system: str
) -> None:
    control = f'printf "%s\\n" "$@" > control-args; {REFUSAL}'
    done = run_step(tmp_path, workflow, system, 'echo "SUCCESS"', control)
    assert done.returncode == 0, done.stderr
    args = (tmp_path / "control-args").read_text(encoding="utf-8").splitlines()
    assert args[:-1] == ARGUMENTS[:-1]
    assert not (tmp_path / args[-1]).exists()
    if workflow == "ci.yml":
        log = (tmp_path / "plugin-checks" / "pluginval.log").read_text(encoding="utf-8")
        assert log == "SUCCESS\n"


@posix
@both
@systems
@pytest.mark.parametrize(
    ("pluginval", "control"),
    [
        ("exit 0", "echo SUCCESS; exit 0"),
        ("exit 0", 'echo "*** FAILED"; exit 0'),
        ("exit 0", "exit 1"),
        ("exit 0", "echo Segmentation fault >&2; exit 139"),
        ('rm "$0"', REFUSAL),  # gone before the control: 127
        ('chmod -x "$0"', REFUSAL),  # does not start: 126
    ],
    ids=[
        "accepts",
        "accepts-with-text",
        "silent",
        "crash",
        "missing",
        "not-executable",
    ],
)
def test_the_step_fails_unless_the_control_is_refused(
    tmp_path: Path, workflow: str, system: str, pluginval: str, control: str
) -> None:
    done = run_step(tmp_path, workflow, system, pluginval, control)
    assert done.returncode != 0, done.stdout
    assert "did not refuse" in done.stderr


# P5-PLG-010: the log is in the job summary, whatever the result. 149 lines on both systems so far.
@posix
@pytest.mark.parametrize("result", ["SUCCESS", "*** FAILED: 1 TESTS"])
def test_the_whole_log_is_in_the_job_summary(tmp_path: Path, result: str) -> None:
    steps = build_job("ci.yml")["steps"]
    names = [s.get("name") for s in steps]
    step = steps[names.index("Job summary")]
    assert step["if"] == "always()"
    assert names.index("Job summary") > names.index(STEP_NAME)
    log = [f"line {i}" for i in range(300)] + [result]
    (tmp_path / "plugin-checks").mkdir()
    (tmp_path / "plugin-checks" / "pluginval.log").write_text(
        "\n".join(log) + "\n", encoding="utf-8"
    )
    text = step["run"]
    for expression in (
        "matrix.key",
        "steps.vst3.outputs.path",
        "steps.standalone.outputs.path",
    ):
        text = text.replace(f"${{{{ {expression} }}}}", "x")
    assert "${{" not in text, "an expression this test does not fill in"
    summary = tmp_path / "summary.md"
    done = subprocess.run(
        ["bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", text],
        cwd=tmp_path,
        capture_output=True,
        text=True,
        check=False,
        env={**os.environ, "GITHUB_STEP_SUMMARY": str(summary)},
    )
    assert done.returncode == 0, done.stderr
    assert "\n".join(log) in summary.read_text(encoding="utf-8")
