"""Checks for the manual Ableton Live checklist (P5-DOC-001, docs/contracts/P5-DOC-001.md).

The checklist is run by hand and is never a gate: these tests check the committed file, which
stays a blank template, not the outcome of any item in it.
"""

from __future__ import annotations

import re
import sys
from collections.abc import Callable
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
CHECKLIST = REPO / "docs" / "03_ableton_checklist.md"
FOR_JOAN = REPO / "docs" / "FOR_JOAN.md"

sys.path.insert(0, str(REPO / "scripts"))
import privacy_scan as ps

# (number, name, words that the checkbox line of the item must all contain)
ITEMS: tuple[tuple[int, str, tuple[str, ...]], ...] = (
    (1, "load in Live 12", ("live 12",)),
    (2, "load in the Live 13 beta", ("live 13",)),
    (3, "MIDI clip in key", ("midi clip", "key")),
    (4, "tempo changes", ("tempo",)),
    (5, "freeze and flatten", ("freeze", "flatten")),
    (6, "export", ("export",)),
    (7, "save and reload", ("save", "reload")),
    (8, "macro automation", ("macro", "automation")),
    (9, "CPU at 128 samples", ("cpu", "128")),
    (10, "CPU at 64 samples", ("cpu", "64")),
)
CPU_ITEMS = (9, 10)
MILESTONE_ITEMS = (7,)

# Facts each item must give the person running it (contract, "Content the file must have").
# Live labels MIDI note 60 as C3, so the contract's F1, A1, C2 (C4 = 60) read F0, A0, C1 there.
ITEM_FACTS: dict[int, tuple[str, ...]] = {
    3: ("F1", "A1", "C2", "F0", "A0", "C1", "29", "33", "36"),
    9: ("CPU meter", "150 BPM", "20 instances", "0.3 percent", "5 percent"),
    10: ("CPU meter", "150 BPM", "20 instances", "0.3 percent", "5 percent"),
}

SECTION_FACTS: dict[str, tuple[str, ...]] = {
    "Before you start": (
        "docs/FOR_JOAN.md",
        "item 2",
        "rescan",
        "48 kHz",
        "44.1 kHz",
        "P1-ENG-007",
        "commit",
        "CI run",
        "Results",
    ),
    "Known behaviour, not a bug": (
        "note-off",
        "full length",
        "next hit",
        "1.6 ms",
        "designed",
        "unverified",
    ),
}

RESULT_COLUMNS = ["date", "build", "live version", "item", "pass or fail", "note"]

# The only path-like text the file may hold: docs/ files, the VST3 system folder that
# scripts/install_vst3.ps1 installs into, and the name of Live's export command.
ALLOWED_SLASH_TEXT = (
    r"C:\Program Files\Common Files\VST3",
    "Export Audio/Video",
    "and/or",
)
MAX_LINES = 120  # "under 120 lines"

CHECKBOX = re.compile(r"^\s*- \[([ xX])\]\s*(.*)$")
HEADING = re.compile(r"^#{1,6}\s")
STEP = re.compile(r"^\s*\d+\.\s+\S")


def _has(word: str, line: str) -> bool:
    return re.search(rf"\b{re.escape(word)}\b", line, re.IGNORECASE) is not None


def _label(number: int) -> str:
    name = next(name for n, name, _ in ITEMS if n == number)
    return f"item {number} ({name})"


def _blocks(lines: list[str]) -> list[tuple[str, str, list[str]]]:
    """``(mark, title, following lines)`` of every checkbox, up to the next one or a heading."""
    blocks: list[tuple[str, str, list[str]]] = []
    body: list[str] | None = None
    for line in lines:
        match = CHECKBOX.match(line)
        if match:
            body = []
            blocks.append((match.group(1), match.group(2), body))
        elif HEADING.match(line):
            body = None
        elif body is not None:
            body.append(line)
    return blocks


