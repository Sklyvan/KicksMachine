"""scripts/install_vst3.ps1 without administrator rights (P0-REL-001).

CI runners on Windows are elevated, so the script has a switch that can only take rights away:
``KM_INSTALL_ASSUME_NOT_ADMIN=1`` makes it behave as it does for a normal user.
"""

from __future__ import annotations

import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "install_vst3.ps1"
SHELL = shutil.which("powershell") or shutil.which("pwsh")
needs_powershell = pytest.mark.skipif(SHELL is None, reason="PowerShell not installed")


def _run(tmp_path: Path, *args: str) -> subprocess.CompletedProcess:
    env = dict(os.environ)
    env["KM_INSTALL_ASSUME_NOT_ADMIN"] = "1"
    env["CommonProgramFiles"] = str(tmp_path / "common")
    command = [SHELL, "-NoProfile", "-NonInteractive"]
    if os.name == "nt":
        command += ["-ExecutionPolicy", "Bypass"]
    return subprocess.run(
        [*command, "-File", str(SCRIPT), *args],
        check=False,
        cwd=tmp_path,
        capture_output=True,
        text=True,
        env=env,
        timeout=60,
    )


def _command_line(result: subprocess.CompletedProcess) -> str:
    lines = [
        line.strip()
        for line in result.stdout.splitlines()
        if line.strip().startswith("powershell -ExecutionPolicy Bypass -File ")
    ]
    assert len(lines) == 1, result.stdout + result.stderr
    return lines[0]


@needs_powershell
def test_without_admin_prints_the_command_and_copies_nothing(tmp_path: Path) -> None:
    result = _run(tmp_path)
    assert result.returncode != 0
    assert _command_line(result) == (
        f"powershell -ExecutionPolicy Bypass -File '{SCRIPT}'"
    )
    assert "administrator" in result.stdout.lower()
    assert not (tmp_path / "common").exists()


@needs_powershell
def test_printed_command_keeps_the_source_as_an_absolute_path(tmp_path: Path) -> None:
    """An elevated shell starts in another folder, so a relative -Source must be resolved."""
    bundle = tmp_path / "it's a $build" / "KicksMachine.vst3"
    bundle.mkdir(parents=True)
    result = _run(tmp_path, "-Source", os.path.join("it's a $build", bundle.name))
    assert result.returncode != 0
    quoted = str(bundle).replace("'", "''")
    assert _command_line(result).endswith(f" -Source '{quoted}'")
    assert not (tmp_path / "common").exists()


@needs_powershell
@pytest.mark.parametrize("quote", ["\u2018", "\u2019", "\u201a", "\u201b"])
def test_printed_command_survives_typographic_apostrophes(
    tmp_path: Path, quote: str
) -> None:
    """PowerShell treats these like an apostrophe inside a single-quoted string (D-404)."""
    bundle = tmp_path / f"it{quote}s here" / "KicksMachine.vst3"
    bundle.mkdir(parents=True)
    # Run and parse inside one PowerShell so the console code page cannot alter the characters.
    probe = tmp_path / "probe.ps1"
    probe.write_text(
        "[Console]::OutputEncoding = [Text.Encoding]::UTF8\n"
        "$out = & $env:KM_SHELL -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "
        "'[Console]::OutputEncoding = [Text.Encoding]::UTF8; "
        "& $env:KM_SCRIPT -Source $env:KM_SOURCE'\n"
        "$line = @($out | Where-Object { $_.Trim().StartsWith('powershell ') })[0].Trim()\n"
        "$errors = $null\n"
        "$ast = [System.Management.Automation.Language.Parser]::ParseInput("
        "$line, [ref]$null, [ref]$errors)\n"
        "if ($errors.Count) { 'parse error'; exit 1 }\n"
        "$strings = $ast.FindAll({ param($n) $n -is "
        "[System.Management.Automation.Language.StringConstantExpressionAst] }, $true)\n"
        "$strings[-1].Value\n",
        encoding="ascii",
    )
    env = dict(os.environ)
    env.update(
        KM_INSTALL_ASSUME_NOT_ADMIN="1",
        KM_SHELL=SHELL,
        KM_SCRIPT=str(SCRIPT),
        KM_SOURCE=str(bundle),
        CommonProgramFiles=str(tmp_path / "common"),
    )
    command = [SHELL, "-NoProfile", "-NonInteractive"]
    if os.name == "nt":
        command += ["-ExecutionPolicy", "Bypass"]
    result = subprocess.run(
        [*command, "-File", str(probe)],
        check=False,
        cwd=tmp_path,
        capture_output=True,
        env=env,
        timeout=90,
    )
    output = result.stdout.decode("utf-8-sig", errors="replace").strip()
    assert result.returncode == 0, output
    assert output.splitlines()[-1] == str(bundle)


def test_for_joan_lists_the_elevated_command() -> None:
    text = (REPO / "docs" / "FOR_JOAN.md").read_text(encoding="utf-8")
    assert (
        r"powershell -ExecutionPolicy Bypass -File .\scripts\install_vst3.ps1" in text
    )


def test_script_has_no_hard_coded_user_path() -> None:
    spec = importlib.util.spec_from_file_location(
        "privacy_scan_install", REPO / "scripts" / "privacy_scan.py"
    )
    assert spec and spec.loader
    scanner = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = scanner
    spec.loader.exec_module(scanner)
    data = SCRIPT.read_bytes()
    assert scanner.scan_file("scripts/install_vst3.ps1", data, None, []) == []
