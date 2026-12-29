"""P5-PLG-001 row 2 and P5-PLG-002 row 9: the glue checker, on planted trees and on the repository.

Repository-relative paths only; no compiler, no network.
"""

from __future__ import annotations

import importlib.util
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_plugin_glue.py"

_spec = importlib.util.spec_from_file_location("check_plugin_glue", SCRIPT)
assert _spec and _spec.loader
glue = importlib.util.module_from_spec(_spec)
sys.modules["check_plugin_glue"] = glue
_spec.loader.exec_module(glue)

HEADER = """#pragma once
#include "engine/KickEngine.h"
#include "engine/HostParams.h"
#include <juce_audio_processors/juce_audio_processors.h>
// Comments may say std::sin( and juce::dsp and #include "dsp/Shapers.h".
class P final : public juce::AudioProcessor {
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
};
"""

SOURCE = """#include "plugin/PluginProcessor.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

P::P() { log_.push_back("outside processBlock, std::exp2 is fine in a string: std::sin("); }

void P::prepareToPlay(double sampleRate, int maxBlock) {
    engine_.prepare(sampleRate, maxBlock);
    setLatencySamples(engine_.latencySamples());
}

void P::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    double bpm = 0.0;
    if (auto* head = getPlayHead()) bpm = head->getPosition()->getBpm().orFallback(0.0);
    std::size_t count = 0;
    for (const auto meta : midi) {
        if (meta.numBytes != 3 || count >= events_.size()) continue;
        events_[count++] = {meta.samplePosition, meta.data[0], meta.data[1], meta.data[2]};
    }
    engine_.processBlock(mono_.data(), size, values_.data(), bpm, events_.data(), count);
}
"""

CMAKE = """juce_add_plugin(KicksMachine)
# juce::juce_dsp was here
target_link_libraries(KicksMachine PRIVATE km::engine juce::juce_audio_utils)
"""


def plant(
    root: Path, header: str = HEADER, source: str = SOURCE, cmake: str = CMAKE
) -> Path:
    directory = root / "plugin" / "Source" / "plugin"
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "PluginProcessor.h").write_text(header, encoding="utf-8")
    (directory / "PluginProcessor.cpp").write_text(source, encoding="utf-8")
    (root / "plugin" / "CMakeLists.txt").write_text(cmake, encoding="utf-8")
    return root


def in_block(line: str) -> str:
    return SOURCE.replace(
        "    double bpm = 0.0;\n", f"    double bpm = 0.0;\n    {line}\n"
    )


def test_a_conforming_glue_passes(tmp_path: Path) -> None:
    assert glue.check(plant(tmp_path)) == []


@pytest.mark.parametrize(
    "line",
    [
        '#include "dsp/TruePeak.h"',
        "#include <dsp/Shapers.h>",
        '#include "../dsp/Envelope.h"',
        '#include "engine/KickVoice.h"',
        "#include <engine/ReferenceRenderer.h>",
        '#include "engine/KickRenderer.h"',
        "#include <juce_dsp/juce_dsp.h>",
        "float y = std::sin(x);",
        "float y = std::tanh (x);",
        "float y = sqrtf(x);",
        "float y = ::pow(x, 2.0f);",
        "auto y = 1.0 + std::exp(x) + std::log(x) + std::cos(x);",
        "juce::dsp::Gain<float> gain;",
        "void process(float* data, int n);",
        "void process (const float *in);",
    ],
)
def test_each_planted_line_fails(tmp_path: Path, line: str) -> None:
    assert glue.check(plant(tmp_path, source=SOURCE + line + "\n"))


@pytest.mark.parametrize(
    "line",
    [
        "std::vector<float> temp(512);",
        "notes.push_back(1);",
        "mono_.resize(size);",
        "auto* p = new float[16];",
        "juce::MidiBuffer copy;",
        "setLatencySamples(engine_.latencySamples());",
        'juce::String name = "x";',
        "const auto message = meta.getMessage();",
        "if (auto* again = getPlayHead()) {}",
    ],
)
def test_process_block_rules(tmp_path: Path, line: str) -> None:
    assert glue.check(plant(tmp_path, source=in_block(line)))


