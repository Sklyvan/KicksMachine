#include "plugin/PluginEditor.h"

#include "engine/HostParams.h"
#include "engine/ParamRegistry.h"
#include "engine/Session.h"
#include "plugin/PluginProcessor.h"

#include <limits>
#include <string_view>
#include <utility>

namespace {

using km::engine::HostParam;
using km::engine::ParamSpec;
using km::engine::ParamType;

// The palette of BRIEF 12: black, white, orange, yellow, and tints of them.
const juce::Colour kBlack(0xff000000);
const juce::Colour kPanel(0xff141414); // white at 8 percent over black
const juce::Colour kOutline(0xff666666); // white at 40 percent
const juce::Colour kText(0xffe6e6e6); // white at 90 percent
const juce::Colour kOrange(0xffff6e00);
const juce::Colour kYellow(0xffffe135);

constexpr int kMargin = 16;
constexpr int kRowHeight = 30;
constexpr double kRefreshSeconds = 0.03; ///< at least, between two looks at the host values
constexpr int kFirstNote = 29; ///< F0, as in the design; shown until a note is played when the preset has no home note

juce::String text(std::string_view s) { return juce::String::fromUTF8(s.data(), static_cast<int>(s.size())); }

juce::LookAndFeel_V4::ColourScheme scheme() {
    // Window, widget, menu, outline, text, fill, highlighted text, highlighted fill, menu text.
    return {kBlack, kPanel, kPanel, kOutline, kText, kOrange, kBlack, kOrange, kText};
}

void setUp(juce::Label& label, const juce::String& content, float height, bool bold = false) {
    label.setText(content, juce::dontSendNotification);
    label.setFont(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
    label.setBorderSize({});
}

} // namespace

/// One host parameter: name, control, and the macro that has taken it over.
class KicksMachineEditor::ParameterRow final : public juce::Component {
public:
    ParameterRow(const HostParam& p, juce::RangedAudioParameter& parameter) {
        const ParamSpec& spec = km::engine::ParamRegistry::instance()[p.index];
        id_ = spec.id;
        setUp(name_, text(p.name), 15.0f);
        setUp(note_, {}, 15.0f);
        note_.setColour(juce::Label::textColourId, kYellow);
        addAndMakeVisible(name_);
        addAndMakeVisible(note_);
        switch (spec.type) {
        case ParamType::Bool: {
            auto button = std::make_unique<juce::ToggleButton>();
            binding_.emplace(parameter, *button);
            control_ = std::move(button);
            break;
        }
        case ParamType::Choice: {
            auto box = std::make_unique<juce::ComboBox>();
            for (const auto& choice : spec.choices) box->addItem(text(choice), box->getNumItems() + 1);
            binding_.emplace(parameter, *box);
            control_ = std::move(box);
            break;
        }
        case ParamType::Int:
        case ParamType::Float: {
            auto slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 110, kRowHeight - 6);
            if (!p.unit.empty()) slider->setTextValueSuffix(" " + text(p.unit));
            slider->setScrollWheelEnabled(false); // the wheel scrolls the list
            binding_.emplace(parameter, *slider);
            control_ = std::move(slider);
            break;
        }
        }
        control_->setComponentID(text(p.id));
        control_->setTitle(text(p.name));
        addAndMakeVisible(*control_);
    }

    void showMacro(const km::engine::Session& session) {
        const auto macro = session.macroOf(id_);
        control_->setEnabled(!macro);
        control_->setColour(juce::Slider::trackColourId, macro ? kOutline : kOrange);
        control_->setColour(juce::Slider::thumbColourId, macro ? kOutline : kText);
        name_.setEnabled(!macro);
        note_.setText(macro ? "macro: " + text(session.macroName(*macro)) : juce::String(), juce::dontSendNotification);
    }

    bool showParameter() { return binding_->show(); }

    void resized() override {
        auto area = getLocalBounds().reduced(0, 3);
        name_.setBounds(area.removeFromLeft(240));
        note_.setBounds(area.removeFromRight(240).withTrimmedLeft(16));
        control_->setBounds(area);
    }

private:
    km::engine::ParamId id_ = 0;
    juce::Label name_, note_;
    std::unique_ptr<juce::Component> control_;
    std::optional<ParameterBinding> binding_; ///< lets go of the control before it goes
};

