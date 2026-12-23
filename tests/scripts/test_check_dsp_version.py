"""P1-ENG-011: scripts/check_dsp_version.py, the gate that makes a sound change bump KM_DSP_VERSION.

Contract docs/contracts/P1-ENG-011.md, D-368 and D-370, procedure docs/DSP_VERSION.md. Every case
builds a throwaway git repository (SHA-256 objects, like this one) and runs the script as a
subprocess: `python check_dsp_version.py --repo DIR --base REV`. The script compares the working tree
(so uncommitted edits count) with the merge base of REV and HEAD.

Exit 0: nothing to do. Exit 1: a protected golden value moved without a higher version, the version
went down, or record and CMakeLists.txt disagree; the message names the file and the procedure page.
"""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "check_dsp_version.py"
PROCEDURE = "docs/DSP_VERSION.md"
RECORD = "tests/golden/dsp_version.json"
V = 7  # the synthetic repository's version; nothing to do with the real build's


def git(repo: Path, *args: str) -> str:
    return subprocess.run(
        [
            "git",
            "-c",
            "user.name=t",
            "-c",
            "user.email=t@example.com",
            "-c",
            "core.autocrlf=false",
            *args,
        ],
        cwd=repo,
        check=True,
        capture_output=True,
        text=True,
    ).stdout


def write(repo: Path, rel: str, text: str) -> None:
    path = repo / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.encode("utf-8"))


def commit(repo: Path, msg: str) -> str:
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "--allow-empty", "-m", msg)
    return git(repo, "rev-parse", "HEAD").strip()


def cmake(version: object, extra: str = "") -> str:
    return (
        "cmake_minimum_required(VERSION 3.25)\n"
        "# Bump when DSP output changes for identical parameters.\n"
        f"set(KM_DSP_VERSION {version})\n{extra}"
    )


def golden(hash_: str) -> str:
    return json.dumps(
        {"description": "d", "cases": [{"hash": hash_, "samples": [0.25, -0.5]}]},
        indent=2,
    )


def record(version: object = V, **over: object) -> dict:
    base = {
        "format": "kicksmachine.dsp-version",
        "description": "d",
        "dsp_version": version,
        "golden_files": {"render_a.json": "aaaaaaaaaaaaaaaa"},
        "tables": {"BlepTables.h:kBlepResidual": "1111111111111111"},
        "renders": [
            {
                "name": "all blocks, live, 48000",
                "rate": 48000,
                "quality": "live",
                "length": 128,
                "hashes": {"windows-x64-clang": "2222222222222222"},
                "samples": [0.5, -0.25],
            }
        ],
    }
    base.update(over)
    return base


def write_record(repo: Path, rec: dict) -> None:
    write(repo, RECORD, json.dumps(rec, indent=2) + "\n")


def set_version(repo: Path, version: int) -> None:
    """A complete bump: CMakeLists.txt and a regenerated record."""
    write(repo, "CMakeLists.txt", cmake(version))
    rec = json.loads((repo / RECORD).read_text(encoding="utf-8"))
    rec["dsp_version"] = version
    write_record(repo, rec)


def init(repo: Path, with_record: bool = True) -> str:
    repo.mkdir(parents=True, exist_ok=True)
    git(repo, "init", "-q", "--object-format=sha256", "-b", "main")
    write(repo, "CMakeLists.txt", cmake(V))
    write(repo, "docs/NOTES.md", "notes\n")
    write(repo, "plugin/Source/dsp/Gain.h", "// gain\nconstexpr float kGain = 0.5f;\n")
    write(repo, "tests/unit/test_gain.cpp", "// test\n")
    write(repo, "tests/golden/README.md", "protected\n")
    write(repo, "tests/golden/render_a.json", golden("0123456789abcdef"))
    write(repo, "tests/golden/schema.json", json.dumps({"params": [1, 2]}))
    write(repo, "tests/golden/tolerances.json", json.dumps({"distance": 0.5}))
    if with_record:
        write_record(repo, record())
    base = commit(repo, "base")
    git(repo, "checkout", "-q", "-b", "feature")
    return base


