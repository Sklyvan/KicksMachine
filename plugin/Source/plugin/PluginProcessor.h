#pragma once
// JUCE AudioProcessor glue (P0 skeleton). Parameters, state, cache and the full layer graph
// arrive in P5; DSP is in km::engine and never depends on JUCE.

#include "engine/KickRenderer.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

class KicksMachineProcessor final : public juce::AudioProcessor {
public:
    KicksMachineProcessor();
    ~KicksMachineProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    km::engine::KickRenderer kick_;
    std::vector<float> mono_;
    bool active_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineProcessor)
};
