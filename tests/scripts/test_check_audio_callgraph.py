"""P5-PLG-009 rows 8 to 10: the call graph check, on planted trees and on changed copies of the repository."""

from __future__ import annotations

import importlib.util
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_audio_callgraph.py"

_spec = importlib.util.spec_from_file_location("check_audio_callgraph", SCRIPT)
assert _spec and _spec.loader
graph = importlib.util.module_from_spec(_spec)
sys.modules["check_audio_callgraph"] = graph
_spec.loader.exec_module(graph)

HEADER = """#pragma once
#include "plugin/Meter.h"
#define KM_TELL(x) repaint()
#define KM_QUIET(x) ((void)(x))
class P final : public juce::AudioProcessor, private juce::AsyncUpdater {
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void helper() noexcept;
    void deeper() { %(deeper)s }
    juce::AudioProcessorEditor* createEditor() override { getActiveEditor(); repaint(); return nullptr; }
    void setStateInformation(const void*, int) override { triggerAsyncUpdate(); }
};
"""
SOURCE = """#include "plugin/Processor.h"
P::P() : meter_(1), other_{2} { startTimerHz(30); }
void P::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    // repaint() would be wrong here
    KM_QUIET("triggerAsyncUpdate() in a string, and a quote: \\" DBG");
    const char c = '"';
    %(block)s
    meter_.push(1.0f);
}
void P::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { %(bypassed)s }
void P::helper() noexcept { %(helper)s }
"""
METER = """#pragma once
struct Meter {
    void push(float v) noexcept;
    void show() { repaint(); }
};
"""
METER_SOURCE = """#include "plugin/Meter.h"
void Meter::push(float v) noexcept { %(meter)s }
"""
PLACES = ("block", "bypassed", "helper", "deeper", "meter")


def plant(root: Path, **code: str) -> Path:
    parts = dict.fromkeys(PLACES, "") | code
    directory = root / "plugin" / "Source" / "plugin"
    directory.mkdir(parents=True, exist_ok=True)
    for name, text in {
        "Processor.h": HEADER,
        "Processor.cpp": SOURCE,
        "Meter.h": METER,
        "Meter.cpp": METER_SOURCE,
    }.items():
        (directory / name).write_text(text % parts, encoding="utf-8")
    return root


def violations(root: Path) -> list[str]:
    return graph.check(root)[0]


def test_a_clean_tree_passes(tmp_path: Path) -> None:
    assert violations(plant(tmp_path)) == []


@pytest.mark.parametrize(
    "code",
    [
        {"block": "repaint();"},
        {"bypassed": "repaint();"},
        {"block": "helper();", "helper": "repaint();"},
        {"block": "helper();", "helper": "deeper();", "deeper": "repaint();"},
        {"block": "const auto f = [this] { repaint(); }; f();"},
        {
            "block": "std::for_each(a, b, std::bind(&P::helper, this));",
            "helper": "repaint();",
        },
        {"meter": "repaint();"},
        {"block": "meter_.show();"},
        {"block": "KM_TELL(1);"},
        {"block": "this->triggerAsyncUpdate();"},
        {"block": "trigger\\\nAsyncUpdate();"},
        {"block": "triggerAsyncUpdate\n        ();"},
        {"block": "juce::MessageManager\n        ::callAsync([] {});"},
        {"block": "if (auto* e = getActiveEditor()) e->show();"},
    ],
)
def test_each_way_to_hide_a_call_is_found(tmp_path: Path, code: dict) -> None:
    assert violations(plant(tmp_path, **code)), code


@pytest.mark.parametrize(
    "line",
    [
        "sendChangeMessage();",
        "postMessage(m);",
        "updateHostDisplay();",
        "setLatencySamples(3);",
        "suspendProcessing(true);",
        "parameter->setValueNotifyingHost(0.5f);",
        "startTimer(10);",
        "const juce::ScopedLock lock(getCallbackLock());",
        "juce::CriticalSection section;",
        "const juce::SpinLock::ScopedLockType lock(spin_);",
        "std::mutex m;",
        "std :: lock_guard lock(m);",
        "event_.notify_one();",
        "event_.signal(); juce::WaitableEvent e;",
        "DBG(buffer.getNumSamples());",
        "juce::Logger::writeToLog(name);",
        "std::printf(x);",
        "std::fputs(x, stderr);",
        "std::cout << 1;",
        "std::this_thread::sleep_for(a);",
    ],
)
def test_each_forbidden_name_fails(tmp_path: Path, line: str) -> None:
    for place in ("block", "bypassed", "meter"):
        assert violations(plant(tmp_path, **{place: line})), (place, line)
    assert violations(plant(tmp_path, helper=line)) == [], (
        "nothing on the audio thread calls the helper"
    )