@pytest.fixture
def repo(tmp_path: Path) -> tuple[Path, str]:
    path = tmp_path / "r"
    return path, init(path)


def check(repo: Path, base: str) -> subprocess.CompletedProcess:
    # -I -S: standard library only, so CI can run it without installing the requirements.
    return subprocess.run(
        [sys.executable, "-I", "-S", str(SCRIPT), "--repo", str(repo), "--base", base],
        check=False,
        capture_output=True,
        text=True,
    )


def assert_passes(repo: Path, base: str) -> None:
    assert SCRIPT.is_file(), f"{SCRIPT.name} does not exist"
    proc = check(repo, base)
    assert proc.returncode == 0, proc.stdout + proc.stderr


def assert_fails(repo: Path, base: str, *names: str) -> str:
    assert SCRIPT.is_file(), f"{SCRIPT.name} does not exist"
    proc = check(repo, base)
    out = proc.stdout + proc.stderr
    assert proc.returncode == 1, f"exit {proc.returncode}: {out}"
    assert "Traceback" not in out, out
    for name in (PROCEDURE, *names):
        assert name in out, f"the message does not name {name}: {out}"
    return out


# ---------------------------------------------------------------- changes that need no bump


def test_unchanged_tree_passes(repo: tuple[Path, str]) -> None:
    assert_passes(*repo)


@pytest.mark.parametrize(
    ("rel", "text"),
    [
        ("docs/NOTES.md", "more notes, KM_DSP_VERSION 99\n"),
        (
            "plugin/Source/dsp/Gain.h",
            "// gain, explained better\nconstexpr float kGain = 0.5f;\n",
        ),
        ("tests/unit/test_gain.cpp", "// a stricter test\n"),
        ("tests/golden/README.md", "protected, reworded\n"),
        (
            "CMakeLists.txt",
            cmake(V, '# set(KM_DSP_VERSION 99) was never set\noption(X "x" ON)\n'),
        ),
    ],
    ids=[
        "docs",
        "comment in DSP source",
        "test file",
        "golden README",
        "other CMake lines",
    ],
)
def test_a_change_that_moves_no_golden_value_needs_no_bump(
    repo: tuple[Path, str], rel: str, text: str
) -> None:
    path, base = repo
    write(path, rel, text)
    commit(path, "edit")
    assert_passes(path, base)


def test_a_new_golden_file_needs_no_bump(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "tests/golden/preset_new.json", golden("fedcba9876543210"))
    assert_passes(path, base)  # untracked
    commit(path, "new golden file")
    assert_passes(path, base)


def test_listing_a_new_golden_file_in_the_record_needs_no_bump(
    repo: tuple[Path, str],
) -> None:
    path, base = repo
    write(path, "tests/golden/preset_new.json", golden("fedcba9876543210"))
    rec = record()
    rec["golden_files"]["preset_new.json"] = "bbbbbbbbbbbbbbbb"
    write_record(path, rec)
    commit(path, "new golden file, listed")
    assert_passes(path, base)


def test_adding_a_platform_tag_to_the_record_needs_no_bump(
    repo: tuple[Path, str],
) -> None:
    # D-369: the evaluator adds the Linux and macOS hashes from the CI log.
    path, base = repo
    rec = record()
    rec["renders"][0]["hashes"]["linux-x64-gcc"] = "3333333333333333"
    write_record(path, rec)
    commit(path, "linux tag")
    assert_passes(path, base)


def test_reformatting_the_record_or_crlf_needs_no_bump(repo: tuple[Path, str]) -> None:
    path, base = repo
    for rel in (RECORD, "tests/golden/render_a.json", "tests/golden/tolerances.json"):
        data = (path / rel).read_bytes().replace(b"\r\n", b"\n")
        (path / rel).write_bytes(data.replace(b"\n", b"\r\n"))
    assert_passes(path, base)