KicksMachineEditor::KicksMachineEditor(KicksMachineProcessor& p)
    : AudioProcessorEditor(&p), processor_(p), look_(scheme()), session_(p.session()),
      kicks_(km::ui::kPictureColumns, std::make_unique<km::engine::PooledExecutor>()) {
    look_.setColour(juce::Slider::trackColourId, kOrange);
    look_.setColour(juce::Slider::thumbColourId, kText);
    look_.setColour(juce::Slider::backgroundColourId, kOutline);
    look_.setColour(juce::Slider::rotarySliderOutlineColourId, kOutline);
    look_.setColour(juce::ToggleButton::tickColourId, kOrange);
    look_.setColour(juce::ToggleButton::tickDisabledColourId, kOutline);
    look_.setColour(juce::PopupMenu::headerTextColourId, kYellow);
    look_.setColour(juce::ScrollBar::thumbColourId, kOutline);
    setLookAndFeel(&look_);

    setUp(title_, "KicksMachine", 22.0f, true);
    title_.setColour(juce::Label::textColourId, kOrange);
    addAndMakeVisible(title_);
    setUp(presetLabel_, "Preset", 16.0f);
    presetLabel_.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(presetLabel_);
    presets_.setComponentID("presetSelect");
    presets_.setTitle("Preset");
    fillPresetList();
    presets_.onChange = [this] { choosePreset(); };
    addAndMakeVisible(presets_);

    kick_.setComponentID("kickDisplay");
    addAndMakeVisible(kick_);
    addAndMakeVisible(macroRow_);
    setUp(listLabel_, "All parameters", 16.0f, true);
    addAndMakeVisible(listLabel_);

    const auto hostParams = km::engine::hostParams();
    const auto& registry = km::engine::ParamRegistry::instance();
    for (std::size_t i = 0; i < hostParams.size(); ++i) {
        juce::RangedAudioParameter& parameter = processor_.hostParameter(i);
        rows_.push_back(std::make_unique<ParameterRow>(hostParams[i], parameter));
        rowHolder_.addAndMakeVisible(*rows_.back());

        const auto knob = registry[hostParams[i].index].id - km::engine::pid::macro(0); // wraps below macro1
        if (knob >= knobs_.size()) continue;
        knobs_[knob].slot = i;
        knobs_[knob].binding.emplace(parameter, macroRow_.knob(knob));
        macroRow_.knob(knob).showPercent();
    }
    shown_.fill(std::numeric_limits<float>::quiet_NaN()); // equal to no value: the first tick looks at all
    list_.setComponentID("paramList");
    list_.setScrollBarsShown(true, false);
    list_.setViewedComponent(&rowHolder_, false);
    addAndMakeVisible(list_);

    processor_.onPresetChanged = [this] { showPreset(); };
    showPreset();
    setSize(960, 620);
}

KicksMachineEditor::~KicksMachineEditor() {
    display_ = {};
    processor_.onPresetChanged = nullptr;
    setLookAndFeel(nullptr);
}

void KicksMachineEditor::fillPresetList() {
    std::string_view family;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        if (entry.family != family) {
            family = entry.family;
            presets_.addSectionHeading(text(family));
        }
        presets_.addItem(text(entry.preset.meta.name) + (entry.unverified ? " (unverified)" : ""),
                         presets_.getNumItems() + 1);
    }
}

void KicksMachineEditor::choosePreset() {
    const auto entries = KicksMachineProcessor::catalogue().entries();
    const auto chosen = static_cast<std::size_t>(presets_.getSelectedItemIndex());
    if (chosen >= entries.size() || !processor_.loadPreset(entries[chosen].id)) showPreset();
}

