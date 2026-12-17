"""Acceptance tests P2-DOC-003 (MILESTONE 2 findings in the docs).

* "PROGRESS has a Milestone 2 entry".
* "DECISIONS has per-style entries stating confirmed, refuted or refined hypotheses": decision D-184
  carries one bullet per style id of the catalogue, ``- `<style id>`: <verdict>. <evidence>``, with a
  verdict from ``VERDICTS`` (a style without library kicks says ``No samples``).

The verdict words are hand-written in D-184 and in the hand-written part of the report (``kicklab
report`` only replaces the generated block). Which words a style may carry is decided by its target
file, see :func:`allowed_verdicts`: a style with nothing measured of its own is ``No samples`` or
``Not judged``, never Confirmed, Refuted or Refined. The stated counts and the report table are
checked against the entries, so they cannot drift apart when the targets are regenerated.

The tests check structure and vocabulary; the numbers come from ``data/targets`` and the report.
"""

from __future__ import annotations

import collections
import json
import re
from pathlib import Path
from typing import Any

import pytest
import yaml

from kicklab import targets
from kicklab.config import CONFIG_DIR, REPO_ROOT, TARGETS_DIR
from kicklab.targets_io import REASON_BRIEF_ONLY, is_stub, load_all
from kicklab.tests.test_acc_targets import fixture_frame

VERDICTS = ("Confirmed", "Refuted", "Refined", "No samples", "Not judged")
JUDGED = ("Confirmed", "Refuted", "Refined")  # words that claim the data were compared with the hypothesis
MIN_FILES_FOR_A_VERDICT = 2  # one kick has no spread: it can confirm, refute or refine nothing
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"
PROGRESS = REPO_ROOT / "docs" / "PROGRESS.md"
REPORT = REPO_ROOT / "docs" / "02_analysis_report.md"
ENTRY = re.compile(r"^- `(?P<style>[a-z0-9_]+)`: (?P<verdict>[A-Za-z ,]+?)[.;:] ", re.MULTILINE)
SECTION = re.compile(r"^## D-184 .*?(?=^## D-|\Z)", re.MULTILINE | re.DOTALL)
COUNT = re.compile(r"(\d+) (" + "|".join(VERDICTS) + r")\b", re.IGNORECASE)
# Rows of the verdict tables of the report: style display name, files, verdict, evidence.
REPORT_ROW = re.compile(r"^\| ([^|]+?) \| ([^|]+?) \| ([^|]+?) \| (.+) \|$")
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


def allowed_verdicts(doc: dict[str, Any]) -> tuple[str, ...]:
    """Verdict words a style may carry, decided by its target document alone.

    Parameters
    ----------
    doc : dict
        The parsed ``data/targets/<style>.json``.

    Returns
    -------
    tuple of str
        ``("No samples",)`` for a brief-only stub. ``("Not judged",)`` for every other style with
        nothing measured to judge: a derived stub (its numbers are scaled from another style) and a
        data file with fewer than ``MIN_FILES_FOR_A_VERDICT`` kicks. ``JUDGED`` otherwise; a style
        that reads another style's rows (``data_from``) is judged on those rows.
    """
    if is_stub(doc):
        return ("No samples",) if doc.get("reason") == REASON_BRIEF_ONLY else ("Not judged",)
    if int(doc.get("files") or 0) < MIN_FILES_FOR_A_VERDICT:
        return ("Not judged",)
    return JUDGED


def verdict_errors(entries: dict[str, str], docs: dict[str, dict[str, Any]]) -> list[str]:
    """Entries whose verdict word their target file does not allow, as ``style: word (allowed ...)``."""
    errors = []
    for style, verdict in sorted(entries.items()):
        allowed = allowed_verdicts(docs[style])
        if verdict.split(",")[0] not in allowed:
            errors.append(f"{style}: {verdict} (allowed: {', '.join(allowed)})")
    return errors


def stated_counts(text: str) -> dict[str, int]:
    """``{verdict word: count}`` from a sentence like ``21 Confirmed, 1 Refuted, 3 No samples``."""
    by_lower = {v.lower(): v for v in VERDICTS}
    return {by_lower[word.lower()]: int(n) for n, word in COUNT.findall(text)}


