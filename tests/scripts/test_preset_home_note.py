"""P5-PAR-006 rows 11 and 16 (D-710): metadata.home_note in the validator and the schema, and the bundled
presets against the table of plugin/presets/README.md (docs/contracts/P5-PAR-006.md)."""

from __future__ import annotations

import json
import re
from pathlib import Path
from typing import Any

import pytest
from preset_oracle import PLUGIN_PRESETS, SCHEMA_FILE, base, validate


def preset(note: Any, name: str | None = None) -> dict[str, Any]:
    doc = base()
    doc["metadata"]["home_note"] = note
    if name is not None:
        doc["format"] = name
    return doc


def schema_takes(doc: dict[str, Any]) -> bool:
    from jsonschema import Draft202012Validator

    schema = json.loads(SCHEMA_FILE.read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    return bool(Draft202012Validator(schema).is_valid(doc))


def assert_taken(tmp_path: Path, doc: dict[str, Any]) -> None:
    code, out = validate(tmp_path, doc)
    assert code == 0, out[:600]
    assert not out.strip(), out[:300]
    assert schema_takes(doc)


@pytest.mark.parametrize("note", [0, 28, 29, 30, 127])
def test_a_home_note_is_taken(tmp_path: Path, note: int) -> None:
    assert_taken(tmp_path, preset(note))  # under the old format name
    assert_taken(tmp_path, preset(note, "kicksmachine.preset.2"))


@pytest.mark.parametrize(
    "note", [-1, 128, 1000, 1.0e300, 29.5, "29", "F1", "", None, True, [], [29], {}]
)
def test_anything_else_is_refused(tmp_path: Path, note: Any) -> None:
    assert_taken(tmp_path, preset(29))  # so it is the value that is refused
    doc = preset(note)
    code, out = validate(tmp_path, doc)
    assert code == 1, f"exit {code}: {out[:400]}"
    assert "/metadata/home_note" in out
    assert not schema_takes(doc)


def test_the_field_stands_in_metadata_only(tmp_path: Path) -> None:
    assert_taken(tmp_path, preset(29))
    doc = base()
    doc["home_note"] = 29
    assert validate(tmp_path, doc)[0] == 1


# ---- Row 16 ----

SEMITONES = {
    "C": 0,
    "C#": 1,
    "D": 2,
    "D#": 3,
    "E": 4,
    "F": 5,
    "F#": 6,
    "G": 7,
    "G#": 8,
    "A": 9,
    "A#": 10,
    "B": 11,
}


def midi_note(name: str) -> int:
    """The names of the README count C1 as note 24 (its F1 is 29, which the window calls F0)."""
    match = re.fullmatch(r"([A-G]#?)(\d)", name)
    assert match, f"not a note name: {name!r}"
    return 12 * (int(match.group(2)) + 1) + SEMITONES[match.group(1)]


def stated_home_notes() -> dict[str, int]:
    """Every row of every table of the README that has a column "Home"."""
    text = (PLUGIN_PRESETS / "README.md").read_text(encoding="utf-8")
    stated: dict[str, int] = {}
    column: int | None = None
    for line in text.splitlines():
        if not line.startswith("|"):
            column = None
            continue
        cells = [c.strip().strip("`") for c in line.strip("|").split("|")]
        if cells[0] == "Preset":
            column = cells.index("Home") if "Home" in cells else None
        elif column is not None and not set(cells[0]) <= {"-", ":"}:
            stated[cells[0]] = midi_note(cells[column])
    return stated


def test_the_bundled_presets_hold_the_home_notes_of_the_readme() -> None:
    stated = stated_home_notes()
    assert len(stated) >= 10, f"the table with the Home column was not read: {stated}"
    files = sorted(PLUGIN_PRESETS.glob("*.json"))
    assert set(stated) <= {p.stem for p in files}
    held: dict[str, int] = {}
    for path in files:
        metadata = json.loads(path.read_text(encoding="utf-8"))["metadata"]
        if "home_note" in metadata:
            held[path.stem] = metadata["home_note"]
            assert list(metadata)[-1] == "home_note", path.stem
    assert held == stated