def _items(text: str) -> dict[int, list[tuple[str, str, list[str]]]]:
    """Checkbox blocks per item number, found by the key words of the checkbox line."""
    found: dict[int, list[tuple[str, str, list[str]]]] = {n: [] for n, _, _ in ITEMS}
    for block in _blocks(text.splitlines()):
        for number, _, words in ITEMS:
            if all(_has(word, block[1]) for word in words):
                found[number].append(block)
    return found


def _section(text: str, title: str) -> list[str] | None:
    """Lines under the ``## title`` heading, or None when there is no such heading."""
    lines = text.splitlines()
    for index, line in enumerate(lines):
        if line.startswith("## ") and line[3:].strip().startswith(title):
            body: list[str] = []
            for following in lines[index + 1 :]:
                if following.startswith("## "):
                    break
                body.append(following)
            return body
    return None


def check_items(text: str) -> list[str]:
    """Every listed item is exactly one unchecked checkbox, and nothing else is a checkbox."""
    problems: list[str] = []
    for number, blocks in _items(text).items():
        if len(blocks) != 1:
            problems.append(f"{_label(number)}: {len(blocks)} checkbox lines, need 1")
            continue
        mark, title, _ = blocks[0]
        if mark != " ":
            problems.append(f"{_label(number)}: the box is checked")
        if number in CPU_ITEMS and "48 kHz" not in title:
            problems.append(f"{_label(number)}: the checkbox line must name 48 kHz")
    for _, title, _ in _blocks(text.splitlines()):
        matches = [n for n, _, words in ITEMS if all(_has(w, title) for w in words)]
        if len(matches) != 1:
            problems.append(f"checkbox {title!r} matches {len(matches)} listed items")
    return problems


def check_header(text: str) -> list[str]:
    """The first 10 lines say that the tests are manual and never block progress."""
    head = " ".join(text.splitlines()[:10])
    problems: list[str] = []
    if not _has("manual", head):
        problems.append("header: the first 10 lines do not say 'manual'")
    if not any("never block" in s.lower() for s in re.split(r"(?<=[.!?])\s", head)):
        problems.append("header: no sentence with 'never block' in the first 10 lines")
    return problems


def check_template(text: str) -> list[str]:
    """A blank template: steps and an expected result per item, an empty Results table."""
    problems: list[str] = []
    for number, blocks in _items(text).items():
        for mark, _, body in blocks:
            if mark != " ":
                problems.append(f"{_label(number)}: the box is checked")
            if sum(1 for line in body if STEP.match(line)) < 2:
                problems.append(f"{_label(number)}: fewer than two numbered steps")
            if not any(
                line.strip().startswith("Expected:")
                and line.strip()[len("Expected:") :].strip()
                for line in body
            ):
                problems.append(f"{_label(number)}: no 'Expected:' line with a result")
            if not any(line.strip().startswith("If not, note:") for line in body):
                problems.append(f"{_label(number)}: no 'If not, note:' line")

    results = _section(text, "Results")
    if results is None:
        return [*problems, "Results: no '## Results' section"]
    rows = [line.strip() for line in results if line.strip().startswith("|")]
    cells = [c.strip().lower() for c in rows[0].strip("|").split("|")] if rows else []
    if cells != RESULT_COLUMNS:
        problems.append(f"Results: table header must be {RESULT_COLUMNS}, got {cells}")
    if len(rows) < 2 or not re.fullmatch(r"[|:\- ]+", rows[1]):
        problems.append("Results: no separator row under the table header")
    if len(rows) > 2:
        problems.append("Results: the committed table must have no data row")
    return problems


def check_availability(text: str) -> list[str]:
    """Each item says from which checkpoint it can be run."""
    problems: list[str] = []
    for number, blocks in _items(text).items():
        for _, _, body in blocks:
            lines = [s.strip() for s in body if s.strip().startswith("Available from:")]
            if len(lines) != 1:
                problems.append(f"{_label(number)}: needs one 'Available from:' line")
                continue
            wanted = "milestone" if number in MILESTONE_ITEMS else "checkpoint A"
            other = "checkpoint A" if number in MILESTONE_ITEMS else "milestone"
            if wanted not in lines[0] or other in lines[0]:
                problems.append(f"{_label(number)}: must be available from {wanted}")
    if "skipped, not failed" not in " ".join(text.split()):
        problems.append(
            "availability: say that an unavailable item is skipped, not failed"
        )
    return problems


