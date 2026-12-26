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
        "onPresetChanged();",
        "if (onPresetChanged) onPresetChanged();",
        "handleAsyncUpdate();",
        # Without the type in sight:
        "stateMutex_.lock();",
        "if (mutex_.try_lock()) {}",
        "getCallbackLock().enter();",
        "const juce::ScopedWriteLock w(l_);",
        "wake_.signal();",
        "event_->signal();",
        "ready_.wait(false);",
        "promise_.set_value();",
        "juce::Thread::sleep(1);",
        "std::ofstream out(path);",
        "parameters_.state.setProperty(a, b, nullptr);",
        "::ResetEvent(event_);",
        "WakeByAddressSingle(&word_);",
        "dispatch_semaphore_signal(s_);",
        "pthread_mutex_lock(&m_);",
        "os_unfair_lock_lock(&l_);",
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


def test_a_header_of_another_folder_does_not_stop_the_check(tmp_path: Path) -> None:
    root = plant(tmp_path)
    (root / "plugin" / "Source" / "ui").mkdir()
    (root / "plugin" / "Source" / "ui" / "Theme.h").write_text(
        "int colour();\n", encoding="utf-8"
    )
    source = root / "plugin" / "Source" / "plugin" / "Processor.cpp"
    source.write_text(
        '#include "ui/Theme.h"\n' + source.read_text(encoding="utf-8"), encoding="utf-8"
    )
    engine = root / "plugin" / "Source" / "engine"
    engine.mkdir()
    (engine / "A.h").write_text("inline void push() {}\n", encoding="utf-8")
    (engine / "B.h").write_text("inline void push() {}\n", encoding="utf-8")
    source.write_text(
        '#include "engine/A.h"\n' + source.read_text(encoding="utf-8"), encoding="utf-8"
    )
    assert violations(root) == []


def test_a_header_of_another_folder_is_read(tmp_path: Path) -> None:
    root = plant(tmp_path, block="showLevel();")
    (root / "plugin" / "Source" / "ui").mkdir()
    (root / "plugin" / "Source" / "ui" / "Level.h").write_text(
        "inline void showLevel() { triggerAsyncUpdate(); }\n", encoding="utf-8"
    )
    source = root / "plugin" / "Source" / "plugin" / "Processor.cpp"
    source.write_text(
        '#include "ui/Level.h"\n' + source.read_text(encoding="utf-8"), encoding="utf-8"
    )
    assert any("triggerAsyncUpdate" in v for v in violations(root))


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
        "Oversampler.cpp:upsample",
        "Oversampler.cpp:downsample",
        "AudioThreadGuard.cpp:AudioScope",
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
        ("plugin/PluginProcessor.cpp", "processBlock", "std::printf(text);"),
        ("plugin/PluginProcessor.cpp", "processBlock", "std::lock_guard l(mutex_);"),
        ("plugin/PluginProcessor.cpp", "playLive", "triggerAsyncUpdate();"),
        ("plugin/PluginProcessor.cpp", "playLive", "std::printf(text);"),
        ("plugin/PluginProcessor.cpp", "playLive", "std::lock_guard lock(mutex_);"),
        ("plugin/PluginProcessor.cpp", "readInput", "std::lock_guard lock(mutex_);"),
        ("engine/KickEngine.cpp", "playBlock", "renders_.start();"),
        ("engine/KickEngine.cpp", "playBlock", "std::lock_guard lock(mutex_);"),
        ("engine/KickEngine.cpp", "reset", "cv_.notify_one();"),
        ("engine/InstanceRenders.cpp", "request", "executor_->stop(*this);"),
        ("engine/InstanceRenders.cpp", "request", "::SetEvent(event_);"),
        ("engine/InstanceRenders.cpp", "request", "p.triggerAsyncUpdate();"),
        ("engine/InstanceRenders.cpp", "request", "::syscall(SYS_futex, &word_);"),
        ("engine/KickVoice.cpp", "noteOnSlot", "std::printf(text);"),
        # Not marked, with the name of a marked function:
        ("dsp/Oscillator.cpp", "reset", "const std::lock_guard lock(m);"),
        ("dsp/Oversampler.cpp", "process", "std::printf(text);"),
        ("engine/KickVoice.cpp", "dbToGain", "std::printf(text);"),
        # Called by a header only, defined in the source file of that header:
        ("dsp/Oversampler.cpp", "upsample", "std::printf(text);"),
        ("dsp/Oversampler.cpp", "downsample", "const std::lock_guard lock(m);"),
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


