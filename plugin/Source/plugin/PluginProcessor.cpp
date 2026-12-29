#include "plugin/PluginProcessor.h"

#include "engine/BundledPresets.h"
#include "engine/ParamRegistry.h"

#include <algorithm>
#include <filesystem>
#include <memory>

namespace {

using km::engine::HostParam;
using km::engine::ParamSpec;
using km::engine::ParamType;

constexpr int kVersionHint = 1;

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

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const HostParam& p : km::engine::hostParams()) layout.add(makeParameter(p));
    return layout;
}

/// A mono bus gets the mono kick, a stereo bus left and right.
km::engine::AudioOut outputOf(juce::AudioBuffer<float>& buffer) KM_REALTIME {
    return {buffer.getWritePointer(0), buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr};
}

} // namespace

KicksMachineProcessor::KicksMachineProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters_(*this, nullptr, "PARAMETERS", makeLayout()) {
    for (const HostParam& p : km::engine::hostParams()) {
        hostParameters_[parameterCount_] = parameters_.getParameter(juce::String(p.id));
        cached_[parameterCount_++] = parameters_.getRawParameterValue(juce::String(p.id));
    }
    slotOf_.fill(slotOf_.size());
    for (std::size_t i = 0; i < parameterCount_; ++i)
        slotOf_[static_cast<std::size_t>(hostParameters_[i]->getParameterIndex())] = i;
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
    const juce::ScopedNoDenormals noDenormals;
    if (isNonRealtime()) playOffline(buffer, midi);
    else playLive(buffer, midi);
}

void KicksMachineProcessor::playLive(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) KM_REALTIME {
    if (buffer.getNumChannels() == 0) return;
    const Input in = readInput(midi);
    loader_.processBlock(outputOf(buffer), static_cast<std::size_t>(buffer.getNumSamples()), values_.data(),
                         in.bpm, events_.data(), in.events, &points_);
    copyToAllChannels(buffer);
}

void KicksMachineProcessor::playOffline(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) {
    if (buffer.getNumChannels() == 0) return;
    const Input in = readInput(midi);
    loader_.processBlockOffline(outputOf(buffer), static_cast<std::size_t>(buffer.getNumSamples()),
                                values_.data(), in.bpm, events_.data(), in.events, &points_);
    copyToAllChannels(buffer);
}

KicksMachineProcessor::Input KicksMachineProcessor::readInput(const juce::MidiBuffer& midi) KM_REALTIME {
    Input in;
    if (const auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            if (const auto hostBpm = position->getBpm()) in.bpm = *hostBpm;
    if (in.bpm == in.bpm) hostBpm_.store(in.bpm, std::memory_order_relaxed);

    loader_.beginBlock(); // after the host was asked, before the values are read; the loader's block call ends it
    for (std::size_t i = 0; i < parameterCount_; ++i) values_[i] = cached_[i]->load(std::memory_order_relaxed);
    points_.setLast(values_.data());

    for (const auto meta : midi) {
        // Velocity 0 is a note-off, which does nothing here (D-423) and must not take a note's room.
        const bool noteOn = meta.numBytes == 3 && (meta.data[0] & 0xF0) == 0x90 && meta.data[2] > 0;
        if (!noteOn) continue;
        if (in.events == events_.size()) {
            engine_.countDroppedNoteOns(1);
            continue;
        }
        events_[in.events++] = {meta.samplePosition, meta.data[0], meta.data[1], meta.data[2]};
    }
    return in;
}

void KicksMachineProcessor::addHostPoints(const juce::AudioProcessorParameter& parameter,
                                          const km::engine::PointQueue& queue) noexcept KM_REALTIME {
    const auto index = static_cast<std::size_t>(parameter.getParameterIndex()); // -1 is out of range too
    if (index < slotOf_.size()) points_.addQueue(slotOf_[index], parameter.getValue(), queue);
}

void KicksMachineProcessor::copyToAllChannels(juce::AudioBuffer<float>& buffer) KM_REALTIME {
    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom(channel, 0, buffer, 0, 0, buffer.getNumSamples());
}

void KicksMachineProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) KM_REALTIME {
    if (!engine_.isIdle()) engine_.reset();
    buffer.clear();
}

void KicksMachineProcessor::readHostParameters(float* values) const noexcept {
    for (std::size_t i = 0; i < parameterCount_; ++i) values[i] = cached_[i]->load(std::memory_order_relaxed);
}

void KicksMachineProcessor::writeHostParameters(const float* values, km::engine::SessionController::Write how) {
    const bool gestures = how == km::engine::SessionController::Write::Gestures;
    for (std::size_t i = 0; i < parameterCount_; ++i) {
        // Compared as the host sees it: a switch at 0.3 plays as off, but is not the preset's 0.
        juce::RangedAudioParameter& parameter = *hostParameters_[i];
        const float value = parameter.convertTo0to1(values[i]);
        if (juce::exactlyEqual(parameter.getValue(), value)) continue;
        if (gestures) parameter.beginChangeGesture();
        parameter.setValueNotifyingHost(value);
        if (gestures) parameter.endChangeGesture();
    }
}

bool KicksMachineProcessor::loadPreset(std::string_view id) {
    if (!controller_.loadPreset(id)) return false;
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

void KicksMachineProcessor::getStateInformation(juce::MemoryBlock& destData) {
    // Beside the state proper, which is the same before and after a note was played.
    const std::string state = km::engine::withRecentNotes(controller_.save(), loader_.recentNotes());
    destData.replaceAll(state.data(), state.size());
}

void KicksMachineProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) return;
    if (!controller_.restore({static_cast<const char*>(data), static_cast<std::size_t>(sizeInBytes)}).ok) return;
    // The window is told on its own thread; without a message loop there is no window to tell.
    if (juce::MessageManager::existsAndIsCurrentThread()) handleAsyncUpdate();
    else triggerAsyncUpdate();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KicksMachineProcessor(); }
