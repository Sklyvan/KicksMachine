#pragma once
// STUB (P1-DSP-020, written test-first by the test-engineer): the API of the contract in
// docs/contracts/P1-DSP-020.md with pass-through processing. The dsp-engineer replaces the bodies
// (TruePeak.cpp) and keeps the signatures; DECISIONS D-252 explains the design.
//
// TruePeakMeter: ITU-R BS.1770-4 Annex 2 true-peak detector (4x polyphase, 48 taps) at every sample
// rate. TruePeakLimiter: lookahead peak limiter whose 4x detection guarantees the output true
// peak is at or below the ceiling for any input (BRIEF 6.1, "true-peak safety clipper").
#include "dsp/Realtime.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

class TruePeakMeter {
public:
    static constexpr double kFloorDb = -150.0;

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Accumulates the largest |interpolated| and |sample| value since reset(). Non-finite samples
    /// count as 0. Block partition never changes the result.
    void process(const float* data, std::size_t n) noexcept KM_REALTIME;
    double peakLinear() const noexcept { return peak_; }
    /// 20 log10(peakLinear()), kFloorDb for silence.
    double peakDb() const noexcept;

private:
    double peak_ = 0.0; // STUB: sample peak only
};

class TruePeakLimiter {
public:
    static constexpr double kDefaultCeilingDb = -0.1;
    static constexpr double kMinCeilingDb = -12.0;
    static constexpr double kMaxCeilingDb = 0.0;

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Clamped to [kMinCeilingDb, kMaxCeilingDb]; NaN keeps the current value.
    void setCeilingDb(double dbtp) noexcept;
    double ceilingDb() const noexcept { return ceilingDb_; }
    /// Whole samples between input and output, constant, at most 2 ms (the lookahead).
    int latencySamples() const noexcept { return 0; } // STUB: no lookahead
    /// Largest gain reduction in dB (positive) applied since reset().
    double maxGainReductionDb() const noexcept { return 0.0; }

    /// In place, mono. Non-finite input samples are treated as 0.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    /// In place, two channels sharing one (linked) gain.
    void processStereo(float* left, float* right, std::size_t n) noexcept KM_REALTIME;

private:
    double ceilingDb_ = kDefaultCeilingDb;
};

} // namespace km::dsp
