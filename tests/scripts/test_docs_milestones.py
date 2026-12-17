"""Checks that the progress notes stay in step with the code (P2-DOC-001)."""

from __future__ import annotations

import re
from pathlib import Path

import yaml

REPO = Path(__file__).resolve().parents[2]


def _milestone_1_entry() -> str:
    text = (REPO / "docs" / "PROGRESS.md").read_text(encoding="utf-8")
    entries = [
        line for line in text.splitlines() if line.startswith("- P2 Milestone 1")
    ]
    assert len(entries) == 1, "PROGRESS.md needs exactly one 'P2 Milestone 1' entry"
    return entries[0]


def test_progress_has_milestone_1_below_5_percent() -> None:
    match = re.search(
        r"([0-9]+(?:\.[0-9]+)?) percent unclassified", _milestone_1_entry()
    )
    assert match, "the entry must state the unclassified percentage"
    assert 0 <= float(match.group(1)) < 5


def test_progress_style_count_matches_the_yaml() -> None:
    config = yaml.safe_load(
        (REPO / "tools" / "config" / "style_keywords.yaml").read_text(encoding="utf-8")
    )
    match = re.search(r"([0-9]+) of ([0-9]+) styles", _milestone_1_entry())
    assert match, "the entry must say how many styles have few samples"
    assert int(match.group(2)) == len(config["styles"])
    assert int(match.group(1)) <= int(match.group(2))
