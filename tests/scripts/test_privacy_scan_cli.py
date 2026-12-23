"""CLI tests for scripts/privacy_scan.py (P0-PRV-002).

Each violation class is planted in a throwaway git repo that holds a copy of the script, and the
scan is run as a subprocess. The script resolves its repo root and ``data/private`` from its own
location, so the temp repo is fully isolated from the real one. All names and paths are synthetic.
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
from collections.abc import Callable
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "privacy_scan.py"
EM_DASH = chr(0x2014)
# Built at runtime so the committed file holds no drive or home path literal.
FAKE_ROOT = "Q" + ":/Synthetic Library Root/Packs"
FAKE_PACK = "synthetic pack name vol 9"


def _git(repo: Path, *args: str) -> None:
    subprocess.run(["git", *args], cwd=repo, check=True, capture_output=True)


@pytest.fixture
def repo(tmp_path: Path) -> Path:
    (tmp_path / "scripts").mkdir()
    shutil.copy(SCRIPT, tmp_path / "scripts" / "privacy_scan.py")
    private = tmp_path / "data" / "private"
    private.mkdir(parents=True)
    (private / "library_root.txt").write_text(FAKE_ROOT, encoding="utf-8")
    (private / "privacy_denylist.txt").write_text(
        f"# synthetic\n{FAKE_PACK}\n", encoding="utf-8"
    )
    (tmp_path / "README.md").write_text("A clean readme.\n", encoding="utf-8")
    _git(tmp_path, "init", "-q")
    return tmp_path


def scan(
    repo: Path, *args: str, stdin: str | None = None
) -> subprocess.CompletedProcess:
    env = {k: v for k, v in os.environ.items() if k != "KICKLAB_LIBRARY_ROOT"}
    return subprocess.run(
        [
            sys.executable,
            str(repo / "scripts" / "privacy_scan.py"),
            *(args or ("--all",)),
        ],
        check=False,
        cwd=repo,
        input=stdin,
        capture_output=True,
        text=True,
        env=env,
    )


def plant(repo: Path, rel: str, data: bytes | str) -> None:
    path = repo / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data.encode("utf-8") if isinstance(data, str) else data)
    _git(repo, "add", "-f", rel)


VIOLATIONS: dict[str, Callable[[Path], None]] = {
    "library_root": lambda r: plant(r, "docs/a.md", f"see {FAKE_ROOT}/kick.wav\n"),
    "library_root_backslashes": lambda r: plant(
        r, "docs/a.md", "see " + FAKE_ROOT.replace("/", "\\") + "\\x\n"
    ),
    "drive_path": lambda r: plant(r, "docs/a.md", "saved at D:\\Music\\stuff\n"),
    "home_path": lambda r: plant(r, "docs/a.md", "in /" + "home/someone/music\n"),
    "denylisted_name": lambda r: plant(r, "docs/a.md", f"from {FAKE_PACK.title()}\n"),
    "denylisted_name_in_file_name": lambda r: plant(r, f"docs/{FAKE_PACK}.md", "x\n"),
    "denylisted_name_in_binary": lambda r: plant(
        r, "assets/blob.bin", b"\x00\x01" + FAKE_PACK.encode("utf-16-le") + b"\x00"
    ),
    "windows_path_in_json": lambda r: plant(
        r, "plugin/presets/p.json", '{"note": "C:\\\\Users\\\\x\\\\kick"}'
    ),
    "audio_outside_fixtures": lambda r: plant(r, "renders/kick.wav", b"RIFF0000WAVE"),
    "audio_in_docs_flac": lambda r: plant(r, "docs/kick.flac", b"fLaC"),
    "em_dash": lambda r: plant(r, "docs/a.md", f"a {EM_DASH} b\n"),
    "ai_attribution": lambda r: plant(
        r, "docs/a.md", "Co-authored-by: " + "Cla" + "ude <noreply@example.com>\n"
    ),
}


@pytest.mark.parametrize("name", sorted(VIOLATIONS))
def test_each_violation_class_exits_nonzero(repo: Path, name: str) -> None:
    plant(
        repo,
        "scripts/privacy_scan.py",
        (repo / "scripts" / "privacy_scan.py").read_bytes(),
    )
    VIOLATIONS[name](repo)
    proc = scan(repo, "--all")
    assert proc.returncode != 0, proc.stdout + proc.stderr
    assert "FAILED" in proc.stderr


def test_clean_repo_exits_zero(repo: Path) -> None:
    plant(
        repo,
        "scripts/privacy_scan.py",
        (repo / "scripts" / "privacy_scan.py").read_bytes(),
    )
    plant(repo, "README.md", "A clean readme.\n")
    plant(repo, "tests/fixtures/tone.wav", b"RIFF0000WAVE")
    plant(
        repo,
        "docs/a.md",
        "Uses C:\\Program Files\\Common Files\\VST3 and https://x.io/a\n",
    )
    proc = scan(repo, "--all")
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert "passed" in proc.stderr


def test_staged_mode_flags_a_staged_violation(repo: Path) -> None:
    plant(repo, "docs/a.md", f"see {FAKE_ROOT}/kick.wav\n")
    assert scan(repo, "--staged").returncode != 0


def test_files_mode_flags_a_violation(repo: Path) -> None:
    (repo / "x.md").write_text("path D:\\Music\\stuff\n", encoding="utf-8")
    assert scan(repo, "--files", "x.md").returncode != 0


def test_stdin_mode_flags_a_private_name_and_passes_clean_text(repo: Path) -> None:
    assert scan(repo, "--stdin", stdin=f"fix: {FAKE_PACK}\n").returncode != 0
    assert scan(repo, "--stdin", stdin="fix: a clean message\n").returncode == 0


def test_library_root_from_environment_variable_is_enforced(repo: Path) -> None:
    (repo / "data" / "private" / "library_root.txt").unlink()
    plant(repo, "docs/a.md", "see Z" + ":/Env Only Root/x\n")
    env = {**os.environ, "KICKLAB_LIBRARY_ROOT": "Z:\\Env Only Root"}
    proc = subprocess.run(
        [sys.executable, str(repo / "scripts" / "privacy_scan.py"), "--all"],
        check=False,
        cwd=repo,
        capture_output=True,
        text=True,
        env=env,
    )
    assert proc.returncode != 0


def test_findings_do_not_echo_the_private_name(repo: Path) -> None:
    plant(repo, "docs/a.md", f"from {FAKE_PACK}\n")
    proc = scan(repo, "--all")
    assert proc.returncode != 0
    assert FAKE_PACK not in (proc.stdout + proc.stderr).lower()


def test_path_planted_in_a_binary_under_plugin_fails_the_scan(repo: Path) -> None:
    """P0-PRV-003 acceptance: a path string inside a binary blob under plugin/ is detected."""
    target = repo / "plugin" / "Resources" / "blob.bin"
    target.parent.mkdir(parents=True)
    planted = "Q" + ":\\Some Folder\\preset.fxp"
    target.write_bytes(b"\x00\x01" + planted.encode("utf-16-le") + b"\x00\x00")
    _git(repo, "add", "-A")
    result = scan(repo)
    assert result.returncode == 1
    output = result.stdout + result.stderr
    assert "absolute-path-binary" in output
    assert "Some Folder" not in output


def test_scan_passes_without_the_private_folder(repo: Path) -> None:
    """P0-PRV-003 acceptance: the denylist is optional (CI and fresh clones have none)."""
    shutil.rmtree(repo / "data")
    _git(repo, "add", "-A")
    assert scan(repo).returncode == 0


def test_output_never_holds_a_private_path_or_matched_text(repo: Path) -> None:
    plant(repo, f"docs/{FAKE_PACK}.md", "saved at Q" + ":\\Hidden Vol\\x\n")
    plant(repo, "plugin/presets/p.json", '{"n": "Q:\\\\Hidden Vol\\\\kick"}')
    plant(repo, "docs/b.md", f"see {FAKE_ROOT}/kick.wav\n")
    proc = scan(repo, "--all")
    output = (proc.stdout + proc.stderr).lower()
    assert proc.returncode != 0
    assert "<redacted path" in output
    assert "docs/b.md" in output
    for private in (FAKE_PACK, "hidden vol", "synthetic library"):
        assert private not in output


def test_unreadable_private_path_is_redacted_in_the_warning(repo: Path) -> None:
    proc = scan(repo, "--files", f"docs/{FAKE_PACK}.md")
    assert FAKE_PACK not in (proc.stdout + proc.stderr).lower()


def test_all_skips_ignored_folders_but_not_tracked_or_new_files(repo: Path) -> None:
    planted = "saved at D:" + "\\Music\\stuff\n"
    plant(repo, ".gitignore", "build*/\n.toolchains/\nrenders/\ndata/private/\n")
    ignored = ("build/x.md", "build-clang/x.md", ".toolchains/x.md", "renders/x.md")
    for rel in ignored:
        path = repo / rel
        path.parent.mkdir(parents=True)
        path.write_text(planted, encoding="utf-8")
    proc = scan(repo, "--all")
    assert proc.returncode == 0, proc.stdout + proc.stderr

    plant(repo, "docs/tracked.md", planted)
    (repo / "docs" / "untracked.md").write_text(planted, encoding="utf-8")
    proc = scan(repo, "--all")
    assert proc.returncode != 0
    assert "docs/tracked.md" in proc.stderr
    assert "docs/untracked.md" in proc.stderr
    assert not any(rel in proc.stderr for rel in ignored)


def test_all_scans_a_tracked_file_inside_an_ignored_folder(repo: Path) -> None:
    plant(repo, ".gitignore", "build/\n")
    plant(repo, "build/forced.md", "saved at D:" + "\\Music\\stuff\n")
    assert scan(repo, "--all").returncode != 0


def test_redacted_labels_are_salted_per_run(repo: Path) -> None:
    """An unsalted hash of a short private path could be guessed."""
    plant(repo, f"docs/{FAKE_PACK}.md", "x\n")

    def labels() -> set[str]:
        return set(re.findall(r"<redacted path [^>]*>", scan(repo, "--all").stderr))

    first, second = labels(), labels()
    assert len(first) == 1 and len(second) == 1
    assert first != second


# --- pull request text (D-456) ---------------------------------------------------------------------
# The footer the PR tool appends, built at runtime so this file does not hold the attribution line.
FOOTER_LINE = "_Gener" + "ated by [Cla" + "ude Code](https://cla" + "ude.ai/code)_"
FOOTER = f"\n\n---\n{FOOTER_LINE}"
PR_BODY = "fix: a title\n## Summary\n- one change\n\n---\n\nMore text."


def scan_bytes(repo: Path, mode: str, text: str) -> subprocess.CompletedProcess:
    """Like ``scan``, but the text reaches the script byte for byte (no newline translation)."""
    env = {k: v for k, v in os.environ.items() if k != "KICKLAB_LIBRARY_ROOT"}
    return subprocess.run(
        [sys.executable, str(repo / "scripts" / "privacy_scan.py"), mode],
        check=False,
        cwd=repo,
        input=text.encode("utf-8"),
        capture_output=True,
        env=env,
    )


@pytest.mark.parametrize("tail", ["", "\n", " \t\n\n"])
@pytest.mark.parametrize("newline", ["\n", "\r\n"], ids=["lf", "crlf"])
def test_pr_text_mode_ignores_the_footer_at_the_end(
    repo: Path, newline: str, tail: str
) -> None:
    text = (PR_BODY + FOOTER + tail).replace("\n", newline)
    proc = scan_bytes(repo, "--pr-text", text)
    assert proc.returncode == 0, proc.stderr


def test_pr_text_mode_passes_clean_text_without_the_footer(repo: Path) -> None:
    assert scan_bytes(repo, "--pr-text", PR_BODY).returncode == 0


PR_TEXT_FINDINGS = {
    "co_author_trailer": (
        f"{PR_BODY}\n\nCo-authored-by: " + "Cla" + f"ude <noreply@example.com>{FOOTER}",
        "attribution",
    ),
    "robot_line": (
        f"{PR_BODY}\n\n{chr(0x1F916)} Gener" + f"ated with a tool{FOOTER}",
        "attribution",
    ),
    "footer_in_the_middle": (f"{PR_BODY}{FOOTER}\n\nMore text.", "attribution"),
    "footer_twice": (f"{PR_BODY}{FOOTER}{FOOTER}", "attribution"),
    "text_after_it_on_its_line": (f"{PR_BODY}{FOOTER} and more", "attribution"),
    "text_before_it_on_its_line": (
        f"{PR_BODY}\n\n---\nNote: {FOOTER_LINE}",
        "attribution",
    ),
    "another_link": (
        PR_BODY + FOOTER.replace("/code)", "/code/session_1)"),
        "attribution",
    ),
    "no_rule_above_it": (f"{PR_BODY}\n\n{FOOTER_LINE}", "attribution"),
    "no_blank_line_above_it": (f"{PR_BODY}\n---\n{FOOTER_LINE}", "attribution"),
    "em_dash": (f"{PR_BODY} a {EM_DASH} b{FOOTER}", "em-dash"),
    "home_path": (f"{PR_BODY} in /" + f"home/someone/music{FOOTER}", "home-path"),
    "private_name": (f"{PR_BODY} from {FAKE_PACK}{FOOTER}", "private-name"),
}


@pytest.mark.parametrize("name", sorted(PR_TEXT_FINDINGS))
def test_pr_text_mode_keeps_every_other_rule(repo: Path, name: str) -> None:
    text, rule = PR_TEXT_FINDINGS[name]
    proc = scan_bytes(repo, "--pr-text", text)
    assert proc.returncode == 1
    assert f"[{rule}]" in proc.stderr.decode("utf-8")


def test_the_footer_is_still_a_finding_in_every_other_mode(repo: Path) -> None:
    text = PR_BODY + FOOTER + "\n"
    plant(repo, "docs/a.md", text)
    for proc in (
        scan_bytes(repo, "--stdin", text),
        scan(repo, "--all"),
        scan(repo, "--staged"),
        scan(repo, "--files", "docs/a.md"),
    ):
        assert proc.returncode == 1
        assert "[attribution]" in str(proc.stderr)


def test_only_the_pull_request_step_uses_the_pr_text_mode() -> None:
    root = SCRIPT.parents[1]
    steps = (root / ".github/workflows/privacy.yml").read_text("utf-8").split("- name:")
    using = [s for s in steps if "--pr-text" in s]
    assert [s.splitlines()[0].strip() for s in using] == [
        "Scan pull request title and body"
    ]
    assert "--stdin" not in using[0]
    commits = [s for s in steps if s.startswith(" Scan commit messages")]
    assert len(commits) == 1 and "privacy_scan.py --stdin" in commits[0]
    for other in (root / ".github/workflows").glob("*.yml"):
        if other.name != "privacy.yml":
            assert "--pr-text" not in other.read_text("utf-8"), other.name