def test_the_first_record_needs_no_bump(tmp_path: Path) -> None:
    # The change that introduces the record: the base has none.
    path = tmp_path / "r"
    base = init(path, with_record=False)
    write_record(path, record())
    commit(path, "add the record")
    assert_passes(path, base)


def test_a_golden_change_that_was_reverted_passes(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    commit(path, "oops")
    write(path, "tests/golden/render_a.json", golden("0123456789abcdef"))
    commit(path, "revert")
    assert_passes(path, base)


# ---------------------------------------------------------------- moved values need a bump


@pytest.mark.parametrize(
    ("rel", "text"),
    [
        ("tests/golden/render_a.json", golden("0000000000000000")),
        ("tests/golden/tolerances.json", json.dumps({"distance": 5.0})),
    ],
    ids=["render golden", "tolerances"],
)
@pytest.mark.parametrize("committed", [True, False], ids=["committed", "uncommitted"])
def test_a_changed_golden_file_without_a_bump_fails(
    repo: tuple[Path, str], rel: str, text: str, committed: bool
) -> None:
    path, base = repo
    write(path, rel, text)
    if committed:
        commit(path, "sound change")
    assert_fails(path, base, Path(rel).name)


@pytest.mark.parametrize(
    "rel", ["tests/golden/render_a.json", "tests/golden/tolerances.json", RECORD]
)
def test_a_deleted_golden_file_fails(repo: tuple[Path, str], rel: str) -> None:
    path, base = repo
    (path / rel).unlink()
    commit(path, "delete")
    assert_fails(path, base, Path(rel).name)


def test_a_renamed_golden_file_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    git(path, "mv", "tests/golden/render_a.json", "tests/golden/render_b.json")
    commit(path, "rename")
    assert_fails(path, base, "render_a.json")


def _edit_render_hash(rec: dict) -> None:
    rec["renders"][0]["hashes"]["windows-x64-clang"] = "9999999999999999"


def _edit_samples(rec: dict) -> None:
    rec["renders"][0]["samples"][0] = 0.75


def _edit_table(rec: dict) -> None:
    rec["tables"]["BlepTables.h:kBlepResidual"] = "9999999999999999"


def _edit_golden_hash(rec: dict) -> None:
    rec["golden_files"]["render_a.json"] = "9999999999999999"


def _drop_entry(rec: dict) -> None:
    del rec["golden_files"]["render_a.json"]


def _drop_tag(rec: dict) -> None:
    del rec["renders"][0]["hashes"]["windows-x64-clang"]


def _drop_render(rec: dict) -> None:
    rec["renders"] = []


@pytest.mark.parametrize(
    "edit",
    [
        _edit_render_hash,
        _edit_samples,
        _edit_table,
        _edit_golden_hash,
        _drop_entry,
        _drop_tag,
        _drop_render,
    ],
)
def test_a_changed_or_removed_record_value_without_a_bump_fails(
    repo: tuple[Path, str], edit
) -> None:
    path, base = repo
    rec = record()
    edit(rec)
    write_record(path, rec)
    commit(path, "edit the record")
    assert_fails(path, base, "dsp_version.json")


def test_a_bump_with_a_regenerated_record_passes(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    write(path, "tests/golden/tolerances.json", json.dumps({"distance": 5.0}))
    rec = record(V + 1)
    _edit_table(rec)
    _edit_render_hash(rec)
    write_record(path, rec)
    write(path, "CMakeLists.txt", cmake(V + 1))
    commit(path, "sound change with bump")
    assert_passes(path, base)


def test_the_bump_and_the_golden_change_may_be_separate_commits(
    repo: tuple[Path, str],
) -> None:
    path, base = repo
    set_version(path, V + 1)
    commit(path, "bump")
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    commit(path, "regenerate")
    assert_passes(path, base)


def test_a_bump_without_a_sound_change_passes(repo: tuple[Path, str]) -> None:
    path, base = repo
    set_version(path, V + 1)
    commit(path, "bump to invalidate caches")
    assert_passes(path, base)


# ---------------------------------------------------------------- record and CMakeLists disagree


def test_a_bump_with_an_unregenerated_record_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "CMakeLists.txt", cmake(V + 1))
    commit(path, "bump only")
    assert_fails(path, base, "dsp_version.json", "CMakeLists.txt")


def test_a_record_version_edited_alone_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    write_record(path, record(V + 1))
    commit(path, "record only")
    assert_fails(path, base, "dsp_version.json")


@pytest.mark.parametrize(
    "bad", [str(V + 1), V + 1.5, None, True], ids=["string", "fraction", "null", "bool"]
)
def test_a_record_version_that_is_not_an_integer_fails(
    repo: tuple[Path, str], bad: object
) -> None:
    path, base = repo
    write(path, "CMakeLists.txt", cmake(V + 1))
    write_record(path, record(bad))
    commit(path, "bad record")
    assert_fails(path, base, "dsp_version.json")


def test_a_record_that_is_not_json_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, RECORD, "<<<<<<< HEAD\n{}\n")
    assert_fails(path, base, "dsp_version.json")


