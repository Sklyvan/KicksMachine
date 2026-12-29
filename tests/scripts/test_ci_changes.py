"""D-390: which changes skip the C++ jobs, and that the workflows fail safe around it."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

import pytest
import yaml

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))

import ci_changes


@pytest.mark.parametrize(
    "paths",
    [
        ["docs/DECISIONS.md"],
        ["docs/contracts/P1-DSP-001.md", "feature_list.json"],
        [
            "README.md",
            "CLAUDE.md",
            ".claude/agents/evaluator.md",
            "tests/golden/README.md",
        ],
        ["data/targets/style.json"],
        [
            "tools/kicklab/scan.py",
            "tools/kicklab/README.md",
            "tools/requirements.txt",
        ],
        ["tests/scripts/test_layout.py"],
    ],
)
def test_docs_and_python_only_changes_skip_cpp(paths):
    assert ci_changes.needs_cpp(paths) is False


@pytest.mark.parametrize(
    "path",
    [
        "plugin/Source/dsp/Oscillator.cpp",
        "plugin/Source/dsp/Oscillator.h",
        "plugin/presets/zaag_01.json",
        "tests/fixtures/retired/zaag_01.json",
        "render_cli/main.cpp",
        "tests/unit/test_adaa2.cpp",
        "tests/golden/param_schema_v2.json",
        "tests/fixtures/presets/x.json",
        "bench/instructions_baseline.json",
        "CMakeLists.txt",
        "tests/CMakeLists.txt",
        "cmake/Dependencies.cmake",
        "tools/requirements-build.txt",
        "tools/config/preset.schema.json",
        "tests/scripts/test_preset_agreement.py",
        "tests/scripts/preset_oracle.py",
        "tests/scripts/conftest.py",
        "tools/kicklab/native/CMakeLists.txt",
        "tools/kicklab/native/module.cpp",
        "tools/kicklab/native/helper.py",
        ".github/workflows/ci.yml",
        ".github/workflows/notes.md",
        "scripts/ci_changes.py",
        "packaging/installer.iss",
        ".clang-format",
        "something/new.bin",
    ],
)
def test_anything_else_runs_cpp_even_next_to_docs(path):
    assert ci_changes.needs_cpp(["docs/PROGRESS.md", path]) is True


@pytest.mark.parametrize(
    "path",
    [
        "scripts/validate_presets.py",
        "scripts/privacy_scan.py",
        "tools/config/preset.schema.json",
        "tools/config/style_keywords.yaml",
        "tools/config/README.md",
    ],
)
def test_a_change_to_scripts_or_tool_config_alone_runs_cpp(path):
    assert ci_changes.needs_cpp([path]) is True


def test_every_script_or_tool_file_that_ctest_names_runs_cpp():
    """tests/CMakeLists.txt is the source of truth for what ctest reads."""
    cmake = (REPO / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
    for path in re.findall(
        r"\$\{PROJECT_SOURCE_DIR\}/((?:scripts|tools)/[^\"\s)]+)", cmake
    ):
        assert ci_changes.needs_cpp([path]) is True, path


def test_empty_diff_runs_everything():
    assert ci_changes.needs_cpp([]) is True
    assert ci_changes.needs_python([]) is True


def test_python_selection():
    assert ci_changes.needs_python(["docs/PROGRESS.md", "feature_list.json"]) is False
    for path in [
        "tools/kicklab/scan.py",
        "plugin/Source/dsp/a.h",
        ".github/workflows/ci.yml",
    ]:
        assert ci_changes.needs_python([path]) is True, path


def _git(repo: Path, *args: str) -> str:
    cmd = [
        "git",
        "-C",
        str(repo),
        "-c",
        "user.name=t",
        "-c",
        "user.email=t@example.invalid",
    ]
    cmd += ["-c", "commit.gpgsign=false", "-c", "core.hooksPath=none", *args]
    return subprocess.run(
        cmd, check=True, capture_output=True, text=True
    ).stdout.strip()


def _commit(repo: Path, name: str, text: str = "x\n") -> str:
    target = repo / name
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(text, encoding="utf-8")
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", name)
    return _git(repo, "rev-parse", "HEAD")


@pytest.fixture
def repo(tmp_path: Path) -> Path:
    # the project uses SHA-256 object names (D-008)
    _git(tmp_path, "init", "-q", "--object-format=sha256")
    _commit(tmp_path, "plugin/Source/a.cpp", "int a;\n" * 20)
    return tmp_path


def test_pull_request_diff_is_read_from_git(repo):
    base = _git(repo, "rev-parse", "HEAD")
    assert len(base) == 64
    _commit(repo, "docs/x.md")
    assert ci_changes.decide("pull_request", base, str(repo)) == {
        "cpp": False,
        "python": False,
    }


def test_moving_a_source_into_docs_runs_cpp(repo):
    base = _git(repo, "rev-parse", "HEAD")
    (repo / "docs").mkdir()
    _git(repo, "mv", "plugin/Source/a.cpp", "docs/a.md")
    _git(repo, "commit", "-qm", "move")
    assert ci_changes.decide("pull_request", base, str(repo))["cpp"] is True


@pytest.mark.parametrize(
    "event", ["push", "schedule", "workflow_dispatch", "merge_group"]
)
def test_only_pull_requests_can_skip(repo, event):
    base = _git(repo, "rev-parse", "HEAD")
    _commit(repo, "docs/x.md")
    assert ci_changes.decide(event, base, str(repo)) == {"cpp": True, "python": True}


@pytest.mark.parametrize("base", ["", "0" * 64])
def test_unusable_base_runs_everything(repo, base):
    assert ci_changes.decide("pull_request", base, str(repo)) == {
        "cpp": True,
        "python": True,
    }


def test_output_format(repo, capsys):
    base = _git(repo, "rev-parse", "HEAD")
    _commit(repo, "docs/x.md")
    assert (
        ci_changes.main(
            ["--event", "pull_request", "--base", base, "--repo", str(repo)]
        )
        == 0
    )
    assert capsys.readouterr().out.splitlines() == ["cpp=false", "python=false"]


def test_macos_builds_everywhere_but_on_pull_requests():
    """D-405: Windows gates pull requests; macOS runs on main, nightly and by hand."""
    text = (REPO / ".github" / "workflows" / "ci.yml").read_text(encoding="utf-8")
    workflow = yaml.safe_load(text)
    # yaml reads the key "on" as the boolean True
    triggers = workflow[True]
    assert "schedule" in triggers and "push" in triggers
    build = workflow["jobs"]["build"]
    matrix = build["strategy"]["matrix"]["key"]
    assert "github.event_name == 'pull_request' && '[\"windows\"]'" in matrix
    assert """'["windows","macos"]'""" in matrix
    assert "event_name" not in build["if"]
    gate = workflow["jobs"]["ci-result"]
    assert "build" in gate["needs"] and gate["if"] == "always()"