# Forms a violation can take in the engine: what the audio thread runs, and what is added to the header
# engine/WorkerWake.h or to a source file.
WAKE = "cv.notify_one();"
HIDDEN = {
    "destructor": (
        "const ScopedWake w(cv_);",
        "struct ScopedWake { ~ScopedWake() { %s } };",
    ),
    "destructor of a member type": (
        "const auto w = makeWake();",
        "inline ScopedWake makeWake(); struct ScopedWake { ~ScopedWake() { %s } }; inline ScopedWake makeWake() { return ScopedWake{}; }",
    ),
    "constructor": (
        "const Poke poke(cv_);",
        "struct Poke { explicit Poke(int& cv) : c(cv) { %s } int& c; };",
    ),
    "braces": (
        "const Poke poke{cv_};",
        "struct Poke { explicit Poke(int& cv) { %s } };",
    ),
    "call operator": (
        "waker_(1);",
        "struct Waker { void operator()(int) const { %s } };",
    ),
    "assignment": (
        "flag_ = 1;",
        "struct Flag { Flag& operator=(int) { %s return *this; } };",
    ),
    "conversion": (
        "const bool b = flag_;",
        "struct Flag { operator bool() const { %s return true; } };",
    ),
    "stream operator": (
        "flag_ << 1;",
        "struct Flag { Flag& operator<<(int) { %s return *this; } };",
    ),
    "requires clause": (
        "wakeAny(1);",
        "template <class T> void wakeAny(T) requires (sizeof(T) > 1) { %s }",
    ),
    "object macro": ("KM_WAKE_WORKER;", "\n#define KM_WAKE_WORKER %s\n"),
    "nested template": (
        "wakeFor<std::array<int, 2>>(cv_);",
        "template <class T> void wakeFor(int&) { %s }",
    ),
    "constructor outside its class": (
        "const Poke poke(cv_);",
        "struct Poke { explicit Poke(int& cv); }; inline Poke::Poke(int& cv) { %s }",
    ),
    "constructor in place": (
        "std::optional<Poke> p; p.emplace(cv_);",
        "struct Poke { explicit Poke(int& cv); }; inline Poke::Poke(int& cv) { %s }",
    ),
    "call operator beside a marked operator": (
        "waker_(1);",
        "struct Waker { int operator[](int i) const noexcept KM_REALTIME { return i; } void operator()(int) const { %s } };",
    ),
    "lambda at namespace scope": (
        "wakeNow(cv_);",
        "inline const auto wakeNow = [](int& cv) noexcept { %s };",
    ),
    "requires expression": (
        "wakeAny(1);",
        "template <class T> void wakeAny(T t) requires requires(T u) { u + 1; } { %s }",
    ),
    "function address": (
        "run_(&Waker::go);",
        "struct Waker { void go(); }; inline void Waker::go() { %s }",
    ),
}


@pytest.mark.parametrize(
    "form, include",
    [
        *((form, "engine/WorkerWake.h") for form in HIDDEN),
        ("braces", "../engine/WorkerWake.h"),
        ("braces", "WorkerWake.h"),
    ],
)
def test_each_form_in_the_engine_is_found(
    tmp_path: Path, copied: Path, form: str, include: str
) -> None:
    line, helper = HIDDEN[form]
    added = copied / "plugin" / "Source" / "engine" / "WorkerWake.h"
    path = copied / "plugin" / "Source" / "engine" / "KickEngine.cpp"
    text = path.read_text(encoding="utf-8")
    try:
        added.write_text(helper % WAKE, encoding="utf-8")
        path.write_text(
            f'#include "{include}"\n'
            + text.replace("KM_AUDIO_SCOPE;", f"KM_AUDIO_SCOPE; {line}", 1),
            encoding="utf-8",
        )
        assert any("notify_one" in v for v in violations(copied)), (form, include)
        added.write_text(helper % "", encoding="utf-8")
        assert violations(copied) == [], (form, "the control")
    finally:
        path.write_text(text, encoding="utf-8")
        added.unlink()


