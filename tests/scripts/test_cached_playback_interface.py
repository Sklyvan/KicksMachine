"""What no sound test can see of cached playback (docs/contracts/P4-CCH-003.md, Amendment 1 and 2).

Text checks. The gate between the audio and the message thread is two flags, each thread setting its own
and then reading the other's; x86 hides an order weaker than sequential consistency. And the worker
renders the cacheable product: a lower or higher ceiling, or a render with the playback gain already
applied, would be played a second time with that gain. Pinned: the file names, the names enter and
close, noexcept and KM_REALTIME on enter, and the spelling std::memory_order_seq_cst.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
ENGINE = REPO / "plugin" / "Source" / "engine"
_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)

SEQ_CST = "std::memory_order_seq_cst"
STORE = r"(?:\.|->)\s*(?:store|exchange|fetch_add|fetch_sub|fetch_or|fetch_and|test_and_set)\s*\("
LOAD = r"(?:\.|->)\s*(?:load|test)\s*\("


def code(name: str) -> str:
    path = ENGINE / name
    assert path.is_file(), f"plugin/Source/engine/{name} does not exist"
    return glue.code_only(path.read_text(encoding="utf-8"))


def closing(source: str, opening: int, pair: str) -> int:
    """Index of the bracket that closes the one at `opening`."""
    depth = 0
    for i in range(opening, len(source)):
        depth += {pair[0]: 1, pair[1]: -1}.get(source[i], 0)
        if depth == 0:
            return i
    raise AssertionError("unbalanced brackets")


def definition(source: str, function: str) -> tuple[str, str]:
    """(qualifiers between the parameter list and the body, body) of a definition."""
    found = []
    for match in re.finditer(rf"\b{function}\s*\(", source):
        after = closing(source, match.end() - 1, "()") + 1
        head = re.match(r"[^;{}()=]*\{", source[after:])
        if head:
            opening = after + head.end() - 1
            body = source[opening + 1 : closing(source, opening, "{}")]
            found.append((head.group(0)[:-1], body))
    assert len(found) == 1, f"one definition of {function}() in CallbackGate.h"
    return found[0]


def arguments(body: str, operation: str) -> list[str]:
    """The argument list of every call of the atomic operations in `operation`, in order."""
    return [
        body[m.end() : closing(body, m.end() - 1, "()")]
        for m in re.finditer(operation, body)
    ]


@pytest.mark.parametrize("function", ["enter", "close"])
def test_the_gate_sets_its_flag_sequentially_consistent(function: str) -> None:
    _, body = definition(code("CallbackGate.h"), function)
    stores = arguments(body, STORE)
    assert stores, f"{function}() sets no flag"
    # The first write is the flag the other thread looks at; a later one (stepping back) is free.
    assert SEQ_CST in stores[0], f"{function}() sets its flag without {SEQ_CST}"


@pytest.mark.parametrize("function", ["enter", "close"])
def test_the_gate_reads_the_other_flag_sequentially_consistent(function: str) -> None:
    _, body = definition(code("CallbackGate.h"), function)
    loads = arguments(body, LOAD)
    assert loads, f"{function}() does not load the other flag"
    for load in loads:
        assert SEQ_CST in load, f"{function}() loads a flag without {SEQ_CST}"


def test_enter_is_realtime_and_never_waits() -> None:
    qualifiers, body = definition(code("CallbackGate.h"), "enter")
    assert re.search(r"\bnoexcept\b", qualifiers), "enter() is noexcept"
    assert re.search(r"\bKM_REALTIME\b", qualifiers), "enter() is KM_REALTIME"
    waits = re.findall(
        r"\b(?:while|for|do|goto|wait\w*|sleep\w*|yield|lock\w*|mutex|acquire|join|spin\w*)\b",
        body,
    )
    assert not waits, f"enter() waits or loops: {waits}"


def test_the_worker_renders_the_cacheable_product() -> None:
    source = code("InstanceRenders.cpp")
    assert re.search(r"(?:\.|->)\s*render\s*\(", source), "no call of render()"
    assert not re.search(r"\bceilingDb\s*(?:=(?!=)|\{)", source), (
        "the ceiling is the default one"
    )
    assert not re.search(
        r"\bapplyPlaybackGain\s*(?:=(?!=)\s*|\{\s*)(?!false\b)", source
    ), "an entry carries no playback gain"
    assert not re.search(r"\bRenderOptions\s*(?:\w+\s*)?[({]\s*[^\s.)}]", source), (
        "RenderOptions built by position would hide the ceiling or the gain"
    )
