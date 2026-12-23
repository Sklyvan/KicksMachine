#pragma once
// KickEngine: the JUCE-free facade between a host and the kick voice (features P5-PLG-001,
// P5-PAR-001 and P5-PLG-002; D-421, D-422, D-423). The plugin glue only converts and copies.
//
// Signal: KickVoice at the Live quality, then dsp::TruePeakLimiter at -0.1 dBTP as the last stage.
// The voice primes its own latency away, so the reported latency is the limiter's alone (75 samples
// at 48 kHz), constant for a sample rate.
//
// Threads: the constructor, prepare(), publish() and latencySamples() run off the audio thread
// (prepare() never while processBlock() runs; publish() at any time, from any thread). processBlock(),
// reset() and the diagnostics belong to the audio thread: no allocation, lock or I/O.
//
// Values: the automatable parameters always come from the host array, a published snapshot supplies
// the internal parameters and the macros. Drawn curves travel in the snapshot, but KickVoice has no
// input for them yet, so they do not sound. Parameter and tempo changes are heard from the next
// note-on; a sounding kick is never changed.
//
// Notes: every note-on starts a one-shot kick at its sample offset, on any channel. Note-off, velocity
// 0 and every other message are ignored. In a zero-length block a note starts on the next sample.
//
// Block size: the output does not depend on how the host cuts the stream. The end of a kick is looked
// for on a 32-sample grid counted from the last note-on, so the idle point is the same sample for every
// block size. When idle, the output is exactly zero and neither the voice nor the limiter runs.

#include "dsp/Realtime.h"
#include "dsp/TruePeak.h"
#include "engine/KickVoice.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::engine {

class RenderExecutor; ///< render worker seam (D-413, P4-CCH-007)

/// One short MIDI message at a sample offset inside the block.
struct MidiEvent {
    std::int32_t offset = 0;
    std::uint8_t status = 0, data1 = 0, data2 = 0;
};

class KickEngine {
public:
    static constexpr std::size_t kMaxNoteOnsPerBlock = 256;
    static constexpr double kMinSampleRate = 44100.0;
    static constexpr double kMaxSampleRate = 192000.0;
    static constexpr double kCeilingDb = -0.1;

    KickEngine();

    /// Allocates. False outside 44.1 to 192 kHz: processBlock() then writes silence. A maxBlock below 1
    /// counts as 1; processBlock() takes blocks of any size whatever maxBlock was.
    bool prepare(double sampleRate, int maxBlock);
    /// Hands over internal parameters, macros and curves; taken at the start of the next block.
    void publish(const EngineSnapshot& snapshot) { handoff_.publish(snapshot); }
    /// The limiter's; 0 before the first prepare() and after a failed one.
    [[nodiscard]] int latencySamples() const noexcept { return latency_; }

    /// Writes numSamples samples to mono. hostValues: hostParams().size() plain values in that order.
    /// bpm: the host tempo, NaN when the host gives none (the last one stays, 120 before any).
    void processBlock(float* mono, std::size_t numSamples, const float* hostValues, double bpm,
                      const MidiEvent* events, std::size_t numEvents) noexcept KM_REALTIME;
    /// Silence at once, no fade. Values and tempo stay.
    void reset() noexcept KM_REALTIME;

    // Diagnostics, read on the audio thread.
    [[nodiscard]] bool isIdle() const noexcept { return state_ == State::Idle; }
    [[nodiscard]] const ParamValues& effectiveValues() const noexcept { return effective_; }
    [[nodiscard]] std::uint64_t subBlocksRendered() const noexcept { return voice_.subBlocksRendered(); }
    [[nodiscard]] std::uint64_t setParamsCalls() const noexcept { return setParamsCalls_; }
    [[nodiscard]] std::uint64_t droppedNoteOns() const noexcept { return droppedNoteOns_; }
    [[nodiscard]] double maxGainReductionDb() const noexcept { return limiter_.maxGainReductionDb(); }

private:
    enum class State : std::uint8_t {
        Idle,     ///< zeros, no work
        Sounding, ///< the voice renders
        Flushing, ///< the voice has ended, the limiter's delay line runs out
    };
    struct Note {
        std::size_t offset = 0;
        std::uint8_t note = 0, velocity = 0;
    };

    void updateValues(const float* hostValues) noexcept KM_REALTIME;
    /// Fills notes_ with the block's note-ons in offset order; returns how many.
    std::size_t collectNotes(const MidiEvent* events, std::size_t numEvents, std::size_t numSamples) noexcept KM_REALTIME;
    void startNote(const Note& note) noexcept KM_REALTIME;
    /// Renders n samples: voice, limiter and the change to idle.
    void render(float* out, std::size_t n) noexcept KM_REALTIME;

    KickVoice voice_;
    dsp::TruePeakLimiter limiter_;
    PresetHandoff handoff_;
    [[maybe_unused]] RenderExecutor* executor_ = nullptr; ///< no worker in wave 1 (D-413)

    ParamValues base_;      ///< snapshot values with the host values written over them
    ParamValues effective_; ///< base_ after the macros
    MacroSet macros_{};
    std::array<float, kMaxAutomatable> hostValues_{}; ///< the previous block's host array
    std::array<std::size_t, kMaxAutomatable> hostIndex_{}; ///< registry index of each host slot
    std::size_t hostCount_ = 0;
    bool haveHostValues_ = false;
    bool pendingParams_ = true; ///< effective_ has not reached the voice yet

    std::array<Note, kMaxNoteOnsPerBlock> notes_{};
    double bpm_ = 120.0;
    State state_ = State::Idle;
    std::size_t gridPos_ = 0;  ///< samples since the last note-on, modulo KickVoice::kSubBlock
    std::size_t flushLeft_ = 0; ///< Flushing: samples until the limiter holds only zeros
    int latency_ = 0;
    bool prepared_ = false;
    std::uint64_t setParamsCalls_ = 0;
    std::uint64_t droppedNoteOns_ = 0;
};

} // namespace km::engine