def check_content(text: str) -> list[str]:
    """The facts the contract asks the file to give."""
    problems: list[str] = []
    for number, blocks in _items(text).items():
        for _, title, body in blocks:
            block = " ".join(" ".join([title, *body]).split())
            for fact in ITEM_FACTS.get(number, ()):
                if not _has(fact, block):
                    problems.append(f"{_label(number)}: does not mention {fact!r}")
    for title, facts in SECTION_FACTS.items():
        body = _section(text, title)
        if body is None:
            problems.append(f"{title}: no '## {title}' section")
            continue
        section = " ".join(" ".join(body).split()).lower()
        problems += [
            f"{title}: does not mention {fact!r}"
            for fact in facts
            if fact.lower() not in section
        ]
    return problems


def check_hygiene(text: str, for_joan: str) -> list[str]:
    """No em dash, attribution or stray path, short, and reachable from FOR_JOAN item 2."""
    problems = [str(f) for f in ps.scan_text(text, "checklist", None, [])]
    stripped = text
    for allowed in ALLOWED_SLASH_TEXT:
        stripped = stripped.replace(allowed, "")
    for token in re.findall(r"[^\s`\"'()<>\[\]|]*[/\\][^\s`\"'()<>\[\]|]*", stripped):
        if not token.startswith("docs/") or "\\" in token or ".." in token:
            problems.append(f"path: {token!r} is neither docs/... nor the VST3 folder")
    for token in re.findall(r"\$HOME|\$env:\w+|%USERPROFILE%|%APPDATA%", stripped):
        problems.append(f"path: {token!r} points into a user folder")
    count = len(text.splitlines())
    if count >= MAX_LINES:
        problems.append(f"length: {count} lines, the file must stay under {MAX_LINES}")
    item_2 = _section(for_joan, "2.")
    if item_2 is None or CHECKLIST.name not in "\n".join(item_2):
        problems.append(f"FOR_JOAN: item 2 does not point to docs/{CHECKLIST.name}")
    return problems


def check_all(text: str, for_joan: str) -> list[str]:
    return [
        *check_items(text),
        *check_header(text),
        *check_template(text),
        *check_availability(text),
        *check_content(text),
        *check_hygiene(text, for_joan),
    ]


def _read(path: Path) -> str:
    assert path.is_file(), f"{path.relative_to(REPO).as_posix()} is missing"
    return path.read_text(encoding="utf-8")


def test_every_listed_item_is_an_unchecked_checkbox() -> None:
    text = _read(CHECKLIST)
    assert check_items(text) == []
    assert sum(1 for line in text.splitlines() if line.startswith("- [ ]")) == 10


def test_the_header_says_manual_and_never_blocking() -> None:
    assert check_header(_read(CHECKLIST)) == []


def test_the_file_is_a_template_not_a_filled_form() -> None:
    assert check_template(_read(CHECKLIST)) == []


def test_each_item_says_from_when_it_can_be_run() -> None:
    assert check_availability(_read(CHECKLIST)) == []


def test_the_items_and_sections_give_the_facts_of_the_contract() -> None:
    assert check_content(_read(CHECKLIST)) == []


def test_hygiene_and_the_link_from_for_joan() -> None:
    assert check_hygiene(_read(CHECKLIST), _read(FOR_JOAN)) == []


# Controls: each plants one defect in a temp copy and expects a message that names it.


def _sub(text: str, old: str, new: str) -> str:
    assert old in text, f"the plant needs {old!r} in the file"
    return text.replace(old, new, 1)


def _span(text: str, number: int) -> tuple[int, int]:
    """Line range of an item: its checkbox line up to the next checkbox or heading."""
    words = next(words for n, _, words in ITEMS if n == number)
    lines = text.splitlines()
    start = next(
        i
        for i, line in enumerate(lines)
        if CHECKBOX.match(line) and all(_has(w, line) for w in words)
    )
    end = start + 1
    while end < len(lines) and not (
        CHECKBOX.match(lines[end]) or HEADING.match(lines[end])
    ):
        end += 1
    return start, end


