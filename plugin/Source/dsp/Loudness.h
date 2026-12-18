#pragma once
// STUB (P1-DSP-020, written test-first by the test-engineer): the API of the contract in
// docs/contracts/P1-DSP-020.md with pass-through processing. The dsp-engineer replaces the bodies
// (Loudness.cpp) and keeps the signatures; DECISIONS D-252 explains the design.
//
// LoudnessMeter: K-weighted short-term loudness by the rule of tools/kicklab/features/loudness.py
// (maximum over 3 s windows, hop 100 ms, zero padded at both ends, channel powers added).
// LoudnessNormaliser: control-side gain that brings a whole render to a target short-term LUFS.
#include "dsp/Realtime.h"

#include <cstddef>

namespace km::dsp {

class LoudnessMeter {
public:
    static constexpr double kFloorLufs = -150.0; // silence and empty input, as kicklab DB_FLOOR

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Mono (or one channel). Non-finite samples count as 0. Block partition never changes the result.
    /// Use either process() or processStereo() between two reset() calls, not both.
    void process(const float* data, std::size_t n) noexcept KM_REALTIME;
    /// Two channels: their mean squares add (channel weight 1 each).
    void processStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME;
    /// Maximum short-term (3 s) loudness of everything processed since reset(), kFloorLufs if silent.
    double shortTermMaxLufs() const noexcept { return kFloorLufs; } // STUB
};

class LoudnessNormaliser {
public:
    static constexpr double kMinTargetLufs = -30.0;   // registry out.targetLufs range
    static constexpr double kMaxTargetLufs = 0.0;
    static constexpr double kDefaultTargetLufs = -8.0;
    static constexpr double kSilenceFloorLufs = -60.0; // measured at or below this: unity gain
    static constexpr double kMaxCutDb = -60.0;

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Clamped to [kMinTargetLufs, kMaxTargetLufs]; NaN keeps the current value.
    void setTargetLufs(double lufs) noexcept;
    double targetLufs() const noexcept { return target_; }
    /// Measure pass over the whole render (any number of calls), then gainDb() / process().
    void analyse(const float* data, std::size_t n) noexcept KM_REALTIME;
    void analyseStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME;
    double measuredLufs() const noexcept { return LoudnessMeter::kFloorLufs; } // STUB
    /// Gain in dB for the analysed render: max(target - measured, kMaxCutDb) (so at most 60 dB of boost:
    /// target 0 over the floor), 0 when measured is at or below kSilenceFloorLufs or not a number.
    double gainDb() const noexcept { return 0.0; } // STUB
    static double gainDbFor(double /*measuredLufs*/, double /*targetLufs*/) noexcept { return 0.0; } // STUB
    /// In place: multiplies by the linear gain; exactly 1 leaves the data bit-identical.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

private:
    double target_ = kDefaultTargetLufs;
};

} // namespace km::dsp
