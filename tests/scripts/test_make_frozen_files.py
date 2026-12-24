"""P5-PAR-005 rows 1 and 3: the generator of the frozen files gives the same bytes everywhere, and what it
gives is a hard case: every parameter off its default, on its grid and inside its range."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from decimal import Decimal
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
GOLDEN = REPO / "tests" / "golden"
SCHEMA = GOLDEN / "param_schema_v2.json"
_spec = importlib.util.spec_from_file_location(
    "make_frozen_files", REPO / "scripts" / "make_frozen_files.py"
)
assert _spec and _spec.loader
maker = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(maker)

# What the evaluator checks before the files go into the repository (D-554).
SHA256 = {
    maker.STATE: "6dbf10cdd5f39d4770c5a7028c5584b2071f4fd42348b412462a1cf049ac0721",
    maker.EXPECTED: "e9f08f994837be17b15de41a4e399f0bfa6cd3367916404b203120795583c3b5",
    maker.HOST: "064caf0152ec75701b36e38b0e459a015c7cf117f99067a5a4ab4df7af283ea6",
}


@pytest.fixture(scope="module")
def schema() -> dict:
    return json.loads(SCHEMA.read_text(encoding="utf-8"))


@pytest.fixture(scope="module")
def files(schema: dict) -> dict[str, bytes]:
    return maker.make(schema)


def test_the_bytes_are_the_agreed_ones(files: dict[str, bytes]) -> None:
    assert {n: hashlib.sha256(c).hexdigest() for n, c in files.items()} == SHA256


def test_a_committed_file_has_these_bytes(files: dict[str, bytes]) -> None:
    """That they are there at all is what the C++ cases and plugin_probe fail for."""
    for name, content in files.items():
        if (GOLDEN / name).exists():
            assert (GOLDEN / name).read_bytes() == content


def test_every_parameter_is_moved_on_its_grid(
    schema: dict, files: dict[str, bytes]
) -> None:
    expected = json.loads(files[maker.EXPECTED])
    params = json.loads(files[maker.STATE])["preset"]["params"]
    assert list(expected) == list(params) == [p["key"] for p in schema["params"]]
    assert len(expected) == 580
    for p in schema["params"]:
        value = Decimal(str(expected[p["key"]]))
        assert value != Decimal(str(p["default"])), p["key"]
        assert Decimal(str(p["min"])) <= value <= Decimal(str(p["max"])), p["key"]
        assert value % Decimal(str(p["step"])) == 0, p["key"]
        if p["type"] == "choice":
            assert p["choices"][int(value)] == params[p["key"]]


def test_the_state_has_all_macros_and_both_curves(files: dict[str, bytes]) -> None:
    state = json.loads(files[maker.STATE])
    assert [len(m["targets"]) for m in state["preset"]["macros"]] == [*range(1, 9)]
    assert {k: len(c) for k, c in state["preset"]["curves"].items()} == maker.CURVES
    for key, before in state["moved"].items():
        assert before != state["preset"]["params"][key]


def test_the_host_list(schema: dict, files: dict[str, bytes]) -> None:
    listed = json.loads(files[maker.HOST])["parameters"]
    assert len(listed) == 208
    by_id = {p["id"]: p for p in listed}
    assert by_id["macro1"] == {
        "id": "macro1",
        "versionHint": 1,
        "type": "float",
        "min": 0,
        "max": 1,
        "steps": 0,
    }
    for p in schema["params"]:
        assert (p["key"] in by_id) == p["automatable"]
        if p["automatable"] and p["type"] == "choice":
            assert by_id[p["key"]]["steps"] == len(p["choices"])


def test_it_never_overwrites(tmp_path: Path) -> None:
    args = ["--schema", str(SCHEMA), "--out", str(tmp_path)]
    assert maker.main(args) == 0
    (tmp_path / maker.HOST).write_bytes(b"mine")
    (tmp_path / maker.STATE).unlink()
    assert maker.main(args) == 1
    assert (tmp_path / maker.HOST).read_bytes() == b"mine"
    assert not (tmp_path / maker.STATE).exists()


def test_another_schema_is_refused(schema: dict) -> None:
    with pytest.raises(ValueError):
        maker.make({**schema, "schema_version": 3})