def test_a_forward_declared_function_and_an_alias_are_found(copied: Path) -> None:
    directory = copied / "plugin" / "Source" / "engine"
    path, other = directory / "KickEngine.cpp", directory / "Favourites.cpp"
    text, more = path.read_text(encoding="utf-8"), other.read_text(encoding="utf-8")
    try:
        path.write_text(
            "void pokeWorker();\n"
            + text.replace("KM_AUDIO_SCOPE;", "KM_AUDIO_SCOPE; pokeWorker();", 1),
            encoding="utf-8",
        )
        assert violations(copied) == []
        other.write_text(more + f"\nvoid pokeWorker() {{ {WAKE} }}\n", encoding="utf-8")
        assert any("notify_one" in v for v in violations(copied))
        other.write_text(more, encoding="utf-8")
        path.write_text(
            "using Guard = std::lock_guard<std::mutex>;\n"
            + text.replace("KM_AUDIO_SCOPE;", "KM_AUDIO_SCOPE; const Guard g(m_);", 1),
            encoding="utf-8",
        )
        assert any("Guard" in v for v in violations(copied))
    finally:
        path.write_text(text, encoding="utf-8")
        other.write_text(more, encoding="utf-8")


def test_a_forward_declared_function_in_a_namespace_is_found(copied: Path) -> None:
    directory = copied / "plugin" / "Source" / "engine"
    path, other = directory / "KickEngine.cpp", directory / "Favourites.cpp"
    text, more = path.read_text(encoding="utf-8"), other.read_text(encoding="utf-8")
    try:
        call = text.replace("KM_AUDIO_SCOPE;", "KM_AUDIO_SCOPE; wakeWorker();", 1)
        path.write_text(
            "namespace km::engine { void wakeWorker(); }\n" + call, encoding="utf-8"
        )
        other.write_text(
            more + f"\nvoid km::engine::wakeWorker() {{ {WAKE} }}\n", encoding="utf-8"
        )
        assert any("notify_one" in v for v in violations(copied))
        other.write_text(more, encoding="utf-8")
        names = "using Lock = std::lock_guard<std::mutex>;\nusing Guard = Lock;\n"
        path.write_text(
            names
            + text.replace("KM_AUDIO_SCOPE;", "KM_AUDIO_SCOPE; const Guard g(m_);", 1),
            encoding="utf-8",
        )
        assert any("Guard" in v for v in violations(copied))
    finally:
        path.write_text(text, encoding="utf-8")
        other.write_text(more, encoding="utf-8")


def test_the_glue_has_no_hidden_forms_either(tmp_path: Path) -> None:
    root = plant(tmp_path, block="const TellLater t(*this);")
    meter = root / "plugin" / "Source" / "plugin" / "Meter.h"
    meter.write_text(
        METER
        + "struct TellLater { ~TellLater() { u.triggerAsyncUpdate(); } P& u; };\n",
        encoding="utf-8",
    )
    assert violations(root)


@pytest.mark.parametrize(
    "form",
    [
        "void odd() KM_SOMETHING_NEW { repaint(); }",
        "template <class T = int> auto odd() -> decltype(auto) { repaint(); }",
    ],
)
def test_an_unknown_form_of_a_definition_is_an_error(tmp_path: Path, form: str) -> None:
    root = plant(tmp_path)
    meter = root / "plugin" / "Source" / "plugin" / "Meter.h"
    meter.write_text(METER + form + "\n", encoding="utf-8")
    assert violations(root)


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


def glue_code(name: str) -> str:
    path = REPO / "plugin" / "Source" / "plugin" / name
    return graph.code_only(path.read_text(encoding="utf-8"))


@pytest.mark.parametrize(
    "function",
    ["playLive", "readInput", "copyToAllChannels", "processBlockBypassed", "reset"],
)
def test_the_audio_callbacks_carry_the_real_time_mark(function: str) -> None:
    for name in ("PluginProcessor.h", "PluginProcessor.cpp"):
        code = glue_code(name)
        if name.endswith(".cpp") and function == "reset":
            continue  # its body is in the header
        assert re.search(rf"\b{function}\s*\([^;{{}}]*\)\s*KM_REALTIME\b", code), name


