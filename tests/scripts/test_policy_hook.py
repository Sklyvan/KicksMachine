"""Tests for .claude/hooks/policy.py: exit code 2 blocks, 0 allows."""

from __future__ import annotations

import json
import os
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
HOOK = REPO / ".claude" / "hooks" / "policy.py"
# Built by concatenation so the fake root never appears literally in this file
# (the privacy scan would flag it while the test environment uses it as the root).
FAKE_ROOT = "Q:\\Fake " + "Lib & Co"
FAKE_ROOT_POSIX = "q:/fake " + "lib & co"


def run(mode: str, payload: dict, env_extra: dict | None = None) -> int:
    env = dict(
        os.environ,
        CLAUDE_PROJECT_DIR=str(REPO),
        KICKLAB_LIBRARY_ROOT=FAKE_ROOT,
    )
    env.update(env_extra or {})
    proc = subprocess.run(
        [sys.executable, str(HOOK), mode],
        input=json.dumps(payload),
        capture_output=True,
        text=True,
        env=env,
        check=False,
    )
    return proc.returncode


def bash(cmd: str) -> int:
    return run("pre-bash", {"tool_name": "Bash", "tool_input": {"command": cmd}})


@pytest.mark.parametrize(
    "cmd",
    [
        "git push --force origin feat/x",
        "git push -f",
        "git commit --no-verify -m x",
        "git push -u origin main",
        "git push origin HEAD:main",
        "ctest --test-dir build -E golden",
        'pytest -k "not slow"',
        f'rm -rf "{FAKE_ROOT}\\pack"',
        f'Remove-Item -LiteralPath "{FAKE_ROOT_POSIX}/x.wav"',
    ],
)
def test_bash_blocked(cmd: str) -> None:
    assert bash(cmd) == 2


@pytest.mark.parametrize(
    "cmd",
    [
        "git status",
        "git push -u origin feat/main-thing-x",
        "ctest --test-dir build -L fast",
        f'Get-ChildItem -LiteralPath "{FAKE_ROOT}"',
    ],
)
def test_bash_allowed(cmd: str) -> None:
    assert bash(cmd) == 0


# Every way to put global options between "git" and the command (D-720).
GIT_OPTIONS = [
    "-c user.name=x",
    "-c user.name=x -c user.email=x@example.invalid",
    '-c "user.name=A B"',
    "-c user.name='A B'",
    '-c user.name="A B"',
    "-C sub/dir",
    '-C "a dir"',
    "--git-dir=x",
    "--git-dir x --work-tree .",
    "-c user.name=A\\ B",
    "-C a\\ b",
    "-C $(git rev-parse --show-toplevel)",
    '-C "$(git rev-parse --show-toplevel)"',
    '"--no-pager"',
    "'-c' a.b=c",
    "--no-pager",
    "-P -c a.b=c --literal-pathspecs",
    "\\\n  -c user.name=x \\\n ",
]
ATTRIBUTED = "Co-Authored-" + "By: Claude <x@example.invalid>"


@pytest.mark.parametrize("options", GIT_OPTIONS)
@pytest.mark.parametrize(
    "command",
    [
        "commit --no-verify -m x",
        "commit -n -m x",
        f'commit -m "x\n\n{ATTRIBUTED}"',
        "push --force origin feat/x",
        "push -f",
        "push origin +feat/x",
        "push -u origin main",
        "push origin HEAD:main",
    ],
)
def test_git_options_do_not_hide_a_forbidden_command(
    options: str, command: str
) -> None:
    assert bash(f"git {command}") == 2
    assert bash(f"git {options} {command}") == 2


@pytest.mark.parametrize(
    "git",
    [
        "git.exe",
        "/usr/bin/git",
        "cd x && git",
        "A=b git",
        '"git"',
        '& "C:\\Program Files\\Git\\cmd\\git.exe"',
    ],
)
def test_other_spellings_of_git_are_seen(git: str) -> None:
    assert bash(f"{git} commit --no-verify -m x") == 2
    assert bash(f"{git} -c user.name=x commit --no-verify -m x") == 2