def _in_item(text: str, number: int, old: str, new: str) -> str:
    start, end = _span(text, number)
    lines = text.splitlines()
    block = _sub("\n".join(lines[start:end]), old, new)
    return "\n".join([*lines[:start], block, *lines[end:]]) + "\n"


def _without_item(text: str, number: int) -> str:
    start, end = _span(text, number)
    lines = text.splitlines()
    return "\n".join(lines[:start] + lines[end:]) + "\n"


def _without_steps(text: str, number: int) -> str:
    start, end = _span(text, number)
    lines = text.splitlines()
    kept = [line for line in lines[start:end] if not STEP.match(line)]
    return "\n".join([*lines[:start], *kept, *lines[end:]]) + "\n"


def _with_result_row(text: str) -> str:
    lines = text.splitlines()
    header = next(i for i, s in enumerate(lines) if s.startswith("| Date"))
    lines.insert(header + 2, "| 2027-01-01 | abc123 | 12.1 | 1 | pass | fine |")
    return "\n".join(lines) + "\n"


CONTROLS: dict[str, tuple[Callable[[str], str], str]] = {
    "missing item": (lambda t: _without_item(t, 7), "item 7"),
    "checked box": (lambda t: _in_item(t, 4, "- [ ]", "- [x]"), "item 4"),
    "missing header sentence": (
        lambda t: _sub(t, "never block", "sometimes block"),
        "header",
    ),
    "data row in Results": (_with_result_row, "Results"),
    "missing Expected": (lambda t: _in_item(t, 9, "Expected:", "Result:"), "item 9"),
    "empty Expected": (
        lambda t: re.sub(r"(?m)^(\s*Expected:).*$", r"\1", t, count=1),
        "item 1",
    ),
    "missing failure note": (
        lambda t: _in_item(t, 2, "If not, note:", "Also:"),
        "item 2",
    ),
    "no numbered steps": (lambda t: _without_steps(t, 6), "item 6"),
    "missing availability": (
        lambda t: _in_item(t, 5, "Available from:", "When:"),
        "item 5",
    ),
    "save and reload too early": (
        lambda t: _in_item(t, 7, "milestone", "checkpoint A"),
        "item 7",
    ),
    "CPU line without the rate": (
        lambda t: _in_item(t, 10, "48 kHz", "the usual rate"),
        "item 10",
    ),
    "octave trap": (lambda t: _in_item(t, 3, "F0", "F1"), "item 3"),
    "known behaviour dropped": (
        lambda t: _sub(t, "1.6 ms", "a little"),
        "Known behaviour",
    ),
    "em dash": (lambda t: t + "a \u2014 b\n", "em-dash"),
    "user folder path": (lambda t: t + "see $HOME\\Downloads\n", "path:"),
    "repo script path": (lambda t: t + "run scripts/install_vst3.ps1\n", "path:"),
    "too long": (lambda t: t + "filler\n" * MAX_LINES, "length"),
}


@pytest.mark.parametrize("control", CONTROLS)
def test_controls_name_the_planted_defect(control: str, tmp_path: Path) -> None:
    plant, named = CONTROLS[control]
    original = _read(CHECKLIST)
    for_joan = _read(FOR_JOAN)
    assert check_all(original, for_joan) == []
    copy = tmp_path / CHECKLIST.name
    copy.write_text(plant(original), encoding="utf-8", newline="\n")
    problems = check_all(copy.read_text(encoding="utf-8"), for_joan)
    assert problems, f"the planted defect {control!r} was not found"
    assert all(named in problem for problem in problems), problems


def test_controls_find_a_missing_link_in_for_joan() -> None:
    text = _read(CHECKLIST)
    original = _read(FOR_JOAN)
    assert CHECKLIST.name in original
    for_joan = original.replace(CHECKLIST.name, "elsewhere.md")
    problems = check_all(text, for_joan)
    assert len(problems) == 1 and "FOR_JOAN" in problems[0], problems