void KicksMachineEditor::showPreset() {
    session_ = processor_.session();
    const km::engine::Session& session = session_;
    newValues_ = true; // the preset also holds values and macros that no host parameter shows
    const auto entries = KicksMachineProcessor::catalogue().entries();
    // A set can hold a preset that this release has changed or does not have. It is named, not selected:
    // choosing the entry in the list then loads the one of this release.
    if (session.isOwnCopy())
        presets_.setText(text(session.current().preset.meta.name) + " (as saved)", juce::dontSendNotification);
    else
        for (std::size_t i = 0; i < entries.size(); ++i) // by its id: the Init of older sets is not one of the entries
            if (entries[i].id == session.current().id) presets_.setSelectedItemIndex(static_cast<int>(i), juce::dontSendNotification);
    juce::StringArray names;
    const auto& values = session.current().preset.values;
    for (std::size_t i = 0; i < session.macroCount(); ++i) {
        names.add(text(session.macroName(i)));
        macroRow_.knob(i).setResetValue(static_cast<double>(values.get(km::engine::pid::macro(static_cast<std::uint32_t>(i)))));
    }
    macroRow_.setNames(names);
    for (const auto& row : rows_) row->showMacro(session);
    showParameters();
}

void KicksMachineEditor::refresh(double seconds) {
    if (seconds >= refreshed_ && seconds < refreshed_ + kRefreshSeconds) return; // also when that clock jumps back
    refreshed_ = seconds;
    showParameters();
    showKick();
}

void KicksMachineEditor::showKick() {
    const int before = session_.current().preset.meta.homeNote.value_or(kFirstNote);
    const Wanted now{processor_.lastNote().value_or(before), processor_.hostBpm(), processor_.getSampleRate()};
    if (newValues_ || now != wanted_) {
        newValues_ = false;
        wanted_ = now;
        const auto& preset = session_.current().preset;
        std::array<float, km::engine::kMaxAutomatable> host;
        processor_.readHostParameters(host.data());
        km::engine::ParamValues base = preset.values, played;
        const auto& registry = km::engine::ParamRegistry::instance();
        const auto hostParams = km::engine::hostParams();
        for (std::size_t i = 0; i < hostParams.size(); ++i) base.set(registry[hostParams[i].index].id, host[i]);
        km::engine::KickEngine::playedValues(preset.macros, base, played);
        kicks_.want(played, now.note, now.bpm, now.sampleRate, preset.curves);
        kick_.showTempo(now.bpm); // most kicks are the same at every tempo
    }
    if (auto kick = kicks_.take()) {
        const auto note = km::ui::noteName(kick->note);
        kick_.show({std::move(*kick), note, wanted_.bpm, {}});
    }
}

void KicksMachineEditor::showParameters() {
    // One pass over plain numbers: a tick with nothing new stays out of the controls and their memory.
    std::array<float, km::engine::kMaxAutomatable> now;
    processor_.readHostParameters(now.data());
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        if (juce::exactlyEqual(now[i], shown_[i])) continue;
        newValues_ = true;
        bool shown = rows_[i]->showParameter();
        for (auto& k : knobs_)
            if (k.binding && k.slot == i) shown = k.binding->show() && shown;
        // One control in use: look again at every tick, or the other one stays behind when the value returns.
        shown_[i] = shown ? now[i] : std::numeric_limits<float>::quiet_NaN();
    }
}

void KicksMachineEditor::paint(juce::Graphics& g) { g.fillAll(kBlack); }

void KicksMachineEditor::resized() {
    auto area = getLocalBounds().reduced(kMargin);
    auto top = area.removeFromTop(32);
    title_.setBounds(top.removeFromLeft(180));
    presetLabel_.setBounds(top.removeFromLeft(80).withTrimmedRight(10));
    presets_.setBounds(top.removeFromLeft(360));
    area.removeFromTop(12);

    macroRow_.setBounds(area.removeFromBottom(138));
    area.removeFromBottom(12);

    kick_.setBounds(area.removeFromTop(230));
    area.removeFromTop(8);
    listLabel_.setBounds(area.removeFromTop(24));
    list_.setBounds(area);
    int y = 0;
    rowHolder_.setSize(area.getWidth() - list_.getScrollBarThickness() - 8, kRowHeight * static_cast<int>(rows_.size()));
    for (const auto& row : rows_) {
        row->setBounds(0, y, rowHolder_.getWidth(), kRowHeight);
        y += kRowHeight;
    }
}

// Here and not in PluginProcessor.cpp, which knows no window class (P5-PLG-006).
juce::AudioProcessorEditor* KicksMachineProcessor::createEditor() { return new KicksMachineEditor(*this); }