@pytest.mark.parametrize(
    "before, after",
    [
        ("    juce::ScopedNoDenormals noDenormals;\n", ""),
        ("    setLatencySamples(engine_.latencySamples());\n", ""),
        ("meta.samplePosition", "0"),
        ("meta.data[0], meta.data[1], meta.data[2]", "0x90, 29, 127"),
        ("getPlayHead()", "nullptr"),
    ],
)
def test_required_parts_of_process_block(
    tmp_path: Path, before: str, after: str
) -> None:
    assert before in SOURCE
    assert glue.check(plant(tmp_path, source=SOURCE.replace(before, after)))


def test_glue_that_does_not_use_the_facade_fails(tmp_path: Path) -> None:
    header = HEADER.replace('#include "engine/KickEngine.h"\n', "")
    assert glue.check(plant(tmp_path, header=header))


def test_linking_juce_dsp_fails(tmp_path: Path) -> None:
    cmake = CMAKE + "target_link_libraries(KicksMachine PRIVATE juce::juce_dsp)\n"
    assert glue.check(plant(tmp_path, cmake=cmake))


def test_an_empty_tree_does_not_pass(tmp_path: Path) -> None:
    assert glue.check(tmp_path)


def test_exit_codes(tmp_path: Path) -> None:
    good = plant(tmp_path / "good")
    bad = plant(tmp_path / "bad", source=SOURCE + '#include "dsp/TruePeak.h"\n')

    def run(root: Path) -> int:
        return subprocess.run(
            [sys.executable, str(SCRIPT), "--root", str(root)],
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        ).returncode

    assert run(good) == 0
    assert run(bad) == 1


def test_the_repository_glue_passes() -> None:
    assert glue.check(REPO) == []


def test_the_latency_is_set_once_in_prepare_to_play(tmp_path: Path) -> None:
    line = "    setLatencySamples(engine_.latencySamples());\n"
    assert SOURCE.count(line) == 1
    elsewhere = SOURCE.replace(line, "") + f"\nvoid P::changed() {{\n{line}}}\n"
    for source in (
        SOURCE.replace(line, line + line),
        SOURCE + f"\nvoid P::changed() {{\n{line}}}\n",
        elsewhere,
    ):
        found = glue.check(plant(tmp_path, source=source))
        assert any("setLatencySamples is called" in v for v in found), found


def test_the_test_script_runs_the_checker() -> None:
    text = (REPO / "scripts" / "test.ps1").read_text(encoding="utf-8")
    assert "check_plugin_glue.py" in text
    assert "$failed += 'plugin_glue'" in text


# P5-PRE-001 (D-520): with a PresetLoader, loads and blocks go through it.

LOADER_HEADER = HEADER.replace(
    '#include "engine/HostParams.h"\n',
    '#include "engine/HostParams.h"\n#include "engine/PresetLoader.h"\n',
)
LOADER_SOURCE = SOURCE.replace("engine_.processBlock(", "loader_.processBlock(")


@pytest.mark.parametrize(
    "header",
    ["Session.h", "PresetCatalog.h", "Favourites.h", "BundledPresets.h"],
)
def test_the_preset_headers_are_allowed(tmp_path: Path, header: str) -> None:
    source = LOADER_SOURCE + f'#include "engine/{header}"\n'
    assert glue.check(plant(tmp_path, header=LOADER_HEADER, source=source)) == []


@pytest.mark.parametrize(
    "header",
    ["PresetLoader.cpp", "PresetCatalogImpl.h", "KickVoice.h", "Macros.h"],
)
def test_other_engine_files_stay_out(tmp_path: Path, header: str) -> None:
    source = LOADER_SOURCE + f'#include "engine/{header}"\n'
    assert glue.check(plant(tmp_path, header=LOADER_HEADER, source=source))


THREAD = "    km::engine::InstanceRenderThread renderThread_;\n"
SHARE = "    km::engine::PooledExecutor renderThread_;\n"
ENGINE = "    km::engine::KickEngine engine_{&renderThread_};\n"
RELEASE = "    void releaseResources() override { engine_.release(); }\n"


