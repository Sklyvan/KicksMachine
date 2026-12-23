"""The interface of the limiter split (docs/contracts/limiter-per-note.md, D-452, row 8).

Text checks. Two headers: the functions the contract adds exist, are noexcept, and those that run on
the audio thread are marked KM_REALTIME for RealtimeSanitizer. The engine sources: both stages are
called (with a clamped stage input no sound tells whether the stage on the sum is there). Pinned: the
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
