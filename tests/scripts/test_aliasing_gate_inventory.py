"""P3-DSP-026: every nonlinear block has its own aliasing gate case.

Static check: the shape types declared in the DSP headers and in the engine's shaper type list, and
the other nonlinear blocks of the contract, each appear in a TEST_CASE named "aliasing gate: <block>"
in tests/unit/test_aliasing_gate_blocks.cpp. A new shape type without a gate fails here. No compiler,
no network, repository-relative paths only.
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
GATES = REPO / "tests" / "unit" / "test_aliasing_gate_blocks.cpp"
DSP = REPO / "plugin" / "Source" / "dsp"
LAYER_GRAPH = REPO / "plugin" / "Source" / "engine" / "LayerGraph.cpp"

# Nonlinear blocks that are not a shape type: case name to a token its body must use.
OTHER_BLOCKS = {
    "drawn curve": "DrawnShaperStage",
    "DistortedReverb loop": "DistortedReverb",
    "GatedReverb tail shaper": "GatedReverb",
    "reprocess passes": "Passes",
    "voice bus clipper": "setClip",
}
GATE_CALL = re.compile(r"\bgate(?:Block|Stage|Shape)\b")
CASE = re.compile(r'TEST_CASE\(\s*"([^"]*)"')


def strip_comments(text: str) -> str:
    return re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.DOTALL)


def gate_cases(source: str) -> dict[str, str]:
    """Case name (without the "aliasing gate: " prefix) to the case body."""
    source = strip_comments(source)
    found = list(CASE.finditer(source))
    cases = {}
    for i, m in enumerate(found):
        end = found[i + 1].start() if i + 1 < len(found) else len(source)
        if m.group(1).startswith("aliasing gate: "):
            cases[m.group(1).removeprefix("aliasing gate: ")] = source[m.end() : end]
    return cases


def shape_types() -> set[str]:
    """Shape types of the DSP headers plus the engine's shaper type tuple."""
    names: set[str] = set()
    shapers = strip_comments((DSP / "Shapers.h").read_text(encoding="utf-8"))
    block = re.search(r"namespace shape\s*\{(.*?)\n\}", shapers, re.DOTALL)
    assert block, "namespace shape not found in Shapers.h"
    names.update(re.findall(r"^struct (\w+)", block.group(1), re.MULTILINE))
    waveshapers = strip_comments((DSP / "Waveshapers.h").read_text(encoding="utf-8"))
    names.update(re.findall(r"^struct (\w+)", waveshapers, re.MULTILINE))
    graph = strip_comments(LAYER_GRAPH.read_text(encoding="utf-8"))
    tup = re.search(r"using ShaperTypes\s*=\s*std::tuple<(.*?)>;", graph, re.DOTALL)
    assert tup, "ShaperTypes not found in LayerGraph.cpp"
    names.update(t.rsplit("::", 1)[-1].strip() for t in tup.group(1).split(","))
    return names


def missing_blocks(source: str, types: set[str]) -> list[str]:
    cases = gate_cases(source)
    gating = {name: body for name, body in cases.items() if GATE_CALL.search(body)}
    missing = [
        f"shape::{t}"
        for t in sorted(types)
        if not any(re.search(rf"\bshape::{t}\b", body) for body in gating.values())
    ]
    missing += [
        name
        for name, token in OTHER_BLOCKS.items()
        if not any(n.startswith(name) and token in body for n, body in gating.items())
    ]
    return missing


def source() -> str:
    assert GATES.is_file(), f"{GATES.relative_to(REPO)} is missing"
    return GATES.read_text(encoding="utf-8")


def test_the_inventory_sees_the_shape_types() -> None:
    types = shape_types()
    assert {"HardClip", "Tanh", "Atan", "Algebraic", "Bitcrusher"} <= types
    assert len(types) >= 13


def test_every_nonlinear_block_has_a_gate_case() -> None:
    assert missing_blocks(source(), shape_types()) == []


@pytest.mark.parametrize(
    ("removed", "expected"),
    [
        ("shape::Tanh", "shape::Tanh"),
        ("aliasing gate: DistortedReverb loop", "DistortedReverb loop"),
        ("aliasing gate: voice bus clipper", "voice bus clipper"),
    ],
)
def test_control_a_removed_case_is_reported(removed: str, expected: str) -> None:
    text = source()
    assert removed in text
    assert expected in missing_blocks(text.replace(removed, "gone"), shape_types())


def test_control_a_new_shape_type_without_a_case_is_reported() -> None:
    assert "shape::Fuzz" in missing_blocks(source(), shape_types() | {"Fuzz"})