@pytest.mark.parametrize(
    "members, word",
    [
        (RELEASE + THREAD + ENGINE, None),
        (RELEASE + ENGINE + THREAD, "above"),  # destroyed before its engine
        (RELEASE + ENGINE, "above"),
        (RELEASE + THREAD, "above"),
        (THREAD + ENGINE, "release"),
        ("    void releaseResources() override {}\n" + THREAD + ENGINE, "release"),
    ],
)
def test_the_render_thread_outlives_the_engine(
    tmp_path: Path, members: str, word: str | None
) -> None:
    header = LOADER_HEADER.replace(
        '#include "engine/KickEngine.h"\n',
        '#include "engine/InstanceRenderThread.h"\n#include "engine/KickEngine.h"\n',
    )
    end = header.rindex("};")
    header = header[:end] + members + header[end:]
    found = glue.check(plant(tmp_path, header=header, source=LOADER_SOURCE))
    assert bool(found) == (word is not None), found
    assert word is None or any(word in violation for violation in found), found


@pytest.mark.parametrize(
    "members, word",
    [
        (RELEASE + SHARE + ENGINE, None),
        (RELEASE + ENGINE + SHARE, "above"),  # destroyed before its engine
        (RELEASE + ENGINE, "above"),
        (RELEASE + SHARE, "above"),
        (RELEASE + ENGINE + SHARE + ENGINE, "above"),
        (SHARE + ENGINE, "release"),
        ("    void releaseResources() override {}\n" + SHARE + ENGINE, "release"),
    ],
)
def test_the_share_of_the_render_pool_outlives_the_engine(
    tmp_path: Path, members: str, word: str | None
) -> None:
    header = LOADER_HEADER.replace(
        '#include "engine/KickEngine.h"\n',
        '#include "engine/RenderPool.h"\n#include "engine/KickEngine.h"\n',
    )
    end = header.rindex("};")
    header = header[:end] + members + header[end:]
    found = glue.check(plant(tmp_path, header=header, source=LOADER_SOURCE))
    assert bool(found) == (word is not None), found
    assert word is None or any(word in violation for violation in found), found


def test_the_loader_does_not_replace_the_facade_header(tmp_path: Path) -> None:
    header = LOADER_HEADER.replace('#include "engine/KickEngine.h"\n', "")
    assert glue.check(plant(tmp_path, header=header, source=LOADER_SOURCE))


@pytest.mark.parametrize(
    "line",
    [
        "void Q::load() { engine_.publish(plan.snapshot); }",
        "void Q::load() { engine->publish (plan.snapshot); }",
        "void Q::load() { owner.engine().publish(\n    plan.snapshot); }",
        "void Q::run() { engine_.processBlock(mono, n, values, bpm, nullptr, 0); }",
        "void Q::run() { this->engine_.processBlock (mono, n, values, bpm, nullptr, 0); }",
    ],
)
def test_going_past_the_loader_fails(tmp_path: Path, line: str) -> None:
    root = plant(tmp_path, header=LOADER_HEADER, source=LOADER_SOURCE + line + "\n")
    found = glue.check(root)
    assert any("PresetLoader" in violation for violation in found), found


def test_a_second_glue_file_cannot_go_past_the_loader(tmp_path: Path) -> None:
    root = plant(tmp_path, header=LOADER_HEADER, source=LOADER_SOURCE)
    (root / "plugin" / "Source" / "plugin" / "Editor.cpp").write_text(
        "void E::choose() { processor_.engine_.publish(snapshot); }\n",
        encoding="utf-8",
    )
    assert any("Editor.cpp:1" in violation for violation in glue.check(root))


def test_comments_and_strings_may_mention_publish(tmp_path: Path) -> None:
    extra = '// never engine_.publish( here\nauto s = "engine_.processBlock(";\n'
    root = plant(tmp_path, header=LOADER_HEADER, source=LOADER_SOURCE + extra)
    assert glue.check(root) == []


# P5-PAR-004 row 9: nothing in processBlock calls the window or the message thread.

UI_LINES = [
    "repaint();",
    "editor_->repaint();",
    "triggerAsyncUpdate();",
    "startTimer(10);",
    "startTimerHz(30);",
    "juce::MessageManager::callAsync([] {});",
    "auto* m = juce::MessageManager::getInstanceWithoutCreating();",
    "if (changed) { sendChangeMessage(); }",
]


@pytest.mark.parametrize("line", UI_LINES)
def test_a_message_thread_call_in_process_block_fails(
    tmp_path: Path, line: str
) -> None:
    found = glue.check(plant(tmp_path, source=in_block(line)))
    assert any("message thread" in violation for violation in found), found


