#include "plugin/PluginProcessor.h"

#include "engine/BundledPresets.h"
#include "engine/ParamRegistry.h"
#include "plugin/PluginEditor.h"

#include <algorithm>
#include <filesystem>
#include <memory>

namespace {

using km::engine::HostParam;
using km::engine::ParamSpec;
using km::engine::ParamType;

constexpr int kVersionHint = 1;
constexpr int kStateVersion = 1;
constexpr const char* kStateTag = "KicksMachineState";
constexpr const char* kParamTag = "PARAM";

const ParamSpec& specOf(const HostParam& p) { return km::engine::ParamRegistry::instance()[p.index]; }

/// AudioParameterInt does not call itself discrete, and JUCE then reports no step count to a VST3 host.
struct IntParameter final : juce::AudioParameterInt {
    using AudioParameterInt::AudioParameterInt;
    bool isDiscrete() const override { return true; }
};

std::unique_ptr<juce::RangedAudioParameter> makeParameter(const HostParam& p) {
    const ParamSpec& spec = specOf(p);
    const juce::ParameterID id{juce::String(p.id), kVersionHint};
    const juce::String name(p.name);
    const juce::String unit(p.unit);
    switch (spec.type) {
    case ParamType::Bool:
        return std::make_unique<juce::AudioParameterBool>(id, name, spec.def >= 0.5f);
    case ParamType::Choice: {
        juce::StringArray choices;
        for (const auto& choice : spec.choices) choices.add(juce::String(choice));
        return std::make_unique<juce::AudioParameterChoice>(id, name, choices, juce::roundToInt(spec.def));
    }
    case ParamType::Int:
        return std::make_unique<IntParameter>(id, name, juce::roundToInt(spec.min), juce::roundToInt(spec.max),
                                              juce::roundToInt(spec.def),
                                              juce::AudioParameterIntAttributes().withLabel(unit));
    case ParamType::Float: break;
    }
    // The list and the registry are immutable and live as long as the process, so pointers are safe.
    juce::NormalisableRange<float> range(
        spec.min, spec.max, [&p](float, float, float v) { return km::engine::hostFromNormalised(p, v); },
        [&p](float, float, float v) { return km::engine::hostToNormalised(p, v); },
        [&spec](float, float, float v) { return km::engine::quantise(spec, v); });
    range.interval = spec.step; // JUCE only reads it for the number of decimals it shows
    return std::make_unique<juce::AudioParameterFloat>(id, name, range, spec.def,
                                                       juce::AudioParameterFloatAttributes().withLabel(unit));
}

/// True when the block holds as many bytes as its header says (copyXmlToBinary: a magic number, the text
/// length, the text, a zero). JUCE's parser accepts a document whose end is cut off.
bool isWholeState(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes < 9) return false;
    const auto length = juce::ByteOrder::littleEndianInt(static_cast<const char*>(data) + 4);
    return length <= static_cast<juce::uint32>(sizeInBytes - 9);
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const HostParam& p : km::engine::hostParams()) layout.add(makeParameter(p));
    return layout;
}

} // namespace

KicksMachineProcessor::KicksMachineProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters_(*this, nullptr, "PARAMETERS", makeLayout()) {
    for (const HostParam& p : km::engine::hostParams()) {
        hostParameters_[parameterCount_] = parameters_.getParameter(juce::String(p.id));
        cached_[parameterCount_++] = parameters_.getRawParameterValue(juce::String(p.id));
    }
}

bool KicksMachineProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void KicksMachineProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock); // an unsupported rate plays silence
    setLatencySamples(engine_.latencySamples());
}

void KicksMachineProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() == 0) return;

    loader_.beginBlock(); // before the values are read; processBlock() below ends the block
    for (std::size_t i = 0; i < parameterCount_; ++i) values_[i] = cached_[i]->load(std::memory_order_relaxed);

    double bpm = std::numeric_limits<double>::quiet_NaN(); // no tempo from the host
    if (const auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            if (const auto hostBpm = position->getBpm()) bpm = *hostBpm;

    std::size_t count = 0;
    for (const auto meta : midi) {
        const bool noteOn = meta.numBytes == 3 && (meta.data[0] & 0xF0) == 0x90;
        if (!noteOn || count == events_.size()) continue;
        events_[count++] = {meta.samplePosition, meta.data[0], meta.data[1], meta.data[2]};
    }

    const int numSamples = buffer.getNumSamples();
    loader_.processBlock(buffer.getWritePointer(0), static_cast<std::size_t>(numSamples), values_.data(), bpm,
                         events_.data(), count);
    for (int channel = 1; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom(channel, 0, buffer, 0, 0, numSamples);
}

void KicksMachineProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    if (!engine_.isIdle()) engine_.reset();
    buffer.clear();
}

bool KicksMachineProcessor::loadPreset(std::string_view id) {
    const auto plan = session_.planFor(id);
    if (!plan) return false;
    std::array<float, km::engine::kMaxAutomatable> before{};
    for (std::size_t i = 0; i < parameterCount_; ++i) before[i] = cached_[i]->load(std::memory_order_relaxed);
    if (!loader_.load(plan->snapshot, before.data())) return false;
    for (std::size_t i = 0; i < parameterCount_; ++i) {
        // Compared as the host sees it: a switch at 0.3 plays as off, but is not the preset's 0.
        juce::RangedAudioParameter& parameter = *hostParameters_[i];
        const float value = parameter.convertTo0to1(plan->hostValues[i]);
        if (juce::exactlyEqual(parameter.getValue(), value)) continue;
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost(value);
        parameter.endChangeGesture();
    }
    loader_.hostValuesWritten();
    session_.setCurrent(id);
    if (onPresetChanged) onPresetChanged();
    return true;
}

const km::engine::PresetCatalog& KicksMachineProcessor::catalogue() {
    static const km::engine::PresetCatalog shared(km::engine::bundledPresets());
    return shared;
}

km::engine::Favourites& KicksMachineProcessor::favourites() {
    if (!favourites_) {
        const auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("KicksMachine");
        const juce::String path = folder.getFullPathName();
        favourites_.emplace(std::filesystem::path(reinterpret_cast<const char8_t*>(path.toRawUTF8())));
    }
    return *favourites_;
}

juce::AudioProcessorEditor* KicksMachineProcessor::createEditor() { return new KicksMachineEditor(*this); }

void KicksMachineProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::XmlElement state(kStateTag);
    state.setAttribute("version", kStateVersion);
    std::size_t i = 0;
    for (const HostParam& p : km::engine::hostParams()) {
        auto* entry = state.createNewChildElement(kParamTag);
        entry->setAttribute("id", juce::String(p.id));
        entry->setAttribute("value", static_cast<double>(cached_[i++]->load(std::memory_order_relaxed)));
    }
    copyXmlToBinary(state, destData);
}

void KicksMachineProcessor::setStateInformation(const void* data, int sizeInBytes) {
    // A truncated or foreign block is not read at all: every parameter below falls back to its default.
    std::unique_ptr<juce::XmlElement> state;
    if (isWholeState(data, sizeInBytes)) state = getXmlFromBinary(data, sizeInBytes);
    const bool ours = state != nullptr && state->hasTagName(kStateTag);
    for (const HostParam& p : km::engine::hostParams()) {
        const ParamSpec& spec = specOf(p);
        float plain = spec.def;
        const auto* entry = ours ? state->getChildByAttribute("id", juce::String(p.id)) : nullptr;
        if (entry != nullptr) {
            const juce::String text = entry->getStringAttribute("value").trim();
            if (text.isNotEmpty() && text.containsOnly("0123456789+-.eE"))
                plain = km::engine::quantise(spec, text.getFloatValue());
        }
        auto* parameter = parameters_.getParameter(juce::String(p.id));
        parameter->setValueNotifyingHost(parameter->convertTo0to1(plain));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KicksMachineProcessor(); }
