"""Tests for the kicklab command line (synthetic libraries in ``tmp_path`` only)."""

from __future__ import annotations

import logging
import re

import pytest

from kicklab.cli import build_parser, main

SUBCOMMANDS = ["info", "scan", "classify", "analyze", "targets", "fit", "report"]
STUBS = ["fit"]  # the other P2 commands are implemented (milestone 2)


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


def test_analysis_commands_exit_2_without_their_inputs(
    layout, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    """analyze, targets and report need earlier steps; each fails cleanly and writes nothing."""
    from kicklab import analysis_report

    monkeypatch.setattr(analysis_report, "load_targets", lambda: {})
    expected = {
        "analyze": "run scan and classify first",
        "targets": "run `kicklab analyze` first",
        "report": "run `kicklab targets` first",
    }
    for name, message in expected.items():
        caplog.clear()
        with caplog.at_level(logging.ERROR, logger="kicklab"):
            assert main([name]) == 2, name
        assert message in caplog.text, name
    assert not layout.private.exists()


def test_parser_registers_every_subcommand() -> None:
    help_text = build_parser().format_help()
    for name in SUBCOMMANDS:
        assert name in help_text