def report_verdict_cells(text: str) -> dict[str, str]:
    """Verdict cell of every row of "Per-style findings and verdicts", keyed by normalised style name.

    A row for several styles ("Speedcore, terrorcore", "Klaplong / pingpong") is listed under each.
    """
    part = text.split("## Per-style findings and verdicts", 1)[1].split("\n## ", 1)[0]
    cells: dict[str, str] = {}
    for line in part.split("\n"):
        match = REPORT_ROW.match(line)
        if not match or match.group(1) == "Style" or set(match.group(1)) <= set("-: "):
            continue
        for name in {match.group(1), *re.split(r"[,/]", match.group(1))}:
            cells[re.sub(r"[^a-z0-9]", "", name.lower())] = match.group(3)
    return cells


def report_cell(style: str, cells: dict[str, str]) -> str | None:
    """The verdict cell of one style id ("Hardstyle (unspecified)" and "Uptempo (general)" included)."""
    want = style.replace("_", "")
    for key in (want, want + "unspecified", want + "general"):
        if key in cells:
            return cells[key]
    return None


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


# --------------------------------------------------------------------------- honest verdict words


def test_a_style_with_nothing_measured_is_never_confirmed_refuted_or_refined() -> None:
    """Every D-184 entry carries a word its committed target file allows (``Not judged`` and back)."""
    docs = load_all(TARGETS_DIR)
    entries = per_style_entries(_section())
    assert verdict_errors(entries, docs) == []
    unjudged = sorted(s for s in _styles() if allowed_verdicts(docs[s]) == ("Not judged",))
    assert unjudged  # the committed targets hold derived styles: the rule is exercised
    assert sorted(s for s, v in entries.items() if v == "Not judged") == unjudged


@pytest.mark.parametrize(
    ("doc", "allowed"),
    [
        ({"no_samples": True, "reason": "brief_only"}, ("No samples",)),
        ({"no_samples": True, "reason": "derived", "derived_from": "hardcore"}, ("Not judged",)),
        ({"no_samples": True, "reason": "derived", "features": {"x": {"median": 1.0}}}, ("Not judged",)),
        ({"no_samples": True, "reason": "derived", "files": 500, "samples": 500.0}, ("Not judged",)),
        ({"no_samples": True}, ("Not judged",)),  # a stub without a reason is still not measured
        ({"no_samples": False, "files": 0, "samples": 0.0}, ("Not judged",)),
        ({"no_samples": False}, ("Not judged",)),  # no file count at all
        ({"no_samples": False, "files": None}, ("Not judged",)),
        ({"no_samples": False, "files": 1, "samples": 1.0}, ("Not judged",)),  # one kick
        ({"no_samples": False, "files": 2, "samples": 1.0}, JUDGED),  # two half-weight mix estimates
        ({"no_samples": False, "files": 7, "samples": 3.5, "data_from": "hardtek"}, JUDGED),
        ({"no_samples": False, "files": 638, "samples": 638.0}, JUDGED),
    ],
)
def test_allowed_verdicts_follow_the_target_document(doc: dict[str, Any], allowed: tuple[str, ...]) -> None:
    assert allowed_verdicts(doc) == allowed
    for word in JUDGED:
        if allowed != JUDGED:
            assert word not in allowed_verdicts(doc)


def test_the_rule_holds_on_what_the_targets_writer_produces(tmp_path: Path) -> None:
    """The writer's own output: stubs and derived styles are never open to a verdict (regeneration)."""
    targets.write_targets(fixture_frame(), tmp_path)
    docs = load_all(tmp_path)
    assert set(docs) == set(_styles())
    for name in ("speedcore", "terrorcore", "industrial_hardcore"):  # derived from the hardcore fixture
        assert docs[name]["reason"] == "derived" and allowed_verdicts(docs[name]) == ("Not judged",)
    for name in ("barrel", "screech", "helicopter"):  # nothing in the fixture: brief-only stubs
        assert allowed_verdicts(docs[name]) == ("No samples",)
    for name in ("zaag", "hardcore", "hardtek", "hardtekk"):  # measured (hardtekk reads hardtek)
        assert allowed_verdicts(docs[name]) == JUDGED
    for name, doc in docs.items():
        if is_stub(doc) or doc["files"] < MIN_FILES_FOR_A_VERDICT:
            assert not set(JUDGED) & set(allowed_verdicts(doc)), name
    # one kick only, through the writer: measured but not open to a verdict
    one = fixture_frame()
    one = one[one["primary_style"].eq("zaag") & one["category"].eq("full_kick")].head(1)
    doc = targets.style_target("zaag", "rawstyle", one, ["pitch_end_midi"])
    assert doc["files"] == 1 and doc["no_samples"] is False
    assert allowed_verdicts(doc) == ("Not judged",)


