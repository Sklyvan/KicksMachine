"""P5-PAR-006 row 11: the validator and the schema take the field "mode" and the format name
"kicksmachine.preset.2", and refuse the field under the old name (docs/contracts/P5-PAR-006.md)."""

from __future__ import annotations

import copy
import json
from pathlib import Path
from typing import Any

import pytest
from preset_oracle import SCHEMA_FILE, base, macro, validate

OLD = "kicksmachine.preset"
ADDING = "kicksmachine.preset.2"


def preset(name: str, *modes: Any) -> dict[str, Any]:
    """One macro with one target per entry of `modes`; None leaves the field out."""
    doc = base()
    doc["format"] = name
    doc["macros"] = [macro(targets=len(modes))]
    for target, mode in zip(doc["macros"][0]["targets"], modes):
        if mode is not None:
            target["mode"] = mode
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


def assert_refused(tmp_path: Path, doc: dict[str, Any], schema_too: bool = True) -> str:
    code, out = validate(tmp_path, doc)
    assert code == 1, f"exit {code}: {out[:400]}"
    assert out.strip()
    if schema_too:
        assert not schema_takes(doc)
    return out


@pytest.mark.parametrize(
    "modes", [("add",), ("add", None, "set"), (None, "add"), ("add",) * 8]
)
def test_the_field_is_taken_under_the_new_name(
    tmp_path: Path, modes: tuple[Any, ...]
) -> None:
    assert_taken(tmp_path, preset(ADDING, *modes))


def test_the_new_name_without_an_adding_mapping_is_taken(tmp_path: Path) -> None:
    assert_taken(tmp_path, preset(ADDING, None, None))


@pytest.mark.parametrize("mode", ["add", "set"])
def test_the_field_is_refused_under_the_old_name(tmp_path: Path, mode: str) -> None:
    assert_taken(tmp_path, preset(ADDING, mode))  # so it is the name that is refused
    assert_taken(tmp_path, preset(OLD, None))
    assert_refused(tmp_path, preset(OLD, mode))
    # Also when only the last target of the last macro holds it.
    doc = preset(OLD, None)
    doc["macros"].append(copy.deepcopy(preset(OLD, None, None, mode)["macros"][0]))
    doc["macros"][1]["name"] = "Late"
    assert_refused(tmp_path, doc)


@pytest.mark.parametrize(
    "mode", ["Add", "ADD", "add ", "sub", "", 1, True, None, []]
)
def test_a_wrong_mode_is_refused(tmp_path: Path, mode: Any) -> None:
    assert_taken(tmp_path, preset(ADDING, "add"))
    doc = preset(ADDING, "add")
    doc["macros"][0]["targets"][0]["mode"] = mode
    assert_refused(tmp_path, doc)


@pytest.mark.parametrize(
    "name", ["kicksmachine.preset.3", "kicksmachine.preset.22", "kicksmachine.preset."]
)
def test_an_unknown_newer_name_is_refused(tmp_path: Path, name: str) -> None:
    assert_taken(tmp_path, preset(ADDING, "add"))
    assert_refused(tmp_path, preset(name, "add"))
    assert_refused(tmp_path, preset(name, None))


@pytest.mark.parametrize("end", ["from", "to"])
def test_an_adding_mapping_stays_inside_the_range(tmp_path: Path, end: str) -> None:
    doc = preset(ADDING, "add")
    assert_taken(tmp_path, doc)
    doc["macros"][0]["targets"][0][end] = 1.0e9
    out = assert_refused(tmp_path, doc, schema_too=False)  # ranges are the script's
    assert f"/macros/0/targets/0/{end}" in out
