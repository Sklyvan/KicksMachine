"""Tests for the change-aware stop hook in .claude/hooks/policy.py (D-321)."""

from __future__ import annotations

import importlib.util
import json
import os
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
HOOK = REPO / ".claude" / "hooks" / "policy.py"
_REAL_RUN = subprocess.run


def _load_policy():
    spec = importlib.util.spec_from_file_location("policy_under_test", HOOK)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


policy = _load_policy()


def test_nothing_changed_runs_nothing():
    assert policy.stop_plan([]) == {}


def test_docs_only_change_runs_privacy_and_script_tests_only():
    plan = policy.stop_plan(["docs/PROGRESS.md", "feature_list.json"])
    assert set(plan) == {"privacy", "scripts"}
    assert plan["privacy"] == ["docs/PROGRESS.md", "feature_list.json"]


@pytest.mark.parametrize(
    "path",
    [
        "plugin/Source/dsp/Foo.h",
        "render_cli/main.cpp",
        "bench/bench_eq.cpp",
        "tests/unit/test_eq.cpp",
        "tests/CMakeLists.txt",
        "tests/fixtures/presets/a.json",
        "CMakeLists.txt",
        "cmake/Toolchain.cmake",
    ],
)
def test_cpp_side_changes_run_ctest(path):
    assert "ctest" in policy.stop_plan([path])


def test_script_tests_do_not_trigger_ctest_or_kicklab():
    plan = policy.stop_plan(["tests/scripts/test_layout.py", "scripts/check_emdash.py"])
    assert "ctest" not in plan
    assert "kicklab" not in plan


def test_kicklab_change_runs_unit_tests_plus_changed_acceptance_files():
    plan = policy.stop_plan(
        [
            "tools/kicklab/features/segment.py",
            "tools/kicklab/tests/test_acc_tok_gate.py",
            "tools/kicklab/tests/test_features.py",
        ]
    )
    assert plan["kicklab"] == ["tools/kicklab/tests/test_acc_tok_gate.py"]
    assert "ctest" not in plan


def test_tools_config_change_runs_kicklab():
    assert "kicklab" in policy.stop_plan(["tools/config/style_keywords.yaml"])


def _git(cwd: Path, *args: str) -> str:
    return _REAL_RUN(
        ["git", *args], cwd=cwd, capture_output=True, text=True, check=True
    ).stdout


@pytest.fixture
def temp_repo(tmp_path: Path) -> Path:
    repo = tmp_path / "r"
    repo.mkdir()
    _git(repo, "init", "-q", "-b", "main")
    _git(repo, "config", "user.email", "t@example.invalid")
    _git(repo, "config", "user.name", "t")
    (repo / "a.txt").write_text("one\n", encoding="utf-8")
    _git(repo, "add", "a.txt")
    _git(repo, "commit", "-q", "-m", "init")
    _git(repo, "update-ref", "refs/remotes/origin/main", "HEAD")
    return repo


def test_changed_files_sees_commits_edits_and_untracked(temp_repo: Path):
    assert policy.changed_files(temp_repo) == []
    (temp_repo / "b.txt").write_text("x\n", encoding="utf-8")
    _git(temp_repo, "add", "b.txt")
    _git(temp_repo, "commit", "-q", "-m", "b")
    (temp_repo / "a.txt").write_text("two\n", encoding="utf-8")
    (temp_repo / "c.txt").write_text("new\n", encoding="utf-8")
    assert policy.changed_files(temp_repo) == ["a.txt", "b.txt", "c.txt"]


def test_key_changes_when_any_changed_content_changes(temp_repo: Path):
    (temp_repo / "a.txt").write_text("two\n", encoding="utf-8")
    k1 = policy.stop_key(temp_repo, policy.changed_files(temp_repo))
    assert k1 == policy.stop_key(temp_repo, policy.changed_files(temp_repo))
    (temp_repo / "a.txt").write_text("three\n", encoding="utf-8")
    k2 = policy.stop_key(temp_repo, policy.changed_files(temp_repo))
    assert k2 != k1
    (temp_repo / "u.txt").write_text("u\n", encoding="utf-8")
    k3 = policy.stop_key(temp_repo, policy.changed_files(temp_repo))
    assert k3 != k2


