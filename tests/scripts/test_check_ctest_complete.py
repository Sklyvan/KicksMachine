"""scripts/check_ctest_complete.py: a ctest run that left a test out fails (D-611).

The real cases run ctest on a small hand-written test tree, so the texts are those of the ctest in use.
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_ctest_complete.py"
CTEST = shutil.which("ctest") or shutil.which(
    "ctest", path=str(Path(sys.executable).parent)
)

NAMES = [
    "plain",
    'a, [b] "q" <x> & (c)',
    "ends in a word (Disabled) not",
    "twice",
    "twice",
]


def check(listing: Path, *results: Path) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--test-list", str(listing), "--results"]
        + [str(p) for p in results],
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )


def listing(tmp_path: Path, names: list[str], total: int | None = None) -> Path:
    lines = [f"  Test {f'#{i}':>5}: {n}" for i, n in enumerate(names, 1)]
    path = tmp_path / "list.txt"
    count = len(names) if total is None else total
    path.write_text(
        "\n".join(["Test project x", *lines, "", f"Total Tests: {count}", ""]), "utf-8"
    )
    return path


def junit(tmp_path: Path, cases: list[tuple[str, str, str]]) -> Path:
    from xml.sax.saxutils import quoteattr

    body = "".join(
        f"<testcase name={quoteattr(n)} status={quoteattr(s)}>"
        + (f"<skipped message={quoteattr(m)}/>" if m else "")
        + "</testcase>"
        for n, s, m in cases
    )
    path = tmp_path / "r.xml"
    path.write_text(f"<testsuite>{body}</testsuite>", "utf-8")
    return path


def test_a_complete_run_passes(tmp_path: Path) -> None:
    done = junit(tmp_path, [(n, "run", "") for n in reversed(NAMES)])
    proc = check(listing(tmp_path, NAMES), tmp_path / "none.xml", done)
    assert proc.returncode == 0, proc.stdout
    assert "tests listed: 5, in the results: 5" in proc.stdout


@pytest.mark.parametrize("missing", range(len(NAMES)))
def test_a_missing_test_fails_also_when_its_name_is_there_once(
    tmp_path: Path, missing: int
) -> None:
    left = [n for i, n in enumerate(NAMES) if i != missing]
    proc = check(
        listing(tmp_path, NAMES), junit(tmp_path, [(n, "run", "") for n in left])
    )
    assert proc.returncode == 1
    assert f"not in the results: {NAMES[missing]}" in proc.stdout


def test_the_same_number_with_another_test_fails(tmp_path: Path) -> None:
    ran = [(n, "run", "") for n in [*NAMES[1:], "stranger"]]
    proc = check(listing(tmp_path, NAMES), junit(tmp_path, ran))
    assert proc.returncode == 1
    assert "not in the list: stranger" in proc.stdout


@pytest.mark.parametrize(
    ("status", "message", "code"),
    [
        ("run", "", 0),
        ("fail", "", 0),  # ctest itself fails then
        ("notrun", "SKIP_RETURN_CODE=4", 0),
        ("notrun", "SKIP_REGULAR_EXPRESSION_MATCHED", 0),
        ("notrun", "Unable to find executable", 1),
        ("notrun", "Fixture dependency failed", 1),
        ("notrun", "", 1),
        ("disabled", "", 1),
    ],
)
def test_a_test_that_never_started_did_not_run(
    tmp_path: Path, status: str, message: str, code: int
) -> None:
    proc = check(listing(tmp_path, ["t"]), junit(tmp_path, [("t", status, message)]))
    assert proc.returncode == code, proc.stdout


def test_unreadable_input_is_an_error(tmp_path: Path) -> None:
    good = junit(tmp_path, [("t", "run", "")])
    assert check(listing(tmp_path, ["t"]), tmp_path / "none.xml").returncode == 2
    assert check(tmp_path / "none.txt", good).returncode == 2
    assert check(listing(tmp_path, []), good).returncode == 2
    assert check(listing(tmp_path, ["t"], total=2), good).returncode == 2
    good.write_text("<testsuite>", "utf-8")
    assert check(listing(tmp_path, ["t"]), good).returncode == 2


@pytest.mark.skipif(CTEST is None, reason="ctest is not installed")
@pytest.mark.parametrize("plant", ["", "gone", "disabled", "fixture", "filtered"])
def test_with_ctest_itself(tmp_path: Path, plant: str) -> None:
    assert CTEST is not None
    py = Path(sys.executable).as_posix()

    def add(name: str, code: int, exe: str = py) -> str:
        return f'add_test([==[{name}]==] "{exe}" "-c" "raise SystemExit({code})")\n'

    text = "".join(add(n, 0) for n in NAMES[:3]) + add("skips", 4)
    text += "set_tests_properties(skips PROPERTIES SKIP_RETURN_CODE 4)\n"
    if plant == "gone":
        text += add("extra", 0, (tmp_path / "no-such-program").as_posix())
    elif plant == "disabled":
        text += (
            add("extra", 0) + "set_tests_properties(extra PROPERTIES DISABLED TRUE)\n"
        )
    elif plant == "fixture":
        text += (
            add("setup", 1)
            + "set_tests_properties(setup PROPERTIES FIXTURES_SETUP f)\n"
        )
        text += add("extra", 0)
        text += "set_tests_properties(extra PROPERTIES FIXTURES_REQUIRED f)\n"
    (tmp_path / "CTestTestfile.cmake").write_text(text, "utf-8")

    def ctest(*args: str) -> str:
        return subprocess.run(
            [CTEST, "--test-dir", str(tmp_path), *args],
            check=False,
            capture_output=True,
            text=True,
            encoding="utf-8",
        ).stdout

    out = tmp_path / "junit.xml"
    ctest(
        "-j",
        "4",
        "--output-junit",
        str(out),
        *(["-E", "skips"] if plant == "filtered" else []),
    )
    names = tmp_path / "names.txt"
    names.write_text(ctest("-N"), "utf-8")
    proc = check(names, out)
    assert proc.returncode == (1 if plant else 0), proc.stdout + proc.stderr
    if plant:
        assert ("skips" if plant == "filtered" else "extra") in proc.stdout
