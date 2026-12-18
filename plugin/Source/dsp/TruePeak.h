#pragma once
// True-peak meter and true-peak safety limiter (P1-DSP-020, BRIEF 6.1 "true-peak safety clipper",
// DECISIONS D-252). Used by: every style (last stage of the output chain).
//
// TruePeakMeter: 4x oversampling true-peak detector with kicklab's interpolator
// (scipy.signal.resample_poly(x, 4, 1): 81 taps, Kaiser beta 5), at every sample rate. It reports the
// peak of what it was given (no zeros appended), never below the sample peak.
//
// TruePeakLimiter: lookahead limiter with the same 4x detection. Gain = sliding minimum of the
// per-4x-point requirement over the interpolator support plus the attack, a deficit release, and a
// box average across the attack, so the gain is at or below every requirement it covers and flat over
// the support of an isolated peak. The audio itself stays at the base rate. A small internal
// headroom absorbs the second-order effect of the gain ramp on the interpolated output.
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

namespace truepeak {
/// The 4x interpolator split into its phases: coef[p][u] multiplies x[m - 20 + u] for the 4x point
/// at time (m - 10) + p / 4. Phase 0 is the centre tap only (the other taps sit on sinc zeros).
struct Interp4 {
    std::array<std::array<double, 21>, 4> coef{};
};

/// 4x detector over chunks: the interpolated points of every sample are computed as axpy passes
/// across the chunk (independent per sample, the same per-sample sums for any chunking).
class Detector {
public:
    static constexpr std::size_t kHistory = 20;
    void prepare(std::size_t maxChunk);
    void reset() noexcept;
    std::size_t chunk() const noexcept { return chunk_; }
    /// k <= chunk() new samples x[m] (non-finite counts as 0). out[i] = the largest |value| of the 4x
    /// points at m - 10 .. m - 9.25 (when `combine`, the larger of that and out[i]).
    void run(const float* x, std::size_t k, double* out, bool combine) noexcept KM_REALTIME;

private:
    std::vector<double> lin_; // kHistory past samples, then the chunk
    std::vector<double> acc_; // three phases times chunk
    std::size_t chunk_ = 0;
};
} // namespace truepeak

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
    truepeak::Detector det_;
    std::vector<double> peaks_;
    std::uint64_t count_ = 0; // samples seen: 4x points before time 0 are not part of the signal
    double peak_ = 0.0;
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
    int latencySamples() const noexcept { return latency_; }
    /// Largest gain reduction in dB (positive) applied since reset().
    double maxGainReductionDb() const noexcept;

    /// In place, mono. Non-finite input samples are treated as 0.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    /// In place, two channels sharing one (linked) gain.
    void processStereo(float* left, float* right, std::size_t n) noexcept KM_REALTIME;

private:
    /// One chunk (at most the detector's chunk) in place, one or two channels.
    template <int Channels>
    void run(float* const* io, std::size_t n) noexcept KM_REALTIME;

    double ceilingDb_ = kDefaultCeilingDb;
    double limitLin_ = 1.0; // ceiling minus the internal headroom, linear
    double releaseCoef_ = 0.0;
    int latency_ = 0;
    int attack_ = 1;  // box length A
    int window_ = 1;  // sliding-minimum length A + 2 H (in 4x point groups)

    std::array<truepeak::Detector, 2> det_{};
    std::vector<double> peaks_;
    std::array<std::vector<float>, 2> delay_{};
    std::size_t delayPos_ = 0;
    std::int64_t index_ = 0; // detector group index c of the next requirement

    // Monotonic deque for the sliding minimum: (group index, requirement), ring of window_ + 1.
    std::vector<std::int64_t> dqIndex_;
    std::vector<double> dqValue_;
    std::size_t dqHead_ = 0, dqSize_ = 0;

    // Release (gain deficit 1 - g) and the box average across the attack.
    double deficit_ = 0.0;
    std::vector<double> box_;
    std::size_t boxPos_ = 0;
    double boxSum_ = 0.0;
    int boxNonZero_ = 0;
    double minGain_ = 1.0;
};

} // namespace km::dsp
