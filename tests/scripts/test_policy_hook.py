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
