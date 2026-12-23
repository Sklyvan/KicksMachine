#pragma once
// JUCE AudioProcessor glue (P5-PLG-001, P5-PAR-001, P5-PLG-002). It converts and copies only: the
// sound, the MIDI and tempo rules and the parameter mapping are in km::engine (KickEngine, HostParams),
// which never depends on JUCE. scripts/check_plugin_glue.py keeps it that way.

#include "engine/HostParams.h"
#include "engine/KickEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <limits>

class KicksMachineProcessor final : public juce::AudioProcessor {
public:
    KicksMachineProcessor();
    ~KicksMachineProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine_.reset(); }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    /// Silence. The kick in progress is dropped, so none resumes when the bypass ends.
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    /// A beat-held kick at 20 BPM can last tens of seconds, and the exact figure depends on the snapshot
    /// the audio thread owns: the host is told to keep processing. An idle block costs next to nothing.
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    /// Minimal state (D-422): a version and every host parameter by key and plain value. Full state is
    /// P5-PLG-004, which must keep loading this format.
    void getStateInformation(juce::MemoryBlock& destData) override;
    /// Every host parameter gets its saved value, or its default when the state does not hold a usable one.
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    /// Messages handed to the engine per block. Only note-ons are, so the engine's own cap (256) and its
    /// drop counter decide first.
    static constexpr std::size_t kMaxEvents = 2 * km::engine::KickEngine::kMaxNoteOnsPerBlock;

    km::engine::KickEngine engine_;
    juce::AudioProcessorValueTreeState parameters_;
    std::array<std::atomic<float>*, km::engine::kMaxAutomatable> cached_{}; ///< in hostParams() order
    std::size_t parameterCount_ = 0;
    std::array<float, km::engine::kMaxAutomatable> values_{};
    std::array<km::engine::MidiEvent, kMaxEvents> events_{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineProcessor)
};
