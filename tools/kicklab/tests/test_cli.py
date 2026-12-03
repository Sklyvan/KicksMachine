"""Tests for the kicklab command line (synthetic libraries in ``tmp_path`` only)."""

from __future__ import annotations

import logging
import re

import pytest

from kicklab.cli import build_parser, main

SUBCOMMANDS = ["info", "scan", "classify", "analyze", "targets", "fit", "report"]
STUBS = ["analyze", "targets", "fit", "report"]


def test_help_lists_all_subcommands(capsys: pytest.CaptureFixture[str]) -> None:
    with pytest.raises(SystemExit) as exc:
        main(["--help"])
    assert exc.value.code == 0
    text = capsys.readouterr().out
    # The description also names the commands, so check the registered choices and the command list.
    choices = re.search(r"\{([^}]*)\}", text)
    assert choices is not None
    registered = choices.group(1).split(",")
    for name in ("scan", "classify", "analyze", "targets", "fit", "report"):
        assert name in registered
        assert re.search(rf"^\s+{name}\s+\S", text, re.MULTILINE), f"no help line for {name}"


@pytest.mark.parametrize("name", SUBCOMMANDS)
def test_subcommand_help_smoke(name: str, capsys: pytest.CaptureFixture[str]) -> None:
    with pytest.raises(SystemExit) as exc:
        main([name, "--help"])
    assert exc.value.code == 0
    assert name in capsys.readouterr().out


@pytest.mark.parametrize("name", STUBS)
def test_stub_subcommands_exit_2_with_message(name: str, caplog: pytest.LogCaptureFixture) -> None:
    with caplog.at_level(logging.ERROR, logger="kicklab"):
        assert main([name]) == 2
    assert "not implemented" in caplog.text


def test_parser_registers_every_subcommand() -> None:
    help_text = build_parser().format_help()
    for name in SUBCOMMANDS:
        assert name in help_text
