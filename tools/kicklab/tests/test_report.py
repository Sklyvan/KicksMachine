"""P2-ANA-010 and P2-ANA-003: the private library report (synthetic names only)."""

from __future__ import annotations

import re

import pandas as pd
import pytest

from kicklab.classify import classify_library, load_rules
from kicklab.report import SAMPLE_LINES, build_report, unclassified_rate

NAMES = [
    "P1/Kick Zaag 01.wav",  # kick, full, zaag
    "P1/Kick Tail 02.wav",  # kick part
    "P1/Kick Loop 03.wav",  # kick loop
    "P1/Kick Screech 04.wav",  # kick fx, screech style
    "P1/Kick Snare Layer.wav",  # mixed
    "P1/Snare 01.wav",  # excluded
    "P1/Zaag 05.wav",  # weak candidate
    "P1/Misc Thing 07.wav",  # other
    "P2/Kick Zaag 01.wav",  # content duplicate of the first file
    "P2/Broken.wav",  # unreadable
]


def _scan(names: list[str], hashes: dict[str, str] | None = None, bad: tuple[str, ...] = ()) -> pd.DataFrame:
    hashes = hashes or {}
    n = len(names)
    return pd.DataFrame(
        {
            "relpath": names,
            "size": [1000] * n,
            "mtime_ns": [1] * n,
            "ext": [".wav"] * n,
            "samplerate": [0 if x in bad else 44100 for x in names],
            "bit_depth": [0 if x in bad else 16 for x in names],
            "channels": [1] * n,
            "frames": [100] * n,
            "duration": [0.5] * n,
            "hash": ["" if x in bad else hashes.get(x, f"h{i}") for i, x in enumerate(names)],
            "hash_kind": ["edge"] * n,
            "error": ["decode: LibsndfileError" if x in bad else "" for x in names],
        }
    )


@pytest.fixture(scope="module")
def frame() -> pd.DataFrame:
    scan = _scan(NAMES, hashes={"P2/Kick Zaag 01.wav": "h0"}, bad=("P2/Broken.wav",))
    return classify_library(scan, load_rules(), "salt")


@pytest.fixture(scope="module")
def report(frame: pd.DataFrame) -> str:
    rules = load_rules()
    return build_report(frame, {".txt": 4, ".mid": 2}, sorted(rules.specificity))


def _section(report: str, title: str) -> str:
    parts = re.split(r"^## ", report, flags=re.MULTILINE)
    match = [p for p in parts if p.startswith(title)]
    assert match, f"section {title!r} missing"
    return match[0]


def test_report_has_every_section(report: str) -> None:
    for title in (
        "Totals",
        "Categories",
        "Styles",
        "Unclassified kick candidates",
        "Mixed or ambiguous",
        "Pitched-copy groups",
        "Duplicates",
        "Flags",
        "Unreadable files",
        "Kicks per pack",
        "Other files",
    ):
        _section(report, title)
    assert "styles with fewer than" in report  # the few-or-no-samples line (BRIEF 3 item 5)
    assert "non-audio files by extension" in report


def test_report_numbers_match_fixture(frame: pd.DataFrame, report: str) -> None:
    totals = _section(report, "Totals")
    assert "audio files: 10" in totals
    assert "readable: 9, with errors: 1" in totals
    assert "kick files by name: 5 (4 unique contents)" in totals
    assert "'.txt': 4" in totals and "'.mid': 2" in totals
    cats = _section(report, "Categories")
    for row in ("| full_kick | 2 |", "| kick_part:tail | 1 |", "| kick_loop | 1 |", "| kick_fx | 1 |"):
        assert row in cats
    assert "| zaag | 1 | 1 | 1.0 |" in _section(report, "Styles")
    assert "1 of 6 candidates (16.7 %)" in _section(report, "Unclassified kick candidates")
    assert "- 1 files" in _section(report, "Mixed or ambiguous")
    assert "- 1 files duplicate another file" in _section(report, "Duplicates")
    unreadable = _section(report, "Unreadable files")
    assert "- 1 files" in unreadable and "| decode: LibsndfileError | 1 |" in unreadable
    assert unclassified_rate(frame) == (1, 6)


def test_report_counts_duplicates(frame: pd.DataFrame, report: str) -> None:
    assert int(frame["dup_of"].ne("").sum()) == 2 - 1
    assert "- 1 files duplicate another file" in _section(report, "Duplicates")


def test_category_counts_split_parts_from_full(frame: pd.DataFrame, report: str) -> None:
    counts = frame.loc[frame["is_kick"], "category"].value_counts().to_dict()
    assert counts == {"full_kick": 2, "kick_part:tail": 1, "kick_loop": 1, "kick_fx": 1}
    cats = _section(report, "Categories")
    assert "full_kick | 2 |" in cats and "full_kick | 5 |" not in cats


def test_report_samples_other_files(frame: pd.DataFrame, report: str) -> None:
    other = _section(report, "Other files")
    assert "- 2 files" in other  # the misc name and the unreadable file (no name words at all)
    assert "P1/Misc Thing 07.wav" in other
    assert frame.loc[frame["relpath"] == "P1/Misc Thing 07.wav", "id"].iloc[0] in other
    assert "P1/Snare 01.wav" not in other  # excluded files are not "other"


def test_other_sample_is_capped_and_reproducible() -> None:
    names = [f"P/Item {i:03d}.wav" for i in range(SAMPLE_LINES * 3)]
    frame = classify_library(_scan(names), load_rules(), "salt")
    first = build_report(frame, {}, [])
    assert first == build_report(frame, {}, [])
    section = _section(first, "Other files")
    assert section.count("- `P/Item") == SAMPLE_LINES


def test_report_on_empty_and_all_error_frames() -> None:
    rules = load_rules()
    empty = classify_library(_scan([]), rules, "salt")
    text = build_report(empty, {}, sorted(rules.specificity))
    assert "audio files: 0" in text and "0 of 0 candidates (0.0 %)" in text
    names = ["A/Kick 1.wav", "A/Kick 2.wav"]
    bad = classify_library(_scan(names, bad=tuple(names)), rules, "salt")
    text = build_report(bad, {}, sorted(rules.specificity))
    assert "readable: 0, with errors: 2" in text and "- 2 files" in _section(text, "Unreadable files")
    assert "0.0 %" in text