def test_a_lower_version_fails_even_with_a_matching_record(
    repo: tuple[Path, str],
) -> None:
    path, base = repo
    set_version(path, V - 1)
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    commit(path, "go back")
    assert_fails(path, base, "CMakeLists.txt")


def test_a_commented_out_bump_is_not_a_bump(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    write(path, "CMakeLists.txt", f"# set(KM_DSP_VERSION {V + 1})\n" + cmake(V))
    commit(path, "commented bump")
    assert_fails(path, base, "render_a.json")


def test_a_missing_version_line_fails(repo: tuple[Path, str]) -> None:
    path, base = repo
    write(path, "CMakeLists.txt", "cmake_minimum_required(VERSION 3.25)\n")
    commit(path, "drop the version")
    assert_fails(path, base, "CMakeLists.txt")


# ---------------------------------------------------------------- the base


def test_main_moving_on_does_not_count_against_the_branch(
    repo: tuple[Path, str],
) -> None:
    path, _ = repo
    write(path, "docs/NOTES.md", "branch work\n")
    commit(path, "branch: docs")
    git(path, "checkout", "-q", "main")
    set_version(path, V + 1)
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    commit(path, "main: sound change")
    git(path, "checkout", "-q", "feature")
    assert_passes(path, "main")


def test_taking_the_number_main_already_used_fails_after_the_merge(
    repo: tuple[Path, str],
) -> None:
    # Two branches both bump V to V + 1; the second one needs V + 2.
    path, _ = repo
    set_version(path, V + 1)
    write(path, "tests/golden/tolerances.json", json.dumps({"distance": 0.6}))
    commit(path, "branch: bump and sound change")
    git(path, "checkout", "-q", "main")
    set_version(path, V + 1)
    write(path, "tests/golden/render_a.json", golden("0000000000000000"))
    commit(path, "main: bump and sound change")
    git(path, "checkout", "-q", "feature")
    git(path, "merge", "-q", "--no-edit", "main")
    assert_fails(path, "main", "tolerances.json")
    set_version(path, V + 2)
    commit(path, "take the next number")
    assert_passes(path, "main")


def test_an_unknown_base_fails_closed(repo: tuple[Path, str]) -> None:
    assert SCRIPT.is_file(), f"{SCRIPT.name} does not exist"
    path, _ = repo
    proc = check(path, "no-such-ref")
    assert proc.returncode != 0, proc.stdout
    assert "no-such-ref" in proc.stdout + proc.stderr
    assert "Traceback" not in proc.stderr, proc.stderr