def test_the_verdict_check_flags_every_dishonest_word() -> None:
    """Negative control: the committed entries with one word changed at a time."""
    docs = load_all(TARGETS_DIR)
    entries = per_style_entries(_section())
    assert verdict_errors(entries, docs) == []
    derived = [s for s, d in docs.items() if is_stub(d) and d.get("reason") != REASON_BRIEF_ONLY]
    brief = [s for s, d in docs.items() if is_stub(d) and d.get("reason") == REASON_BRIEF_ONLY]
    measured = [s for s, d in docs.items() if allowed_verdicts(d) == JUDGED]
    assert derived and brief and measured
    for style in derived:
        for word in (*JUDGED, "No samples", "Refined, weak"):
            assert verdict_errors(entries | {style: word}, docs) == [f"{style}: {word} (allowed: Not judged)"]
    for style in brief:
        for word in (*JUDGED, "Not judged"):
            assert len(verdict_errors(entries | {style: word}, docs)) == 1
    for style in measured[:5]:
        for word in ("Not judged", "No samples"):
            assert len(verdict_errors(entries | {style: word}, docs)) == 1
        for word in JUDGED:
            assert verdict_errors(entries | {style: word}, docs) == []


def test_the_stated_counts_are_the_counts_of_the_entries() -> None:
    """The "Counts:" sentence of D-184, and the D-184 counts quoted in PROGRESS, match the entries."""
    section = _section()
    counted = collections.Counter(v.split(",")[0] for v in per_style_entries(section).values())
    sentence = re.search(r"Counts: ([^.]*)\.", section)
    assert sentence, "D-184 has no 'Counts:' sentence"
    stated = stated_counts(sentence.group(1))
    assert stated == dict(counted), (stated, dict(counted))
    assert sum(stated.values()) == len(_styles())
    # PROGRESS is a log: an older entry may quote the counts of its day, the current ones must be there
    quoted = re.findall(
        r"D-184: ((?:\d+ [A-Za-z ]+?, )+\d+ [A-Za-z ]+?)\)", PROGRESS.read_text(encoding="utf-8")
    )
    assert quoted, "PROGRESS quotes no D-184 verdict counts"
    assert any(stated_counts(text) == dict(counted) for text in quoted), (quoted, dict(counted))
    # the reader itself: case-insensitive, two-word verdicts, wrong numbers are seen
    assert stated_counts("2 confirmed, 1 Refuted, 3 no samples and 4 Not judged") == {
        "Confirmed": 2,
        "Refuted": 1,
        "No samples": 3,
        "Not judged": 4,
    }
    assert stated_counts("21 confirmed, 16 refined") != stated_counts("21 confirmed, 12 refined")


def test_the_report_verdict_cells_start_with_the_word_logged_in_d184() -> None:
    """The first word of each verdict cell of the report is the D-184 word of the style: no placeholders."""
    cells = report_verdict_cells(REPORT.read_text(encoding="utf-8"))
    entries = per_style_entries(_section())
    wrong = []
    for style in _styles():
        cell = report_cell(style, cells)
        word = entries[style].split(",")[0]
        if cell is None or not re.match(re.escape(word) + r"(?![A-Za-z])", cell):
            wrong.append((style, word, cell))
    assert wrong == []
    # the matcher: a longer word or another verdict does not pass as the logged one
    assert not re.match(re.escape("Not judged") + r"(?![A-Za-z])", "Not judgeable")
    assert report_cell("uptempo", {"uptempogeneral": "Refined", "uptempobounce": "Confirmed"}) == "Refined"
    assert report_cell("hardtek", {"hardtekk": "Refined, weak", "hardtek": "Refined"}) == "Refined"
    assert report_cell("color_zaag", {"color": "Confirmed"}) is None