@pytest.mark.parametrize("line", ["repaint();", "triggerAsyncUpdate();"])
def test_the_bypassed_block_is_audio_code_too(tmp_path: Path, line: str) -> None:
    body = (
        "void P::processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer&) "
        f"{{ b.clear(); {line} }}\n"
    )
    assert glue.check(plant(tmp_path, source=SOURCE + body))


@pytest.mark.parametrize("line", UI_LINES)
def test_message_thread_calls_elsewhere_pass(tmp_path: Path, line: str) -> None:
    source = SOURCE + f"void E::refresh() {{ {line} }}\n"
    assert glue.check(plant(tmp_path, source=source)) == []


@pytest.mark.parametrize(
    "line",
    [
        "std::unique_ptr<juce::SliderParameterAttachment> a_;",
        "juce::ParameterAttachment a_;",
        "juce::AudioProcessorValueTreeState::SliderAttachment a_;",
        "class W : juce::AudioProcessorParameter::Listener {};",
        "class W : juce::AudioProcessorValueTreeState::Listener {};",
        "class W : juce::AudioProcessorListener {};",
        'void f() { parameters_.addParameterListener("macro1", this); }',
        "void f() { hostParameter(0).addListener(this); }",
        "auto* e = new juce::GenericAudioProcessorEditor(p);",
    ],
)
def test_nobody_listens_to_a_parameter(tmp_path: Path, line: str) -> None:
    root = plant(tmp_path)
    editor = root / "plugin" / "Source" / "plugin" / "PluginEditor.cpp"
    editor.write_text(f'#include "plugin/PluginEditor.h"\n{line}\n', encoding="utf-8")
    assert any("runs on the audio thread" in v for v in glue.check(root))


def test_the_display_refresh_is_no_listener(tmp_path: Path) -> None:
    root = plant(tmp_path)
    editor = root / "plugin" / "Source" / "plugin" / "PluginEditor.cpp"
    editor.write_text(
        '#include "plugin/PluginEditor.h"\n// no ParameterAttachment\njuce::VBlankAttachment d_;\n',
        encoding="utf-8",
    )
    assert glue.check(root) == []


# P4-CCH-009: processBlock() hands the block on, and the rules go with it.
SPLIT_SOURCE = SOURCE.replace(
    "    double bpm = 0.0;",
    """    if (isNonRealtime()) playOffline(buffer, midi);
    else playLive(buffer, midi);
}

void P::playLive(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) KM_REALTIME {
    double bpm = 0.0;""",
)


def test_a_block_that_is_handed_on_passes(tmp_path: Path) -> None:
    assert SPLIT_SOURCE != SOURCE
    assert glue.check(plant(tmp_path, source=SPLIT_SOURCE)) == []


@pytest.mark.parametrize(
    "line",
    [
        "std::vector<float> v;",
        "events_.push_back({});",
        "const auto m = meta.getMessage();",
        "repaint();",
        "setLatencySamples(3);",
    ],
)
def test_the_rules_follow_the_block(tmp_path: Path, line: str) -> None:
    source = SPLIT_SOURCE.replace(
        "    double bpm = 0.0;", f"    {line}\n    double bpm = 0.0;"
    )
    assert glue.check(plant(tmp_path, source=source)), line


# P5-PLG-006: only the window's own files know the window.