def test_process_block_only_chooses_between_live_and_offline() -> None:
    # It has no mark: offline it may allocate (P4-CCH-009, D-596). So nothing else may stand in it.
    code = glue_code("PluginProcessor.cpp")
    ((start, end),) = graph.bodies(code, "processBlock")
    assert " ".join(code[start : end - 1].split()) == (
        "const juce::ScopedNoDenormals noDenormals; "
        "if (isNonRealtime()) playOffline(buffer, midi); "
        "else playLive(buffer, midi);"
    )
    for mark in (graph.SOURCES / "engine", graph.SOURCES / "plugin"):
        for path in (REPO / mark).rglob("*"):
            if path.suffix in graph.SUFFIXES:
                text = path.read_text(encoding="utf-8")
                assert not re.search(
                    r"\b(?:processBlockOffline|playOffline|renderMissed)\s*\([^;{}]*\)[^;{}]*KM_REALTIME",
                    graph.code_only(text),
                ), path.name


@pytest.mark.parametrize(
    "file, old, new",
    [
        # Asked wrongly, not at all, or before something else.
        (
            "plugin/PluginProcessor.cpp",
            "if (isNonRealtime()) playOffline",
            "if (!isNonRealtime()) playOffline",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "if (isNonRealtime()) playOffline",
            "if (isNonRealtime() || late_) playOffline",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "if (isNonRealtime()) playOffline",
            "if (isNonRealtime()) prepare(); playOffline",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "else playLive(buffer",
            "else playOffline(buffer",
        ),
        # From the live path, the bypass, the engine, by address and from a constructor.
        (
            "plugin/PluginProcessor.cpp",
            "    copyToAllChannels(buffer);\n}\n\nvoid KicksMachineProcessor::playOffline",
            "    playOffline(buffer, midi);\n}\n\nvoid KicksMachineProcessor::playOffline",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "loader_.processBlock(outputOf(buffer",
            "loader_.processBlockOffline(outputOf(buffer",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "    buffer.clear();\n",
            "    if (isNonRealtime()) playOffline(buffer, midi);\n",
        ),
        (
            "engine/PresetLoader.cpp",
            "    startBlock();\n    play(out, numSamples",
            "    processBlockOffline(mono, numSamples, hostValues, bpm, events, numEvents);\n    play(out, numSamples",
        ),
        (
            "plugin/PluginProcessor.cpp",
            "parameterCount_++] =",
            "parameterCount_++] = (block_ = &km::engine::PresetLoader::processBlockOffline, nullptr),",
        ),
        (
            "plugin/PluginProcessor.h",
            "std::size_t parameterCount_ = 0;",
            "std::size_t parameterCount_ = 0; void (P::*block_)() = &P::playOffline;",
        ),
        # The render itself, called by the code that plays.
        (
            "engine/PresetLoader.cpp",
            "    engine_.processBlock(out, numSamples",
            "    engine_.renderMissed();\n    engine_.processBlock(out, numSamples",
        ),
        (
            "engine/KickEngine.cpp",
            "    ++cacheHits_;",
            "    renders_.renderMissed(); ++cacheHits_;",
        ),
    ],
)
def test_a_way_offline_without_asking_is_found(
    copied: Path, file: str, old: str, new: str
) -> None:
    path = copied / "plugin" / "Source" / file
    text = path.read_text(encoding="utf-8")
    assert text.count(old) == 1, old
    try:
        path.write_text(text.replace(old, new), encoding="utf-8")
        assert violations(copied)
    finally:
        path.write_text(text, encoding="utf-8")
    assert violations(copied) == []


@pytest.mark.parametrize("line", ["std::printf(text);", "std::lock_guard l(mutex_);"])
def test_a_line_behind_the_choice_is_found(copied: Path, line: str) -> None:
    path = copied / "plugin" / "Source" / "plugin" / "PluginProcessor.cpp"
    text = path.read_text(encoding="utf-8")
    choice = "    else playLive(buffer, midi);\n"
    assert text.count(choice) == 1
    try:
        path.write_text(text.replace(choice, f"{choice}    {line}\n"), encoding="utf-8")
        assert violations(copied)
    finally:
        path.write_text(text, encoding="utf-8")


def test_what_plays_offline_follows_the_other_rules(copied: Path) -> None:
    path = copied / "plugin" / "Source" / "plugin" / "PluginProcessor.cpp"
    text = path.read_text(encoding="utf-8")
    ((start, _),) = graph.bodies(text, "playOffline")
    try:
        path.write_text(f"{text[:start]} updateHostDisplay(); {text[start:]}")
        assert violations(copied)
    finally:
        path.write_text(text, encoding="utf-8")
