#pragma once
// AutomationLane: 3 to 5 breakpoints with tension driving any parameter over 0 to 2 s or 0 to 4
// beats after note-on (BRIEF 6.1 "automation lanes"; features P3-DSP-001, P3-DSP-002).
// Used by: krach knock, bounce, zaag punch, gated reverb, oscillator levels, automated EQ bells.
//
// Evaluation (DECISIONS D-045): built on Envelope (same tension shape as envelopes and drawn curves,
// recursive per-sample evaluation, one multiply-add per sample). While the lane runs, process()
// writes one value per sample and returns true; the consumer applies it per sample (no zipper).
// Once the last breakpoint is reached, or when the lane is disabled or not started, process()
// returns false without touching the buffer and the consumer reads value() once per block: an
// inactive lane costs one inline branch. Breakpoint k lands exactly on sample
// round(time_k * length * sampleRate) with exactly its value; output is block-size independent.
//
// Breakpoints, length and tempo are latched at note-on: a setter called while a note runs changes
// only the configured shape (and the queries below), the running note continues bit-identical and
// the change applies from the next noteOn(). The lane does not know what it targets: target() is an
// opaque parameter id for the engine's routing.

#include "dsp/Envelope.h"
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace km::dsp {

struct LaneBreakpoint {
    float time = 0.0f;    ///< position in [0, 1] of the lane length, non-decreasing
    float value = 0.0f;   ///< value in the target parameter's units
    float tension = 0.0f; ///< shape of the segment from this breakpoint to the next (-1..1, 0 linear)
};

class AutomationLane {
public:
    static constexpr std::size_t kMinBreakpoints = 3;
    static constexpr std::size_t kMaxBreakpoints = 5;
    static constexpr double kMaxSeconds = 2.0;
    static constexpr double kMaxBeats = 4.0;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept; ///< stops the lane (inactive) and returns to the first breakpoint value

    /// Returns false and keeps the previous shape unless 3..5 breakpoints with finite values,
    /// times in [0, 1] non-decreasing and tensions in [-1, 1].
    bool setBreakpoints(std::span<const LaneBreakpoint> bps) noexcept;
    std::size_t breakpointCount() const noexcept { return count_; }

    void setLengthSeconds(double seconds) noexcept; ///< clamped to [0, 2]
    void setLengthBeats(double beats, double bpm) noexcept; ///< beats clamped to [0, 4], bpm to [20, 999]
    bool tempoSynced() const noexcept { return tempoSynced_; }
    double lengthSeconds() const noexcept { return lengthSeconds_; }
    std::size_t lengthSamples() const noexcept; ///< configured (next note) length
    /// Sample index (after note-on) where breakpoint k lands, for the configured (next note) shape.
    std::size_t breakpointSample(std::size_t k) const noexcept;

    void setEnabled(bool on) noexcept { enabled_ = on; }
    bool enabled() const noexcept { return enabled_; }
    void setTarget(std::uint32_t parameterId) noexcept { target_ = parameterId; }
    std::uint32_t target() const noexcept { return target_; }

    void noteOn() noexcept;
    bool active() const noexcept { return running_; }

    /// Active: writes n per-sample values and returns true. Inactive: returns false and leaves out
    /// untouched (read value() once per block). Real-time safe.
    bool process(float* out, std::size_t n) noexcept KM_REALTIME {
        if (!running_) return false;
        return processActive(out, n);
    }

    /// Current value (end value once finished, first breakpoint value before any note-on).
    float value() const noexcept { return value_; }

    /// Analytic value t seconds after note-on for the configured shape (tests, UI drawing). Same
    /// samples as process() for a note started after the last change.
    double valueAt(double seconds) const noexcept;

private:
    bool processActive(float* out, std::size_t n) noexcept KM_REALTIME;
    void rebuild() noexcept;

    std::array<LaneBreakpoint, kMaxBreakpoints> bps_{{{0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}};
    std::size_t count_ = 3;
    std::array<std::size_t, kMaxBreakpoints> pos_{}; ///< breakpoint sample positions
    // Configured segments, copied into env_ at noteOn() (env_ holds the running note's latch).
    std::array<EnvSegment, kMaxBreakpoints> segs_{};
    std::size_t segCount_ = 0;
    Envelope env_;
    double sampleRate_ = 48000.0;
    double lengthSeconds_ = 1.0;
    bool tempoSynced_ = false;
    bool enabled_ = true;
    bool running_ = false;
    float value_ = 0.0f;
    std::uint32_t target_ = 0;
};

} // namespace km::dsp