@pytest.mark.parametrize(
    "line",
    [
        '#include "plugin/PluginEditor.h"',
        '#include "PluginEditor.h"',
        '#include "../plugin/ParameterBinding.h"',
        "#include <juce_gui_basics/juce_gui_basics.h>",
        "#include <juce_gui_extra/juce_gui_extra.h>",
        "#include <juce_audio_utils/juce_audio_utils.h>",
        "#include <JuceHeader.h>",
        '#import "plugin/PluginEditor.h"',
        '#include "plugin/plugineditor.h"',
        '#include "modules/juce_gui_basics/juce_gui_basics.h"',
        '#include "ui/Theme.h"',
        '#include "../ui/Views.h"',
        '#include "UI/ViewState.h"',
        "#include WINDOW_HEADER",
        "void P::a() { getActiveEditor()->repaint(); }",
        "void P::a() { createEditorIfNeeded(); }",
        "const juce::ScopedJuceInitialiser_GUI gui;",
        "void P::a() { juce::initialiseJuce_GUI(); }",
        "void P::a() { mm->runDispatchLoop(); }",
        "juce::ProgressBar bar_{x_};",
        "struct T : juce::MultiTimer {};",
        "namespace ui = juce;",
        "class KicksMachineEditor;",
        "juce::AudioProcessorEditor* P::createEditor() { return new KicksMachineEditor(*this); }",
        "juce::AudioProcessorEditor* P::createEditor() { return new my::OtherEditor(*this); }",
        "juce::AudioProcessorEditor* P::createEditor() { return new juce::GenericAudioProcessorEditor(*this); }",
        "static juce::Label label;",
        "juce::TextButton button_;",
        "void P::a() { juce::Desktop::getInstance(); }",
        "void P::a() { juce::Font font(12.0f); }",
        "void P::a() { juce :: Image image; }",
        "using namespace juce;",
        "struct T : juce::Timer {};",
        "void P::a() { juce::MessageManager::getInstance(); }",
        "void P::a() { juce::MessageManager::callSync([] {}); }",
        "void P::a() { const juce::MessageManagerLock lock; }",
    ],
)
def test_the_processor_does_not_know_the_window(tmp_path: Path, line: str) -> None:
    found = glue.check(plant(tmp_path, source=SOURCE + line + "\n"))
    assert any("knows the window" in v or "names the window" in v for v in found), found
    # In the header as well, and in a file that nobody thought of.
    assert glue.check(plant(tmp_path, header=HEADER + line + "\n"))
    plant(tmp_path)
    other = tmp_path / "plugin" / "Source" / "plugin" / "Helper.cpp"
    other.write_text(line + "\n", encoding="utf-8")
    assert any("Helper.cpp" in v for v in glue.check(tmp_path))


def test_the_window_behind_another_header_is_found(tmp_path: Path) -> None:
    plant(tmp_path, source=SOURCE + '#include "engine/HostParams.h"\n')
    engine = tmp_path / "plugin" / "Source" / "engine"
    engine.mkdir()
    (engine / "HostParams.h").write_text('#include "Deeper.h"\n', encoding="utf-8")
    deeper = engine / "Deeper.h"
    deeper.write_text('#include "HostParams.h"\n', encoding="utf-8")  # a circle ends
    assert glue.check(tmp_path) == []
    deeper.write_text('#include "plugin/PluginEditor.h"\n', encoding="utf-8")
    found = glue.check(tmp_path)
    assert any("HostParams.h > Deeper.h > plugin/PluginEditor.h" in v for v in found)


def test_a_folder_that_only_ends_in_ui_is_not_the_window(tmp_path: Path) -> None:
    plant(tmp_path, source=SOURCE + '#include "engine/HostParams.h"\n')
    engine = tmp_path / "plugin" / "Source" / "engine"
    engine.mkdir()
    header = engine / "HostParams.h"
    header.write_text('#include "gui/Curve.h"\n#include "Ui.h"\n', encoding="utf-8")
    assert glue.check(tmp_path) == []
    header.write_text('#include "ui/KickPicture.h"\n', encoding="utf-8")
    assert any("ui/KickPicture.h" in v for v in glue.check(tmp_path))


def test_the_window_may_know_itself_and_the_processor(tmp_path: Path) -> None:
    plant(tmp_path, source=SOURCE + "// juce::Label and PluginEditor.h in a comment\n")
    editor = tmp_path / "plugin" / "Source" / "plugin" / "PluginEditor.cpp"
    text = (
        '#include "plugin/PluginEditor.h"\n#include "plugin/PluginProcessor.h"\njuce::Label l;\n'
        "juce::AudioProcessorEditor* P::createEditor() { return new KicksMachineEditor(*this); }\n"
    )
    editor.write_text(text, encoding="utf-8")
    assert glue.check(tmp_path) == []
    editor.write_text(text + SOURCE, encoding="utf-8")
    assert any(
        "an audio callback in a file of the window" in v for v in glue.check(tmp_path)
    )


@pytest.mark.parametrize(
    "line",
    [
        "bool P::hasEditor() const { return true; }",
        "juce::AudioProcessorEditor* createEditor() override;",
        "void P::a() { if (juce::MessageManager::existsAndIsCurrentThread()) b(); }",
    ],
)
def test_what_every_processor_has_passes(tmp_path: Path, line: str) -> None:
    assert glue.check(plant(tmp_path, source=SOURCE + line + "\n")) == []
