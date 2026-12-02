#include "plugin/PluginProcessor.h"

#include "plugin/PluginEditor.h"

#include <algorithm>

KicksMachineProcessor::KicksMachineProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

bool KicksMachineProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void KicksMachineProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    kick_.prepare(sampleRate, samplesPerBlock);
    mono_.assign(static_cast<std::size_t>(std::max(samplesPerBlock, 1)), 0.0f); // not on the audio thread
    active_ = false;
}

void KicksMachineProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (static_cast<std::size_t>(numSamples) > mono_.size()) return; // host broke its maxBlock promise

    // Split the block at MIDI event offsets so note-ons are sample accurate.
    int pos = 0;
    auto renderTo = [&](int end) {
        if (end <= pos) return;
        const auto n = static_cast<std::size_t>(end - pos);
        if (active_) kick_.process(mono_.data() + pos, n);
        else std::fill_n(mono_.data() + pos, n, 0.0f);
        pos = end;
    };
    for (const auto meta : midi) {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) {
            renderTo(std::clamp(meta.samplePosition, 0, numSamples));
            kick_.noteOn(msg.getNoteNumber());
            active_ = true;
        }
    }
    renderTo(numSamples);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom(ch, 0, mono_.data(), numSamples);
}

juce::AudioProcessorEditor* KicksMachineProcessor::createEditor() { return new KicksMachineEditor(*this); }

void KicksMachineProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::ValueTree state("KicksMachineState");
    state.setProperty("version", 1, nullptr);
    juce::MemoryOutputStream stream(destData, false);
    state.writeToStream(stream);
}

void KicksMachineProcessor::setStateInformation(const void* data, int sizeInBytes) {
    const auto state = juce::ValueTree::readFromData(data, static_cast<size_t>(sizeInBytes));
    juce::ignoreUnused(state);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KicksMachineProcessor(); }