@pytest.mark.parametrize(
    "cmd",
    [
        "git push https://example.invalid/o/r.git --force feat/x",
        "git push git@example.invalid:o/r.git --force-with-lease feat/x",
        "git commit .git --no-verify -m x",
        "git commit -m git --no-verify -a",
        "git commit -m git -p --no-verify",
    ],
)
def test_a_git_that_is_an_argument_hides_nothing(cmd: str) -> None:
    assert bash(cmd) == 2


@pytest.mark.parametrize(
    "cmd",
    [
        "git -c color.ui=never status",
        "git -C sub/dir log --format=%an main",
        "git --no-pager log -n 5 main",
        "git -c a.b=c show main:docs/PROGRESS.md",
        'git --no-pager log --grep "commit --no-verify"',
    ],
)
def test_git_options_before_a_harmless_command_stay_allowed(cmd: str) -> None:
    assert bash(cmd) == 0


@pytest.mark.parametrize("options", ["", *GIT_OPTIONS])
@pytest.mark.parametrize(
    ("command", "scans"),
    [("commit -m x", ["--staged"]), ("push -u origin feat/x", ["--all", "--stdin"])],
)
def test_git_options_do_not_skip_the_privacy_scan(
    options: str, command: str, scans: list[str], tmp_path: Path
) -> None:
    script = tmp_path / "scripts" / "privacy_scan.py"
    script.parent.mkdir()
    log = tmp_path / "log.txt"
    script.write_text(
        f"import sys\nopen({str(log)!r}, 'a').write(sys.argv[1] + '\\n')\n",
        encoding="utf-8",
    )
    payload = {
        "tool_name": "Bash",
        "tool_input": {"command": f"git {options} {command}"},
    }
    assert run("pre-bash", payload, {"CLAUDE_PROJECT_DIR": str(tmp_path)}) == 0
    assert log.read_text(encoding="utf-8").split() == scans


def edit(path: str, content: str, agent: str | None = None, tool: str = "Write") -> int:
    payload: dict = {
        "tool_name": tool,
        "tool_input": {"file_path": str(REPO / path), "content": content},
    }
    if agent:
        payload["agent_type"] = agent
    return run("pre-edit", payload)


def test_em_dash_blocked() -> None:
    assert edit("docs/new.md", "a \u2014 b") == 2


def test_attribution_blocked() -> None:
    assert edit("docs/new.md", "Co-Authored-By: Claude <x@anthropic.com>") == 2


def test_library_root_content_blocked() -> None:
    assert edit("docs/new.md", f"see {FAKE_ROOT_POSIX}/") == 2


def test_clean_write_allowed() -> None:
    assert edit("docs/new.md", "plain text") == 0


def test_library_write_blocked() -> None:
    payload = {
        "tool_name": "Write",
        "tool_input": {"file_path": FAKE_ROOT + "\\x.txt", "content": "x"},
    }
    assert run("pre-edit", payload) == 2


def test_workflow_edit_reserved() -> None:
    assert edit(".github/workflows/ci.yml", "name: x") == 2
    assert edit(".github/workflows/ci.yml", "name: x", agent="ci-release-engineer") == 0


def _feature_list_with(passes: bool) -> str:
    """Return feature_list.json with one feature whose current value differs set to `passes`.

    Picks the first feature that does not already hold `passes`, so the edit is a real flip
    even after the evaluator has passed some features.
    """
    data = json.loads((REPO / "feature_list.json").read_text(encoding="utf-8"))
    target = next(f for f in data["features"] if f["passes"] != passes)
    target["passes"] = passes
    return json.dumps(data)


def test_only_evaluator_flips_passes() -> None:
    assert edit("feature_list.json", _feature_list_with(True)) == 2
    assert (
        edit("feature_list.json", _feature_list_with(True), agent="dsp-engineer") == 2
    )
    assert edit("feature_list.json", _feature_list_with(True), agent="evaluator") == 0


def test_feature_deletion_blocked() -> None:
    data = json.loads((REPO / "feature_list.json").read_text(encoding="utf-8"))
    data["features"].pop()
    assert edit("feature_list.json", json.dumps(data), agent="evaluator") == 2
