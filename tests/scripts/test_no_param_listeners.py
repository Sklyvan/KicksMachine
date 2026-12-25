"""P5-PAR-001 row 2: host values are read once per block, never through listeners.

Text checks of the sources (comments and literals removed), with a planted line of each kind to
show every rule can fail. Repository-relative paths only; no compiler, no network.
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
_spec = importlib.util.spec_from_file_location(
    "check_plugin_glue", REPO / "scripts" / "check_plugin_glue.py"
)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)

SUFFIXES = glue.SUFFIXES
LISTENERS = [
    re.compile(r"\baddParameterListener\b"),
    re.compile(r"\bAudioProcessorValueTreeState\s*::\s*Listener\b"),
    re.compile(r"\bparameterChanged\b"),
]
JUCE = re.compile(r"\bjuce\s*::")
PER_PARAMETER_READ = re.compile(r"\b(?:getRawParameterValue|getParameters?)\b")
PROCESS_BLOCK = glue.PROCESS_BLOCK


def violations(root: Path) -> list[str]:
    found: list[str] = []
    for part, rules in (
        ("engine", [*LISTENERS, JUCE]),
        ("dsp", [*LISTENERS, JUCE]),
        ("plugin", LISTENERS),
    ):
        for path in sorted((root / "plugin" / "Source" / part).rglob("*")):
            if path.suffix not in SUFFIXES:
                continue
            code = glue.code_only(path.read_text(encoding="utf-8", errors="replace"))
            found += [
                f"{path.name}: {rule.pattern}" for rule in rules if rule.search(code)
            ]
            if part == "plugin":
                for _, _, body in glue.function_bodies(
                    code, PROCESS_BLOCK
                ) + glue.function_bodies(code, glue.BLOCK_PARTS):
                    found += [
                        f"{path.name}: {m.group(0)} inside processBlock"
                        for m in PER_PARAMETER_READ.finditer(body)
                    ]
    return found


def plant(root: Path, part: str, text: str) -> Path:
    directory = root / "plugin" / "Source" / part
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "Planted.cpp").write_text(text, encoding="utf-8")
    return root


BODY = "void P::processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) {{ if (b.getNumSamples()) {{ {} }} }}\n"


@pytest.mark.parametrize(
    "part, text",
    [
        ("engine", "void f() { state.addParameterListener(id, this); }"),
        ("dsp", "struct L : juce::AudioProcessorValueTreeState::Listener {};"),
        (
            "plugin",
            "struct L : private juce::AudioProcessorValueTreeState::Listener {};",
        ),
        ("plugin", "void P::parameterChanged(const juce::String&, float) {}"),
        ("plugin", "P::P() { state_.addParameterListener(id, this); }"),
        ("engine", "float gain(juce::AudioBuffer<float>&);"),
        ("dsp", "using juce::jlimit;"),
        ("plugin", BODY.format('auto* v = state_.getRawParameterValue("tail.level");')),
        ("plugin", BODY.format('auto* p = state_.getParameter("tail.level");')),
        ("plugin", BODY.format("for (auto* p : getParameters()) {}")),
        *(
            (
                "plugin",
                f"void P::{part}(const juce::MidiBuffer& m) KM_REALTIME {{ getParameters(); }}",
            )
            for part in ("playLive", "playOffline", "readInput", "copyToAllChannels")
        ),
    ],
)
def test_each_planted_kind_fails(tmp_path: Path, part: str, text: str) -> None:
    assert violations(plant(tmp_path, part, text))


def test_reads_outside_process_block_and_comments_pass(tmp_path: Path) -> None:
    text = (
        'P::P() { cached_[0] = state_.getRawParameterValue("a"); } // addParameterListener\n'
        + BODY.format("values_[0] = cached_[0]->load(); /* getParameter */")
    )
    assert violations(plant(tmp_path, "plugin", text)) == []


def test_the_repository_has_no_listeners() -> None:
    assert violations(REPO) == []


def test_the_glue_caches_the_values_once_and_hands_them_to_the_facade() -> None:
    """Without this the checks above pass on a processor that reads no parameter at all."""
    engine = REPO / "plugin" / "Source" / "engine"
    assert (engine / "HostParams.h").is_file()
    assert (engine / "KickEngine.h").is_file()
    code = "".join(
        glue.code_only(p.read_text(encoding="utf-8")) for p in glue.glue_files(REPO)
    )
    assert "hostParams" in code
    assert "getRawParameterValue" in code
    bodies = [
        body
        for _, parameters, body in glue.function_bodies(code, PROCESS_BLOCK)
        if "MidiBuffer" in parameters
    ]
    assert len(bodies) == 1
    # It hands the block to playLive() or playOffline() (P4-CCH-009). Each reads the input, then calls the loader.
    for part, call in (
        ("playLive", "processBlock"),
        ("playOffline", "processBlockOffline"),
    ):
        assert re.search(rf"\b{part}\s*\(", bodies[0])
        ((_, _, body),) = glue.function_bodies(
            code, re.compile(rf"::{part}\s*\(([^;{{}}()]*)\)[^;{{}}()]*\{{")
        )
        assert re.search(rf"\breadInput\s*\(.*(?:\.|->)\s*{call}\s*\(", body, re.DOTALL)
    ((_, _, read),) = glue.function_bodies(
        code, re.compile(r"::readInput\s*\(([^;{}()]*)\)[^;{}()]*\{")
    )
    assert re.search(r"(?:\.|->)\s*load\s*\(", read)
