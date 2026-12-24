"""P5-PAR-005 row 2: scripts/check_frozen_files.py on planted changes in a throwaway git repository, and on
planted test lists."""

from __future__ import annotations

import importlib.util
import re
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_frozen_files.py"
_spec = importlib.util.spec_from_file_location("check_frozen_files", SCRIPT)
assert _spec and _spec.loader
frozen = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(frozen)

GOLDEN = "tests/golden"
FROZEN = [
    f"{GOLDEN}/param_schema_v1.json",
    f"{GOLDEN}/param_schema_v1_attrs.json",
    f"{GOLDEN}/param_schema_v2.json",
    f"{GOLDEN}/host_params_v2.json",
    f"{GOLDEN}/state/state_v1_minimal.bin",
    f"{GOLDEN}/state/state_v1_minimal.expected.json",
    f"{GOLDEN}/state/deeper/one.json",
]
OTHER = [f"{GOLDEN}/render.json", f"{GOLDEN}/README.md", "docs/state/a.json"]


def git(repo: Path, *args: str) -> str:
    identity = ("-c", "user.name=t", "-c", "user.email=t@example.com")
    return subprocess.run(
        ["git", *identity, "-c", "core.autocrlf=false", *args],
        cwd=repo,
        check=True,
        capture_output=True,
        text=True,
    ).stdout


def write(repo: Path, rel: str, data: bytes) -> None:
    (repo / rel).parent.mkdir(parents=True, exist_ok=True)
    (repo / rel).write_bytes(data)


def commit(repo: Path) -> None:
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "--allow-empty", "-m", "c")


@pytest.fixture
def repo(tmp_path: Path) -> Path:
    path = tmp_path / "repo"
    path.mkdir()
    git(path, "init", "-q", "--object-format=sha256", "-b", "main")
    for rel in FROZEN + OTHER:
        write(path, rel, b'{"a": 1}\n' if rel.endswith("json") else b"\0\r\n\xff")
    commit(path)
    git(path, "checkout", "-q", "-b", "work")
    return path


def run(*args: str | Path) -> tuple[int, str]:
    proc = subprocess.run(
        [sys.executable, "-I", "-S", str(SCRIPT), *map(str, args)],
        check=False,
        capture_output=True,
        text=True,
    )
    return proc.returncode, proc.stdout


def check(repo: Path, base: str = "main") -> tuple[int, str]:
    return run("--repo", repo, "--base", base)


@pytest.mark.parametrize("how", ["value", "format", "remove", "rename", "link"])
@pytest.mark.parametrize(
    ("rel", "committed"), [*((rel, True) for rel in FROZEN), (FROZEN[2], False)]
)
def test_a_frozen_file_that_moves_fails(
    repo: Path, rel: str, how: str, committed: bool
) -> None:
    path = repo / rel
    if how == "value":
        path.write_bytes(path.read_bytes().replace(b"1", b"2") + b"x")
    elif how == "format":  # the same JSON, other bytes
        path.write_bytes(path.read_bytes() + b"\n")
    elif how == "remove":
        path.unlink()
    elif how == "rename":
        path.rename(path.with_name("param_schema_v9.json"))
    else:
        path.rename(repo / "elsewhere")
        try:
            path.symlink_to(repo / "elsewhere")
        except OSError:
            pytest.skip("no symbolic links here")
    if committed:
        commit(repo)
    code, out = check(repo)
    assert code == 1
    assert rel in out
    assert out.count("a frozen file") == 1


def test_a_folder_behind_a_link_fails(repo: Path) -> None:
    folder = repo / GOLDEN / "state"
    folder.rename(repo / "elsewhere")
    try:
        folder.symlink_to(repo / "elsewhere", target_is_directory=True)
    except OSError:
        pytest.skip("no symbolic links here")
    commit(repo)
    code, out = check(repo)
    assert code == 1
    assert out.count("a frozen file") == 3


def test_additions_and_other_files_pass(repo: Path) -> None:
    for rel in ("param_schema_v3.json", "host_params_v3.json", "state/v3.json"):
        write(repo, f"{GOLDEN}/{rel}", b"{}")
    for rel in OTHER:
        write(repo, rel, b"changed")
    commit(repo)
    assert check(repo)[0] == 0


def test_the_first_frozen_files_pass(tmp_path: Path) -> None:
    git(tmp_path, "init", "-q", "-b", "main")
    commit(tmp_path)
    write(tmp_path, FROZEN[0], b"{}")
    assert check(tmp_path)[0] == 0


def test_what_the_base_got_later_does_not_count(repo: Path) -> None:
    git(repo, "checkout", "-q", "main")
    write(repo, f"{GOLDEN}/state/new.json", b"{}")
    commit(repo)
    git(repo, "checkout", "-q", "work")
    assert check(repo)[0] == 0


def test_an_unknown_base_is_not_a_pass(repo: Path) -> None:
    assert check(repo, "no-such-revision")[0] == 2


def listing(names: list[str]) -> str:
    rows = [f"  Test {f'#{i}':>5}: {name}" for i, name in enumerate(names, 1)]
    return "\n".join(["Test project /x/build", *rows, "", f"Total Tests: {len(rows)}"])


def check_list(tmp_path: Path, text: str) -> tuple[int, str]:
    (tmp_path / "tests.txt").write_text(text, encoding="utf-8")
    return run("--test-list", tmp_path / "tests.txt")


def test_the_whole_list_passes(tmp_path: Path) -> None:
    names = ["something else", *frozen.FREEZE_TESTS]
    assert check_list(tmp_path, listing(names))[0] == 0


@pytest.mark.parametrize("name", frozen.FREEZE_TESTS)
@pytest.mark.parametrize("instead", ["", "{} (Disabled)", "threads: {}", "{} 2"])
def test_a_missing_or_disabled_freeze_test_fails(
    tmp_path: Path, name: str, instead: str
) -> None:
    names = [instead.format(n) if n == name else n for n in frozen.FREEZE_TESTS]
    code, out = check_list(tmp_path, listing([n for n in names if n]))
    assert code == 1
    assert repr(name) in out
    assert out.count("not among") == 1


@pytest.mark.parametrize("text", ["", "Total Tests: 0\n", "ctest: not found\n"])
def test_a_list_without_tests_is_not_a_pass(tmp_path: Path, text: str) -> None:
    assert check_list(tmp_path, text)[0] == 2


def test_the_freeze_tests_are_the_ones_in_the_sources() -> None:
    sources = "".join(
        p.read_text(encoding="utf-8") for p in (REPO / "tests/unit").glob("*.cpp")
    )
    cases = set(re.findall(r'^TEST_CASE\("([^"]*)"', sources, re.MULTILINE))
    assert set(frozen.FREEZE_TESTS) - cases == {"plugin_probe"}


def test_the_real_frozen_files_are_covered() -> None:
    names = [
        p.relative_to(REPO).as_posix()
        for p in (REPO / GOLDEN).rglob("*")
        if "schema" in p.name or "host_params" in p.name or p.parent.name == "state"
    ]
    assert len(names) >= 3
    assert all(frozen.FROZEN.fullmatch(n) for n in names)
