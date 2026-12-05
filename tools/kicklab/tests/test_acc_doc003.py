"""Acceptance tests P2-DOC-003 (MILESTONE 2 findings in the docs).

* "PROGRESS has a Milestone 2 entry".
* "DECISIONS has per-style entries stating confirmed, refuted or refined hypotheses": decision D-184
  carries one bullet per style id of the catalogue, ``- `<style id>`: <verdict>. <evidence>``, with a
  verdict from ``VERDICTS`` (a style without library kicks says ``No samples``).

The tests check structure and vocabulary; the numbers come from ``data/targets`` and the report.
"""

from __future__ import annotations

import json
import re

import yaml

from kicklab.config import CONFIG_DIR, REPO_ROOT

VERDICTS = ("Confirmed", "Refuted", "Refined", "No samples")
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"
PROGRESS = REPO_ROOT / "docs" / "PROGRESS.md"
ENTRY = re.compile(r"^- `(?P<style>[a-z0-9_]+)`: (?P<verdict>[A-Za-z ,]+?)[.;:] ", re.MULTILINE)
SECTION = re.compile(r"^## D-184 .*?(?=^## D-|\Z)", re.MULTILINE | re.DOTALL)
EM_DASH = chr(0x2014)


def _styles() -> list[str]:
    return list(yaml.safe_load((CONFIG_DIR / "style_keywords.yaml").read_text(encoding="utf-8"))["styles"])


def _section() -> str:
    match = SECTION.search(DECISIONS.read_text(encoding="utf-8"))
    assert match, "DECISIONS has no D-184 section"
    return match.group(0)


def per_style_entries(section: str) -> dict[str, str]:
    """Return ``{style id: verdict}`` from the text of the D-184 section."""
    return {m["style"]: m["verdict"].strip() for m in ENTRY.finditer(section)}


def test_progress_has_a_milestone_2_entry() -> None:
    text = PROGRESS.read_text(encoding="utf-8")
    assert re.search(r"^- .*Milestone 2.*(analy[sz]e|targets|report)", text, re.MULTILINE | re.IGNORECASE)
    assert "D-184" in text


def test_decisions_has_a_per_style_entry_for_every_style_in_the_catalogue() -> None:
    entries = per_style_entries(_section())
    styles = _styles()
    assert set(entries) == set(styles), (
        sorted(set(styles) - set(entries)),
        sorted(set(entries) - set(styles)),
    )
    assert all(v.split(",")[0] in VERDICTS for v in entries.values()), entries


def test_every_style_without_library_kicks_says_no_samples_and_the_others_do_not() -> None:
    entries = per_style_entries(_section())
    for style in _styles():
        doc = json.loads((REPO_ROOT / "data" / "targets" / f"{style}.json").read_text(encoding="utf-8"))
        brief_only = doc.get("no_samples") is True and doc.get("reason") == "brief_only"
        assert (entries[style] == "No samples") == brief_only, style


def test_the_per_style_entries_state_a_dsp_block_and_a_number() -> None:
    for line in _section().splitlines():
        match = ENTRY.match(line)
        if match and match["verdict"] != "No samples":
            assert re.search(r"\d", line), f"{match['style']}: no measured number"
            assert "block" in line.lower(), f"{match['style']}: no DSP block"


def test_the_decision_text_has_no_em_dash() -> None:
    assert EM_DASH not in DECISIONS.read_text(encoding="utf-8")
