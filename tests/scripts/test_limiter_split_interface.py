"""The interface of the limiter split (docs/contracts/limiter-per-note.md, D-452, row 8).

Text checks. Two headers: the functions the contract adds exist, are noexcept, and those that run on
the audio thread are marked KM_REALTIME for RealtimeSanitizer. The engine sources: both stages are
called (with a clamped stage input no sound tells whether the stage on the sum is there), and the stage
on the sum has the ceiling of the contract and its two resets, for the same reason. Pinned: the
names, noexcept and KM_REALTIME. Not pinned: parameter and return types of the slot functions.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SOURCE = REPO / "plugin" / "Source"
_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)


def code(header: str) -> str:
    return glue.code_only((SOURCE / header).read_text(encoding="utf-8"))


@pytest.mark.parametrize(
    ("header", "function"),
    [
        ("dsp/TruePeak.h", "processSmoothingOnly"),
        ("dsp/TruePeak.h", "processVerificationOnly"),
        ("engine/KickVoice.h", "noteOnSlot"),
        ("engine/KickVoice.h", "processSlot"),
        ("engine/KickVoice.h", "releaseSlot"),
    ],
)
def test_audio_thread_functions_are_realtime(header: str, function: str) -> None:
    pattern = rf"\b{function}\s*\([^;{{]*\)\s*noexcept\s+KM_REALTIME\b"
    assert re.search(pattern, code(header)), (
        f"{header}: {function} noexcept KM_REALTIME"
    )


@pytest.mark.parametrize(
    ("header", "function"),
    [
        ("dsp/TruePeak.h", "smoothingLatencySamples"),
        ("engine/KickVoice.h", "slotActive"),
        ("engine/KickVoice.h", "slotPlaybackGain"),
    ],
)
def test_queries_are_noexcept(header: str, function: str) -> None:
    pattern = rf"\b{function}\s*\([^;{{]*\)\s*(?:const\s+)?noexcept\b"
    assert re.search(pattern, code(header)), f"{header}: {function} noexcept"


@pytest.mark.parametrize(
    "function", ["processSmoothingOnly", "processVerificationOnly"]
)
def test_the_engine_calls_both_stages(function: str) -> None:
    engine = "".join(
        glue.code_only(path.read_text(encoding="utf-8"))
        for path in sorted((SOURCE / "engine").glob("*.cpp"))
    )
    assert re.search(rf"(?:\.|->)\s*{function}\s*\(", engine), (
        f"the engine does not call {function}"
    )


def body(source: str, function: str) -> str:
    """The text between the braces of KickEngine::function."""
    match = re.search(rf"\bKickEngine::{function}\s*\([^;{{]*\)[^;{{]*(?=\{{)", source)
    assert match, f"no definition of KickEngine::{function}"
    return block(source, match.end())


def block(source: str, opening: int) -> str:
    depth = 0
    for i in range(opening, len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            return source[opening + 1 : i]
    raise AssertionError("unbalanced braces")


def sum_stage(source: str) -> str:
    """The member that runs processVerificationOnly."""
    names = set(re.findall(r"(\w+)\s*\.\s*processVerificationOnly\s*\(", source))
    assert len(names) == 1, f"one stage on the sum, found {sorted(names)}"
    return names.pop()


def test_the_stage_on_the_sum_has_the_ceiling() -> None:
    engine = code("engine/KickEngine.cpp")
    stage = sum_stage(engine)
    ceilings = re.findall(rf"\b{stage}\s*\.\s*setCeilingDb\s*\(([^)]*)\)", engine)
    assert [c.strip() for c in ceilings] == ["kCeilingDb"]
    assert re.search(rf"\b{stage}\s*\.\s*setCeilingDb\s*\(", body(engine, "prepare")), (
        "the ceiling is set in prepare()"
    )
    assert re.search(
        r"\bdouble\s+kCeilingDb\s*=\s*-0\.1\s*;", code("engine/KickEngine.h")
    ), "the ceiling is -0.1 dBTP"


def test_the_stage_on_the_sum_is_reset_by_reset() -> None:
    engine = code("engine/KickEngine.cpp")
    assert re.search(rf"\b{sum_stage(engine)}\s*\.\s*reset\s*\(", body(engine, "reset"))


def test_the_stage_on_the_sum_is_reset_by_a_note_that_finds_the_engine_idle() -> None:
    engine = code("engine/KickEngine.cpp")
    start = body(engine, "startNote")
    stage = sum_stage(engine)
    idle = re.search(r"\bif\s*\(\s*state_\s*==\s*State::Idle\s*\)\s*(?=\{)", start)
    assert idle, "startNote() has a branch for the idle engine"
    pattern = rf"\b{stage}\s*\.\s*reset\s*\("
    assert re.search(pattern, block(start, idle.end()))
    assert len(re.findall(pattern, start)) == 1, "and only there"
