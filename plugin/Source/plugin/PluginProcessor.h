#pragma once
// JUCE AudioProcessor glue (P5-PLG-001, P5-PAR-001, P5-PLG-002, P5-PRE-001). It converts and copies only:
// the sound, the MIDI and tempo rules, the parameter mapping and the presets are in km::engine
// (KickEngine, HostParams, PresetLoader, SessionController), which never depends on JUCE. scripts/check_plugin_glue.py keeps it that way.

#include "engine/Favourites.h"
#include "engine/HostParams.h"
#include "engine/HostPoints.h"
#include "engine/KickEngine.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/RenderPool.h"
#include "engine/Session.h"
#include "engine/SessionController.h"
#include "plugin/HostPointReader.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <string_view>

class KicksMachineProcessor final : public juce::AudioProcessor,
                                    public km::plugin::HostPointReceiver,
                                    private juce::AsyncUpdater {
public:
    KicksMachineProcessor();
    ~KicksMachineProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    /// Frees the stored renders. Silence until the next prepareToPlay().
    void releaseResources() override { engine_.release(); }
    void reset() KM_REALTIME override { engine_.reset(); }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    /// Asks isNonRealtime() every time and only chooses (P4-CCH-009). playLive() and the other audio callbacks
    /// are KM_REALTIME: RealtimeSanitizer checks all they call, JUCE's code included (P5-PLG-009, D-478).
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    /// Silence. The kick in progress is dropped, so none resumes when the bypass ends.
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) KM_REALTIME override;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override; ///< in PluginEditor.cpp, the only way to the window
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

    /// The whole state (D-485, D-540): preset, macros and every value. Any thread but the audio thread.
    void getStateInformation(juce::MemoryBlock& destData) override;
    /// Restores it, or one of an older version. Refused input changes nothing. Any thread but the audio
    /// thread; complete on return. The kick that sounds is not changed.
    void setStateInformation(const void* data, int sizeInBytes) override;
    /// The preset that is loaded, at this moment. Any thread but the audio thread.
    [[nodiscard]] km::engine::Session session() const { return controller_.session(); }

    /// The host values as the next block reads them, plain, in hostParams() order. Any thread.
    void readHostParameters(float* values) const noexcept;

    /// The note played last, also that of a restored set; nothing before the first. Any thread but the audio thread.
    [[nodiscard]] std::optional<int> lastNote() {
        const auto recent = loader_.recentNotes();
        return recent.count > 0 ? std::optional<int>(recent.notes[0]) : std::nullopt;
    }
    /// The tempo the host gave last, 120 before any. Any thread.
    [[nodiscard]] double hostBpm() const noexcept { return hostBpm_.load(std::memory_order_relaxed); }

    void addHostPoints(const juce::AudioProcessorParameter& parameter, const km::engine::PointQueue& queue) noexcept KM_REALTIME override;
    void clearHostPoints() noexcept KM_REALTIME override { points_.clear(); }

    // Message thread only from here on.

    /// Loads a preset of the catalogue: the engine gets it whole, then the host parameters follow. The
    /// kick that sounds is not changed. False, with nothing changed, for an unknown id or a refused load.
    bool loadPreset(std::string_view id);
    /// Called after every preset change and restore; the open editor sets it.
    std::function<void()> onPresetChanged;

    /// The bundled presets, one catalogue for all instances.
    [[nodiscard]] static const km::engine::PresetCatalog& catalogue();
    /// For its diagnostics, read by the probe between two blocks.
    [[nodiscard]] const km::engine::KickEngine& engine() const noexcept { return engine_; }
    /// Finds the settings folder at the first call, so a plugin scan touches no file.
    [[nodiscard]] km::engine::Favourites& favourites();
    /// In hostParams() order.
    [[nodiscard]] juce::RangedAudioParameter& hostParameter(std::size_t slot) const { return *hostParameters_[slot]; }

private:
    /// What a block brings besides its values: the tempo (NaN: none from the host) and how many of events_.
    struct Input {
        double bpm = std::numeric_limits<double>::quiet_NaN();
        std::size_t events = 0;
    };
    void playLive(juce::AudioBuffer<float>&, const juce::MidiBuffer&) KM_REALTIME;
    /// Renders what is missing before it plays, so it allocates and takes its time.
    void playOffline(juce::AudioBuffer<float>&, const juce::MidiBuffer&);
    /// Fills values_ and events_. A block call of the loader must follow.
    Input readInput(const juce::MidiBuffer&) KM_REALTIME;
    static void copyToAllChannels(juce::AudioBuffer<float>&) KM_REALTIME;
    void writeHostParameters(const float* values, km::engine::SessionController::Write how);
    void handleAsyncUpdate() override {
        if (onPresetChanged) onPresetChanged();
    }

    /// Messages handed to the engine per block. Only note-ons are, so the engine's own cap (256) and its
    /// drop counter decide first.
    static constexpr std::size_t kMaxEvents = 2 * km::engine::KickEngine::kMaxNoteOnsPerBlock;

    // Declaration order matters: what the engine uses goes above it, what uses the engine below it.
    km::engine::PooledExecutor renders_; ///< a share of the render pool of all instances (P4-CCH-008)
    km::engine::KickEngine engine_{&renders_};
    km::engine::PresetLoader loader_{engine_};
    km::engine::SessionController controller_{
        loader_, catalogue(), {[this](float* v) { readHostParameters(v); },
                               [this](const float* v, auto how) { writeHostParameters(v, how); }}};
    std::optional<km::engine::Favourites> favourites_;
    juce::AudioProcessorValueTreeState parameters_;
    std::array<juce::RangedAudioParameter*, km::engine::kMaxAutomatable> hostParameters_{}; ///< in hostParams() order
    std::array<std::atomic<float>*, km::engine::kMaxAutomatable> cached_{}; ///< in hostParams() order
    std::size_t parameterCount_ = 0;
    std::array<std::size_t, km::engine::kMaxAutomatable> slotOf_{}; ///< by JUCE's parameter index
    std::array<float, km::engine::kMaxAutomatable> values_{};
    km::engine::HostPoints points_;
    std::atomic<double> hostBpm_{120.0}; ///< for the window; the engine keeps its own
    static_assert(std::atomic<double>::is_always_lock_free);
    std::array<km::engine::MidiEvent, kMaxEvents> events_{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineProcessor)
};
