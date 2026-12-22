"""D-391: the sharded ctest jobs run every test exactly once."""

from __future__ import annotations

import os
import shutil
import sys
from pathlib import Path

import yaml

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))

import ctest_shards

LISTING = """Test project /x/build
  Test   #1: a test (with: colon)
  Test  #20: Test #99: a name that looks like a line

Total Tests: 2
"""


def test_parse_listing():
    assert ctest_shards.parse_listing(LISTING) == [1, 20]


def test_a_partition_passes():
    assert ctest_shards.partition_errors([1, 2, 3, 4, 5], [[1, 3, 5], [2, 4]]) == []


def test_bad_partitions_fail():
    assert ctest_shards.partition_errors([1, 2, 3], [[1], [2]])  # missing
    assert ctest_shards.partition_errors([1, 2], [[1, 2], [2]])  # twice
    assert ctest_shards.partition_errors([1], [[1], []])  # empty shard
    assert ctest_shards.partition_errors([1], [[1], [7]])  # unknown test
    assert ctest_shards.partition_errors([], [[], []])  # nothing selected


def _ctest_dir() -> Path:
    """Folder of ctest: on PATH (CI runners), else the pinned one in the project venv. The stop hook
    runs pytest without either activated, and a worktree has its venv in the main checkout."""
    found = shutil.which("ctest")
    if found:
        return Path(found).parent
    for base in (REPO, *REPO.parents):
        for sub in ("Scripts", "bin"):
            folder = base / "tools" / ".venv" / sub
            if shutil.which("ctest", path=str(folder)):
                return folder
    raise AssertionError("ctest not found on PATH or in tools/.venv")


def test_fixture_setup_tests_are_counted_once(tmp_path, capsys, monkeypatch):
    """A setup test that ctest adds to a second shard is not an overlap of the slices."""
    monkeypatch.setenv("PATH", f"{_ctest_dir()}{os.pathsep}{os.environ['PATH']}")
    lines = []
    for name in ("setup", "b", "c", "needs"):
        lines.append(f'add_test({name} "cmake" "-E" "true")')
    lines.append("set_tests_properties(setup PROPERTIES FIXTURES_SETUP f)")
    lines.append("set_tests_properties(needs PROPERTIES FIXTURES_REQUIRED f)")
    (tmp_path / "CTestTestfile.cmake").write_text("\n".join(lines), encoding="utf-8")
    assert ctest_shards.main(["--test-dir", str(tmp_path), "--shards", "2"]) == 0
    assert "tests: 4, shards: [2, 2]" in capsys.readouterr().out


def _sanitizer_job() -> dict:
    text = (REPO / ".github" / "workflows" / "linux-quality.yml").read_text(
        encoding="utf-8"
    )
    return yaml.safe_load(text)["jobs"]


def _check_matrix(entries: list[dict]) -> None:
    """For one job variant: shard numbers are exactly 1..shards, so no slice is left out."""
    total = entries[0]["shards"]
    assert all(e["shards"] == total for e in entries), entries
    assert sorted(e["shard"] for e in entries) == list(range(1, total + 1)), entries


def test_the_workflow_matrix_has_every_shard():
    jobs = _sanitizer_job()
    entries = jobs["sanitizers"]["strategy"]["matrix"]["include"]
    by_name: dict[str, list[dict]] = {}
    for e in entries:
        by_name.setdefault(e["sanitizer"], []).append(e)
    assert set(by_name) == {"asan", "tsan", "rtsan"}
    for group in by_name.values():
        _check_matrix(group)
    _check_matrix(jobs["debug-tests"]["strategy"]["matrix"]["include"])


def test_sharded_jobs_prove_the_partition_before_they_test():
    jobs = _sanitizer_job()
    for name in ("sanitizers", "debug-tests"):
        runs = [s.get("run", "") for s in jobs[name]["steps"]]
        check = next(i for i, r in enumerate(runs) if "scripts/ctest_shards.py" in r)
        test = next(i for i, r in enumerate(runs) if r.startswith("ctest "))
        assert check < test, name
        assert "-I " in runs[test] and "matrix.shards" in runs[test], name
        assert " -E " not in runs[test], name
