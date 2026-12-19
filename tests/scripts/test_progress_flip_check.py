"""Tests for scripts/check_progress_updated.py (P0-DOC-005), in temporary git repos."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "check_progress_updated.py"


def git(repo: Path, *args: str) -> str:
    return subprocess.run(
        ["git", "-c", "user.name=t", "-c", "user.email=t@example.com", *args],
        cwd=repo,
        check=True,
        capture_output=True,
        text=True,
    ).stdout


def write_features(repo: Path, passes: dict[str, bool]) -> None:
    feats = [{"id": k, "passes": v} for k, v in passes.items()]
    (repo / "feature_list.json").write_text(
        json.dumps({"schema_version": 1, "features": feats}), encoding="utf-8"
    )


def commit(repo: Path, msg: str) -> str:
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", msg)
    return git(repo, "rev-parse", "HEAD").strip()


def check(repo: Path, rev_range: str) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--repo", str(repo), rev_range],
        check=False,
        capture_output=True,
        text=True,
    )


@pytest.fixture
def repo(tmp_path: Path) -> tuple[Path, str]:
    git(tmp_path, "init", "-q")
    (tmp_path / "docs").mkdir()
    (tmp_path / "docs" / "PROGRESS.md").write_text("# Progress\n", encoding="utf-8")
    write_features(tmp_path, {"A": False, "B": False})
    return tmp_path, commit(tmp_path, "base")


def test_flip_without_progress_change_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_features(path, {"A": True, "B": False})
    commit(path, "flip A")
    proc = check(path, f"{base}..HEAD")
    assert proc.returncode == 1
    assert "PROGRESS.md" in proc.stderr and "A" in proc.stderr


def test_flip_with_progress_change_passes(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_features(path, {"A": True, "B": False})
    (path / "docs" / "PROGRESS.md").write_text("# Progress\nA done\n", encoding="utf-8")
    commit(path, "flip A")
    assert check(path, f"{base}..HEAD").returncode == 0


def test_flip_back_to_false_also_requires_progress(repo: tuple[Path, str]) -> None:
    path, _ = repo
    write_features(path, {"A": True, "B": False})
    (path / "docs" / "PROGRESS.md").write_text("x\n", encoding="utf-8")
    mid = commit(path, "flip A")
    write_features(path, {"A": False, "B": False})
    commit(path, "unflip A")
    assert check(path, f"{mid}..HEAD").returncode == 1


def test_feature_list_edit_without_flip_passes(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_features(path, {"A": False, "B": False, "C": False})
    commit(path, "add C")
    assert check(path, f"{base}..HEAD").returncode == 0


def test_progress_only_and_unrelated_commits_pass(repo: tuple[Path, str]) -> None:
    path, base = repo
    (path / "docs" / "PROGRESS.md").write_text("more\n", encoding="utf-8")
    commit(path, "progress")
    (path / "other.txt").write_text("x", encoding="utf-8")
    commit(path, "other")
    assert check(path, f"{base}..HEAD").returncode == 0


def test_one_bad_commit_in_a_range_fails_the_range(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_features(path, {"A": True, "B": False})
    (path / "docs" / "PROGRESS.md").write_text("a\n", encoding="utf-8")
    commit(path, "flip A with progress")
    write_features(path, {"A": True, "B": True})
    bad = commit(path, "flip B without progress")
    proc = check(path, f"{base}..HEAD")
    assert proc.returncode == 1
    assert bad[:10] in proc.stderr


def test_new_feature_added_as_passing_requires_progress(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_features(path, {"A": False, "B": False, "C": True})
    commit(path, "add passing C")
    assert check(path, f"{base}..HEAD").returncode == 1


def test_bad_range_is_an_error(repo: tuple[Path, str]) -> None:
    assert check(repo[0], "nope..HEAD").returncode == 1


def test_script_runs_against_the_real_repo_history() -> None:
    root = SCRIPT.parents[1]
    head = git(root, "rev-parse", "HEAD").strip()
    assert check(root, f"{head}..{head}").returncode == 0
