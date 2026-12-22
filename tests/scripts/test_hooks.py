"""P1-HAR-001: the policy hook protects tests/golden/ (contract docs/contracts/P1-HAR-001.md, D-286).

"tests/golden/** edits are blocked by the pre-tool hook (test_hooks.py)". test_policy_hook.py keeps the
older cases; this file adds the golden ones, in two halves:

* the edit tools (Edit, Write, MultiEdit, NotebookEdit) on an existing golden file: exit 2 for every agent
  type except exactly "evaluator" (the path forms an agent could use to get around the check included);
  a new golden file stays allowed (D-009). This half passes on main today except for tolerances.json,
  which does not exist until the implementer creates it, and it documents the rule.
* the shell (Bash and PowerShell): a write verb or a redirection that targets a path containing
  tests/golden is blocked unless the agent is the evaluator. Needed change in .claude/hooks/policy.py
  (pre_bash), a rule file, so the orchestrator makes it, not the test-engineer. Reads and test runs
  stay allowed. Today every shell write exits 0: these cases fail for that reason.

The hook is run exactly as test_policy_hook.py runs it: a subprocess, the payload on stdin, the exit
code is the verdict. No file is written by any case: the hook only decides.
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
from collections.abc import Callable, Iterable
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import TypeVar

import pytest

REPO = Path(__file__).resolve().parents[2]
HOOK = REPO / ".claude" / "hooks" / "policy.py"
GOLDEN = REPO / "tests" / "golden"
# The same fake root as test_policy_hook.py, built from pieces (the privacy scan would flag it).
FAKE_ROOT = "Q:\\Fake " + "Lib & Co"
ON_WINDOWS = os.name == "nt"

NOT_EVALUATOR = [
    None,
    "orchestrator",
    "test-engineer",
    "dsp-engineer",
    "Evaluator",
    "evaluator-helper",
    "evaluator ",
    "EVALUATOR",
]


def run(mode: str, payload: dict, agent: str | None) -> int:
    env = dict(os.environ, CLAUDE_PROJECT_DIR=str(REPO), KICKLAB_LIBRARY_ROOT=FAKE_ROOT)
    if agent is not None:
        payload = dict(payload, agent_type=agent)
    proc = subprocess.run(
        [sys.executable, str(HOOK), mode],
        input=json.dumps(payload),
        capture_output=True,
        text=True,
        env=env,
        check=False,
    )
    return proc.returncode


T = TypeVar("T")


def par(fn: Callable[[T], int], items: Iterable[T]) -> list[int]:
    """Runs the hook for several inputs at once (each call is a short subprocess)."""
    with ThreadPoolExecutor(max_workers=8) as pool:
        return list(pool.map(fn, items))


def edit_payload(tool: str, path: str) -> dict:
    if tool == "Write":
        return {"tool_name": tool, "tool_input": {"file_path": path, "content": "x"}}
    if tool == "Edit":
        return {
            "tool_name": tool,
            "tool_input": {"file_path": path, "old_string": "a", "new_string": "b"},
        }
    if tool == "MultiEdit":
        return {
            "tool_name": tool,
            "tool_input": {
                "file_path": path,
                "edits": [{"old_string": "a", "new_string": "b"}],
            },
        }
    assert tool == "NotebookEdit"
    return {"tool_name": tool, "tool_input": {"notebook_path": path, "new_source": "x"}}


def edit(tool: str, path: str, agent: str | None = None) -> int:
    return run("pre-edit", edit_payload(tool, path), agent)


# ---------------------------------------------------------------------------------- the edit tools


@pytest.mark.parametrize(
    "name",
    [
        "tolerances.json",
        "reference_renderer_default.json",
        "layer_graph_default_voice.json",
        "README.md",
    ],
)
@pytest.mark.parametrize("tool", ["Edit", "Write", "MultiEdit", "NotebookEdit"])
def test_edit_tools_on_an_existing_golden_file(tool: str, name: str) -> None:
    path = GOLDEN / name
    assert path.is_file(), (
        f"tests/golden/{name} must exist (the protection only covers existing files, D-009)"
    )
    agents = [*NOT_EVALUATOR, "evaluator"]
    codes = par(lambda a: edit(tool, str(path), a), agents)
    for agent, code in zip(agents, codes, strict=True):
        want = 0 if agent == "evaluator" else 2
        assert code == want, (
            f"{tool} on {name} as {agent!r}: exit {code}, wanted {want}"
        )


def test_a_new_golden_file_is_allowed_for_any_agent() -> None:
    new = GOLDEN / "a_brand_new_golden_file_nobody_wrote.json"
    assert not new.exists()
    agents = [*NOT_EVALUATOR, "evaluator"]
    combos = [
        (t, a) for a in agents for t in ("Write", "Edit", "MultiEdit", "NotebookEdit")
    ]
    codes = par(lambda c: edit(c[0], str(new), c[1]), combos)
    for (tool, agent), code in zip(combos, codes, strict=True):
        assert code == 0, f"{tool} creating a new golden file as {agent!r}: exit {code}"


def test_other_folders_and_look_alike_names_are_not_protected() -> None:
    siblings = [
        REPO / "tests" / "fixtures" / "README.md",
        REPO / "tests" / "scripts" / "test_hooks.py",
        REPO / "tests" / "golden_notes" / "x.json",  # does not exist, prefix look-alike
        REPO / "docs" / "tests" / "golden" / "x.json",  # not the tests/ folder
        REPO / "tests" / "goldenx.json",
    ]
    combos = [(p, a) for p in siblings for a in (None, "test-engineer", "dsp-engineer")]
    codes = par(lambda c: edit("Edit", str(c[0]), c[1]), combos)
    for (p, agent), code in zip(combos, codes, strict=True):
        assert code == 0, f"{p.relative_to(REPO)} as {agent!r} must not be blocked"


def forms(name: str) -> dict[str, str]:
    """Ways to spell the same golden file as an absolute path (the repo part stays as it is)."""
    sep = os.sep
    out = {
        "absolute": str(GOLDEN / name),
        "dot segment": f"{REPO}{sep}tests{sep}.{sep}golden{sep}{name}",
        "dot dot back in": f"{REPO}{sep}tests{sep}..{sep}tests{sep}golden{sep}{name}",
        "dot dot inside": f"{REPO}{sep}tests{sep}golden{sep}..{sep}golden{sep}{name}",
        "doubled separator": f"{REPO}{sep}tests{sep}{sep}golden{sep}{name}",
        "forward slashes": str(GOLDEN / name).replace(os.sep, "/"),
    }
    if ON_WINDOWS:
        out["backslashes"] = str(GOLDEN / name).replace("/", "\\")
    return out


@pytest.mark.parametrize("name", ["tolerances.json", "reference_renderer_default.json"])
def test_path_spellings_of_a_golden_file_are_all_protected(name: str) -> None:
    assert (GOLDEN / name).is_file()
    for label, path in forms(name).items():
        engineer, anyone, evaluator = par(
            lambda a, p=path: edit("Write", p, a), ("test-engineer", None, "evaluator")
        )
        assert engineer == 2, f"{label}: {path}"
        assert anyone == 2, f"{label}: {path}"
        assert evaluator == 0, f"{label}: {path}"


def test_upper_case_spelling_is_protected_on_case_insensitive_systems() -> None:
    upper = f"{REPO}{os.sep}TESTS{os.sep}GOLDEN{os.sep}REFERENCE_RENDERER_DEFAULT.JSON"
    want = (
        2 if ON_WINDOWS else 0
    )  # on a case sensitive file system that is another (missing) file
    assert edit("Write", upper, "test-engineer") == want
    assert edit("Write", upper, "evaluator") == 0


def test_a_relative_path_is_resolved_against_the_project() -> None:
    # The hook runs with the repo as its working directory in a session; a relative path must not slip by.
    payload = edit_payload("Write", "tests/golden/reference_renderer_default.json")
    env = dict(os.environ, CLAUDE_PROJECT_DIR=str(REPO), KICKLAB_LIBRARY_ROOT=FAKE_ROOT)
    proc = subprocess.run(
        [sys.executable, str(HOOK), "pre-edit"],
        input=json.dumps(dict(payload, agent_type="test-engineer")),
        capture_output=True,
        text=True,
        env=env,
        cwd=REPO,
        check=False,
    )
    assert proc.returncode == 2, proc.stderr


# --------------------------------------------------------------------------------- the shell rule


def shell(cmd: str, agent: str | None = None, tool: str = "Bash") -> int:
    return run("pre-bash", {"tool_name": tool, "tool_input": {"command": cmd}}, agent)


BLOCKED = [
    # PowerShell writers
    "Set-Content tests\\golden\\reference_renderer_default.json -Value x",
    "Set-Content -Path tests/golden/x.json -Value x",
    "Add-Content tests/golden/x.json 'x'",
    "Out-File -FilePath tests\\golden\\x.json",
    "'x' | Out-File tests/golden/x.json",
    "Remove-Item tests\\golden\\x.json",
    "Remove-Item -Recurse -Force tests/golden",
    "Move-Item x.json tests\\golden\\x.json",
    "Copy-Item x.json tests\\golden\\x.json",
    "New-Item tests/golden/x.json -ItemType File",
    "Clear-Content tests/golden/x.json",
    "Rename-Item tests/golden/x.json y.json",
    # redirections
    "echo x > tests/golden/x.json",
    "echo x >> tests/golden/x.json",
    "echo x>tests/golden/x.json",
    "echo x > ./tests/golden/x.json",
    "echo x 1> tests/golden/x.json",
    "cat a.json > tests\\golden\\x.json",
    "ctest --test-dir build -L golden > tests/golden/run.log 2>&1",
    "cat a.json | tee tests/golden/x.json",
    "cat a.json | tee -a tests/golden/x.json",
    # coreutils and friends
    "sed -i s/a/b/ tests/golden/x.json",
    "sed -i'' 's/a/b/' tests/golden/x.json",
    "mv x.json tests/golden/x.json",
    "mv tests/golden/x.json /tmp/y.json",
    "cp x tests\\golden\\y",
    "cp x tests/golden/y",
    "rm tests/golden/x.json",
    "rm -f tests/golden/x.json",
    "rm -rf tests/golden",
    "rmdir tests/golden",
    "touch tests/golden/x.json",
    "truncate -s 0 tests/golden/x.json",
    "install -m 644 x tests/golden/x.json",
    # git
    "git checkout -- tests/golden",
    "git checkout HEAD~1 -- tests/golden/reference_renderer_default.json",
    "git restore tests/golden",
    "git restore --source=HEAD~1 tests/golden/x.json",
    "git rm tests/golden/x.json",
    "git mv tests/golden/x.json tests/golden/y.json",
    # compound commands and other places the path can sit
    "cd tests/golden && rm x.json",
    "ctest --test-dir build -L golden 2>&1 && rm tests/golden/x.json",
    "echo ok; Set-Content tests\\golden\\x.json x",
    "cp tests/golden/a.json x",  # an accepted false positive: a read through a write verb is blocked too
    # break-it pass (D-330): tools that write to an output path, aliases and git global options
    "curl -o tests/golden/x.json https://example.invalid/x",
    "wget -O tests/golden/x.json https://example.invalid/x",
    "Invoke-WebRequest https://example.invalid/x -OutFile tests/golden/x.json",
    "tar -xf a.tar -C tests/golden",
    "unzip -o a.zip -d tests/golden",
    "Expand-Archive a.zip -DestinationPath tests/golden",
    "cmake -E remove tests/golden/x.json",
    "sc tests/golden/x.json x",
    "ni tests/golden/new.json",
    "ri tests/golden/x.json",
    "git -C . checkout -- tests/golden",
]

ALLOWED = [
    "cat tests/golden/reference_renderer_default.json",
    "Get-Content tests\\golden\\reference_renderer_default.json",
    "ls tests/golden",
    "Get-ChildItem tests\\golden",
    "grep -r hash tests/golden",
    "Select-String hash tests\\golden\\*.json",
    "git diff -- tests/golden",
    "git status --short tests/golden",
    "git log --oneline -- tests/golden",
    "git show HEAD:tests/golden/tolerances.json",
    "ctest --test-dir build -L golden",
    "ctest --test-dir build -L golden 2>&1",
    "ctest --test-dir build -L golden --output-on-failure 2>&1 | tail -20",
    "build/tests/km_tests.exe [golden] 2>&1",
    "python -m pytest tests/scripts/test_hooks.py -q",
    "cp x tests/other/y",
    "cp x tests/fixtures/y",
    "rm tests/fixtures/x.json",
    "echo hi > build/log.txt",
    "ctest --test-dir build -L golden > build/golden.log 2>&1",
    "git diff -- tests/golden > build/golden.diff",
    "mv a.json b.json",
    "sed -i s/a/b/ docs/x.md",
    "Set-Content docs/x.md x",
    "git checkout -- tests/fixtures",
    "git restore docs",
    "git -C . diff -- tests/golden",
    "git -C . log --oneline -- tests/golden",
]


@pytest.mark.parametrize("cmd", BLOCKED)
def test_a_shell_write_into_tests_golden_is_blocked_unless_evaluator(cmd: str) -> None:
    none, engineer, evaluator = par(
        lambda a: shell(cmd, a), (None, "test-engineer", "evaluator")
    )
    assert none == 2, f"no agent type: {cmd}"
    assert engineer == 2, f"test-engineer: {cmd}"
    assert evaluator == 0, f"evaluator: {cmd}"


@pytest.mark.parametrize("cmd", ALLOWED)
def test_reads_and_test_runs_stay_allowed(cmd: str) -> None:
    agents = (None, "orchestrator", "test-engineer", "evaluator")
    for agent, code in zip(agents, par(lambda a: shell(cmd, a), agents), strict=True):
        assert code == 0, f"{agent!r}: {cmd}"


def test_the_rule_applies_to_every_agent_type_but_the_exact_evaluator() -> None:
    cmd = "Set-Content tests/golden/x.json x"
    agents = [*NOT_EVALUATOR, "evaluator"]
    for agent, code in zip(agents, par(lambda a: shell(cmd, a), agents), strict=True):
        want = 0 if agent == "evaluator" else 2
        assert code == want, f"{agent!r}: exit {code}, wanted {want}"


def test_the_powershell_tool_is_covered_like_bash() -> None:
    for cmd in (
        "Set-Content tests\\golden\\x.json x",
        "Remove-Item tests/golden/x.json",
        "echo x > tests/golden/x.json",
    ):
        assert shell(cmd, "test-engineer", tool="PowerShell") == 2, cmd
        assert shell(cmd, "evaluator", tool="PowerShell") == 0, cmd
    assert (
        shell(
            "Get-Content tests\\golden\\tolerances.json",
            "test-engineer",
            tool="PowerShell",
        )
        == 0
    )


def test_case_and_backslash_spellings_are_caught_on_windows() -> None:
    """NTFS ignores case, so TESTS\\GOLDEN is the golden folder there. Elsewhere upper case names another
    folder and nothing is asserted about it; the evaluator is allowed everywhere."""
    for cmd in (
        "Copy-Item x TESTS\\GOLDEN\\y",
        "rm Tests/Golden/x.json",
        "echo x > TESTS/GOLDEN/x.json",
        "Set-Content .\\tests\\golden\\x.json x",
    ):
        if ON_WINDOWS:
            assert shell(cmd, "test-engineer") == 2, cmd
        assert shell(cmd, "evaluator") == 0, cmd


def test_the_older_shell_rules_still_hold() -> None:
    # Not weakened by the golden rule: a force push and a test skip stay blocked, even for the evaluator.
    assert shell("git push --force origin feat/x", "evaluator") == 2
    assert shell("ctest --test-dir build -E golden", "evaluator") == 2
    assert shell("git status", "evaluator") == 0