def test_stop_root_is_the_payload_checkout(temp_repo: Path):
    sub = temp_repo / "d"
    sub.mkdir()
    assert policy.stop_root({"cwd": str(sub)}).resolve() == temp_repo.resolve()
    assert policy.stop_root({}) == policy.REPO


def test_stop_with_no_changes_exits_zero_fast(temp_repo: Path):
    proc = _REAL_RUN(
        [sys.executable, str(HOOK), "stop"],
        input=json.dumps({"cwd": str(temp_repo)}),
        capture_output=True,
        text=True,
        env=dict(os.environ, CLAUDE_PROJECT_DIR=str(REPO)),
        check=False,
        timeout=60,
    )
    assert proc.returncode == 0, proc.stderr


def _passthrough_git(fake):
    """Real git (the hook reads the repo state), fake for every check command."""

    def run(cmd, **kwargs):
        if cmd and cmd[0] == "git":
            return _REAL_RUN(cmd, **kwargs)
        return fake(cmd, **kwargs)

    return run


@pytest.fixture
def isolated(monkeypatch, tmp_path):
    monkeypatch.setattr(policy, "PRIVATE", tmp_path / "private")
    monkeypatch.setattr(policy, "REPO", tmp_path / "no_repo")
    calls: list[list[str]] = []

    def fake_run(cmd, **kwargs):
        calls.append(cmd)
        return subprocess.CompletedProcess(cmd, 0, "", "")

    monkeypatch.setattr(policy.subprocess, "run", _passthrough_git(fake_run))
    return calls


def test_privacy_finding_blocks_the_stop(temp_repo: Path, monkeypatch, isolated):
    monkeypatch.setattr(
        policy, "_privacy_findings", lambda root, files: "a.txt: planted"
    )
    (temp_repo / "a.txt").write_text("changed\n", encoding="utf-8")
    with pytest.raises(SystemExit) as exc:
        policy.stop({"cwd": str(temp_repo)})
    assert exc.value.code == 2


def test_failing_check_blocks_the_stop(temp_repo: Path, monkeypatch, tmp_path):
    monkeypatch.setattr(policy, "PRIVATE", tmp_path / "private")
    monkeypatch.setattr(policy, "REPO", tmp_path / "no_repo")
    monkeypatch.setattr(policy, "_privacy_findings", lambda root, files: "")
    monkeypatch.setattr(
        policy.subprocess,
        "run",
        _passthrough_git(
            lambda cmd, **kw: subprocess.CompletedProcess(cmd, 1, "F", "")
        ),
    )
    (temp_repo / "a.txt").write_text("changed\n", encoding="utf-8")
    with pytest.raises(SystemExit) as exc:
        policy.stop({"cwd": str(temp_repo)})
    assert exc.value.code == 2


def test_green_state_is_remembered_and_skipped(temp_repo: Path, monkeypatch, isolated):
    monkeypatch.setattr(policy, "_privacy_findings", lambda root, files: "")
    (temp_repo / "a.txt").write_text("changed\n", encoding="utf-8")
    policy.stop({"cwd": str(temp_repo)})
    first = len(isolated)
    assert first >= 1
    policy.stop({"cwd": str(temp_repo)})
    assert len(isolated) == first, "an unchanged green state must not be checked again"
    (temp_repo / "a.txt").write_text("changed again\n", encoding="utf-8")
    policy.stop({"cwd": str(temp_repo)})
    assert len(isolated) > first


def test_toolchain_env_puts_the_venv_scripts_on_path(monkeypatch, tmp_path):
    """The stop hook finds ctest and cmake from the venv, after the portable clang."""
    repo = tmp_path / "repo"
    scripts = repo / "tools" / ".venv" / "Scripts"
    scripts.mkdir(parents=True)
    tc_bin = repo / ".toolchains" / "llvm-mingw-test" / "bin"
    tc_bin.mkdir(parents=True)
    monkeypatch.setattr(policy, "REPO", repo)
    monkeypatch.setenv("PATH", "original")
    parts = policy._toolchain_env()["PATH"].split(os.pathsep)
    assert parts[:3] == [str(tc_bin), str(scripts), "original"]


def test_toolchain_env_without_a_venv_leaves_path_alone(monkeypatch, tmp_path):
    monkeypatch.setattr(policy, "REPO", tmp_path / "empty")
    monkeypatch.setenv("PATH", "original")
    assert policy._toolchain_env()["PATH"] == "original"
