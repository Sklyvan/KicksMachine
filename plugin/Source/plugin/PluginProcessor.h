#pragma once
// JUCE AudioProcessor glue (P5-PLG-001, P5-PAR-001, P5-PLG-002, P5-PRE-001). It converts and copies only:
// the sound, the MIDI and tempo rules, the parameter mapping and the presets are in km::engine
// (KickEngine, HostParams, PresetLoader, Session), which never depends on JUCE. scripts/check_plugin_glue.py keeps it that way.

#include "engine/Favourites.h"
#include "engine/HostParams.h"
#include "engine/InstanceRenderThread.h"
#include "engine/KickEngine.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <string_view>

class KicksMachineProcessor final : public juce::AudioProcessor {
public:
    KicksMachineProcessor();
    ~KicksMachineProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    /// Frees the stored renders. Silence until the next prepareToPlay().
    void releaseResources() override { engine_.release(); }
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
    /// The loaded preset stays: a state holds host parameters only until P5-PLG-004.
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Message thread only from here on.

    /// Loads a preset of the catalogue: the engine gets it whole, then the host parameters follow. The
    /// kick that sounds is not changed. False, with nothing changed, for an unknown id or a refused load.
    bool loadPreset(std::string_view id);
    /// Called after every preset change; the open editor sets it.
    std::function<void()> onPresetChanged;

    /// The bundled presets, one catalogue for all instances.
    [[nodiscard]] static const km::engine::PresetCatalog& catalogue();
    /// For its diagnostics, read by the probe between two blocks.
    [[nodiscard]] const km::engine::KickEngine& engine() const noexcept { return engine_; }
    [[nodiscard]] const km::engine::Session& session() const noexcept { return session_; }
    /// Finds the settings folder at the first call, so a plugin scan touches no file.
    [[nodiscard]] km::engine::Favourites& favourites();
    /// In hostParams() order.
    [[nodiscard]] juce::RangedAudioParameter& hostParameter(std::size_t slot) const { return *hostParameters_[slot]; }

private:
    /// Messages handed to the engine per block. Only note-ons are, so the engine's own cap (256) and its
    /// drop counter decide first.
    static constexpr std::size_t kMaxEvents = 2 * km::engine::KickEngine::kMaxNoteOnsPerBlock;

    // Declaration order matters: what the engine uses goes above it, what uses the engine below it.
    km::engine::InstanceRenderThread renderThread_; ///< runs from prepareToPlay() to releaseResources()
    km::engine::KickEngine engine_{&renderThread_};
    km::engine::PresetLoader loader_{engine_};
    km::engine::Session session_{catalogue()};
    std::optional<km::engine::Favourites> favourites_;
    juce::AudioProcessorValueTreeState parameters_;
    std::array<juce::RangedAudioParameter*, km::engine::kMaxAutomatable> hostParameters_{}; ///< in hostParams() order
    std::array<std::atomic<float>*, km::engine::kMaxAutomatable> cached_{}; ///< in hostParams() order
    std::size_t parameterCount_ = 0;
    std::array<float, km::engine::kMaxAutomatable> values_{};
    std::array<km::engine::MidiEvent, kMaxEvents> events_{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineProcessor)
};