def test_a_broadcaster_fails(tmp_path: Path) -> None:
    root = plant(tmp_path)
    header = root / "plugin" / "Source" / "plugin" / "Processor.h"
    text = header.read_text(encoding="utf-8")
    header.write_text(
        text.replace("private juce::AsyncUpdater", "private juce::ChangeBroadcaster"),
        encoding="utf-8",
    )
    assert any("ChangeBroadcaster" in v for v in violations(root))


def test_an_empty_tree_does_not_pass(tmp_path: Path) -> None:
    assert violations(tmp_path)


def test_the_repository_passes_and_its_graph_reaches_the_dsp() -> None:
    found, functions = graph.check(REPO)
    assert found == []
    names = {f"{Path(f.where.rsplit(':', 1)[0]).name}:{f.name}" for f in functions}
    for expected in (
        "KickEngine.cpp:processBlock",
        "InstanceRenders.cpp:beginBlock",
        "KickVoice.cpp:noteOnSlot",
        "RenderCache.cpp:insert",
        "InstanceRenders.cpp:request",
        "PresetLoader.cpp:processBlock",
    ):
        assert expected in names, sorted(names)
    assert any("/dsp/" in f.where for f in functions)


@pytest.fixture(scope="module")
def copied(tmp_path_factory: pytest.TempPathFactory) -> Path:
    root = tmp_path_factory.mktemp("repo")
    shutil.copytree(REPO / "plugin" / "Source", root / "plugin" / "Source")
    return root


@pytest.mark.parametrize(
    "file, function, line",
    [
        ("plugin/PluginProcessor.cpp", "processBlock", "triggerAsyncUpdate();"),
        ("plugin/PluginProcessor.cpp", "processBlockBypassed", "updateHostDisplay();"),
        ("engine/KickEngine.cpp", "playBlock", "renders_.start();"),
        ("engine/KickEngine.cpp", "playBlock", "std::lock_guard lock(mutex_);"),
        ("engine/KickEngine.cpp", "reset", "cv_.notify_one();"),
        ("engine/InstanceRenders.cpp", "request", "executor_->stop(*this);"),
        ("engine/InstanceRenders.cpp", "request", "::SetEvent(event_);"),
        ("engine/InstanceRenders.cpp", "request", "::syscall(SYS_futex, &word_);"),
        ("engine/KickVoice.cpp", "noteOnSlot", "std::printf(text);"),
    ],
)
def test_a_wake_up_or_a_lock_in_the_real_code_is_found(
    copied: Path, file: str, function: str, line: str
) -> None:
    path = copied / "plugin" / "Source" / file
    text = path.read_text(encoding="utf-8")
    found = [m for m in re.finditer(rf"\b{function}\s*\([^;{{}}]*\)[^;{{}}]*\{{", text)]
    assert found, (file, function)
    end = found[0].end()
    try:
        path.write_text(f"{text[:end]} {line} {text[end:]}", encoding="utf-8")
        assert violations(copied), (file, function, line)
    finally:
        path.write_text(text, encoding="utf-8")


def test_exit_codes_and_the_test_script(tmp_path: Path) -> None:
    def run(root: Path) -> tuple[int, str]:
        done = subprocess.run(
            [sys.executable, str(SCRIPT), "--root", str(root)],
            capture_output=True,
            text=True,
            timeout=120,
            check=False,
        )
        return done.returncode, done.stdout + done.stderr

    assert run(REPO)[0] == 0
    code, out = run(plant(tmp_path, block="repaint();"))
    assert code == 1 and "FAILED" in out and "repaint" in out
    text = (REPO / "scripts" / "test.ps1").read_text(encoding="utf-8")
    assert "check_audio_callgraph.py" in text and "$failed += 'audio_callgraph'" in text


@pytest.mark.parametrize("function", ["processBlock", "processBlockBypassed", "reset"])
def test_the_audio_callbacks_carry_the_real_time_mark(function: str) -> None:
    header = graph.code_only(
        (REPO / "plugin/Source/plugin/PluginProcessor.h").read_text(encoding="utf-8")
    )
    assert re.search(rf"\b{function}\s*\([^;{{}}]*\)\s*KM_REALTIME\b", header)
