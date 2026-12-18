"""Tests for scripts/check_emdash.py with planted cases.

The forbidden strings are assembled from fragments so this file does not itself contain them.
"""

from __future__ import annotations

import importlib.util
import io
import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "check_emdash.py"
spec = importlib.util.spec_from_file_location("check_emdash", SCRIPT)
assert spec and spec.loader
ce = importlib.util.module_from_spec(spec)
sys.modules["check_emdash"] = ce
spec.loader.exec_module(ce)

DASH = chr(0x2014)
_KEY = "Co-Auth" + "ored-By"
_WHO = "Cla" + "ude"
TRAILER = _KEY + ": " + _WHO + " <noreply@example.com>"
GENERATED = "Gener" + "ated wi" + "th " + _WHO + " Code"


def test_clean_file_exits_zero(tmp_path: Path) -> None:
    f = tmp_path / "clean.md"
    f.write_text("Plain text, commas: and colons.\n", encoding="utf-8")
    assert ce.main([str(f)]) == 0


def test_em_dash_file_exits_one(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    f = tmp_path / "bad.md"
    f.write_text(f"line one\nA {DASH} B\n", encoding="utf-8")
    assert ce.main([str(f)]) == 1
    assert "em-dash" in capsys.readouterr().err


@pytest.mark.parametrize("line", [TRAILER, GENERATED])
def test_attribution_file_exits_one(tmp_path: Path, line: str) -> None:
    f = tmp_path / "bad.txt"
    f.write_text(f"subject\n\n{line}\n", encoding="utf-8")
    assert ce.main([str(f)]) == 1


def test_one_bad_file_among_clean_ones_fails(tmp_path: Path) -> None:
    good = tmp_path / "good.txt"
    good.write_text("fine\n", encoding="utf-8")
    bad = tmp_path / "bad.txt"
    bad.write_text(f"x{DASH}y\n", encoding="utf-8")
    assert ce.main([str(good), str(bad)]) == 1


def test_binary_file_is_skipped(tmp_path: Path) -> None:
    f = tmp_path / "blob.bin"
    f.write_bytes(b"\x00\x01" + DASH.encode("utf-8"))
    assert ce.main([str(f)]) == 0


def test_stdin(monkeypatch: pytest.MonkeyPatch) -> None:
    class Stdin:
        def __init__(self, data: bytes) -> None:
            self.buffer = io.BytesIO(data)

    monkeypatch.setattr(sys, "stdin", Stdin(f"msg {DASH} here".encode()))
    assert ce.main(["--stdin"]) == 1
    monkeypatch.setattr(sys, "stdin", Stdin(b"a clean message"))
    assert ce.main(["--stdin"]) == 0


def test_no_arguments_is_a_usage_error() -> None:
    with pytest.raises(SystemExit) as exc:
        ce.main([])
    assert exc.value.code == 2


def test_commit_messages_in_a_range(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    repo = tmp_path / "repo"
    repo.mkdir()

    def commit(msg: str, content: str) -> None:
        (repo / "a.txt").write_text(content, encoding="utf-8")
        for args, data in (
            (["add", "a.txt"], None),
            (["commit", "-q", "-F", "-"], msg.encode("utf-8")),
        ):
            subprocess.run(
                ["git", "-c", "user.name=t", "-c", "user.email=t@example.com", *args],
                cwd=repo,
                check=True,
                capture_output=True,
                input=data,
            )

    subprocess.run(["git", "init", "-q"], cwd=repo, check=True, capture_output=True)
    commit("chore: first", "1")
    commit("chore: second", "2")
    commit(f"chore: bad {DASH} third\n\n{TRAILER}", "3")
    monkeypatch.setattr(ce.ps, "REPO_ROOT", repo)
    assert len(ce.commit_messages("HEAD~2..HEAD")) == 2
    assert ce.main(["--commits", "HEAD~1..HEAD"]) == 1
    assert ce.main(["--commits", "HEAD~2..HEAD~1"]) == 0
