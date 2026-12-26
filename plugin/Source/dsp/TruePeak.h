#pragma once
// True-peak meter and true-peak safety limiter (P1-DSP-020, BRIEF 6.1 "true-peak safety clipper",
// DECISIONS D-252). Used by: every style (last stage of the output chain).
//
// TruePeakMeter: 4x oversampling true-peak detector with kicklab's interpolator
// (scipy.signal.resample_poly(x, 4, 1): 81 taps, Kaiser beta 5), at every sample rate. It reports the
// peak of what it was given (no zeros appended), never below the sample peak.
//
// TruePeakLimiter: two stages, both at the base rate with 4x detection.
//  1. Smoothing stage: per-4x-point requirement limit / peak (detection in float), sliding minimum
//     over the interpolator support plus the attack, a deficit release and a box average across the
//     attack, 0.15 dB under the ceiling. It does the audible limiting. Its gain ramp can leave 4x
//     peaks over the ceiling: the ramp error sum h_j (g_j - g_c) x_j is first order in the gain slope
//     (D-252, review of PR #32).
//  2. Verification stage: a correction gain that is constant on segments of 20 samples. The support
//     of every 4x point (20 samples) crosses at most one segment boundary, so every point's output is
//     exactly k Z (inside a segment) or k_a P_a + k_b P_b (across a boundary, P the partial sums of
//     the stage 1 output on each side). Segment gains are chosen in order, each the largest value
//     that keeps every point of its two boundaries and its inside at or below the ceiling while the
//     next segment keeps a feasible value (D-252 has the induction and the rounding budget). The
//     output true peak, read by the 81-tap 4x meter, is therefore at or below the ceiling for any
//     input, by construction. The stage is unity (bit-exact) wherever the first stage's output is
//     already legal; input whose 4x peak is under the ceiling minus 0.15 dB passes bit-exact.
//
// The stages can run in two objects (D-452): processSmoothingOnly() in one and processVerificationOnly()
// in another give the bits of process() in one. The live engine has a smoothing stage per note and one
// verification stage on the sum.
#include "dsp/Realtime.h"
#include "dsp/Simd.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

namespace truepeak {
/// Loads a stream in chunks and evaluates the three fractional phases of the 4x interpolator for
/// every sample's group: after load(x, k), lin()[i + u] = x[m - 20 + u] for the chunk sample i (time
/// m), and phases() gives the interpolated values at (m - 10) + p / 4, p = 1..3 (phase 0 is the sample
/// x[m - 10] itself). Same per-sample sums for any chunking.
class PhaseDetector {
public:
    static constexpr std::size_t kHistory = 20;
    void prepare(std::size_t maxChunk);
    void reset() noexcept;
    std::size_t chunk() const noexcept { return chunk_; }
    /// k <= chunk() samples; non-finite counts as 0.
    void load(const float* x, std::size_t k) noexcept KM_REALTIME;
    void phases(std::size_t k, double* p1, double* p2, double* p3) const noexcept KM_REALTIME;
    /// Keeps the last kHistory samples for the next chunk.
    void commit(std::size_t k) noexcept KM_REALTIME;
    const double* lin() const noexcept { return lin_.data(); }

private:
    std::vector<double> lin_; // kHistory past samples, then the chunk
    std::size_t chunk_ = 0;
};

/// The same three phases in float, for a detector that only steers a gain: out[i] is the value at
/// lin[i + 10] plus phase / 4 (phase 1 to 3), from lin[i + 1 .. i + 20]. Every path gives the same bits.
void steeringPhase(const float* lin, std::size_t n, int phase, float* out, simd::Path resolved) noexcept KM_REALTIME;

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
    truepeak::PhaseDetector det_;
    std::vector<double> scratch_; // three phases times the chunk
    std::uint64_t count_ = 0;     // samples seen: 4x points before time 0 are not part of the signal
    double peak_ = 0.0;
};

class TruePeakLimiter {
public:
    static constexpr double kDefaultCeilingDb = -0.1;
    static constexpr double kMinCeilingDb = -12.0;
    static constexpr double kMaxCeilingDb = 0.0;
    /// Length of the verification stage's constant-gain segments (at least the 20-sample support).
    static constexpr int kSegment = 20;

    // Explicit so the nothrow guarantee does not depend on how a compiler judges the member
    // initialisers (MSVC 14.52 reported the implicit one as potentially throwing); every member's
    // default constructor is noexcept.
    TruePeakLimiter() noexcept = default;

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept KM_REALTIME;
    /// Clamped to [kMinCeilingDb, kMaxCeilingDb]; NaN keeps the current value.
    /// Change it only at reset() or between renders. The verification stage assumes the previous
    /// segment's gain was chosen under the same ceiling, so a change during audio can mute one
    /// 20-sample segment (review of PR #32: a kick at +6 dB moved from -0.1 to -6 dBTP got segment
    /// gains of -5.5 dB, then silence, then -1.2 dB). D-252, BLOCKERS.
    void setCeilingDb(double dbtp) noexcept;
    double ceilingDb() const noexcept { return ceilingDb_; }
    /// Kernel path for the float sums (default: the fastest available). Every path gives the same bits.
    /// Not thread-safe: call before prepare() or between blocks, on the thread that calls process().
    void setSimdPath(simd::Path p) noexcept;
    simd::Path simdPath() const noexcept { return path_; }
    /// True when the AVX2 kernels run (the resolved path is AVX2).
    bool usesAvx2Kernels() const noexcept { return avx2_; }
    /// Whole samples between input and output, constant, at most 2 ms (the two lookaheads).
    int latencySamples() const noexcept { return latency1_ + latency2_; }
    /// Largest gain reduction in dB (positive) applied since reset(), both stages together.
    double maxGainReductionDb() const noexcept KM_REALTIME;

    /// In place, mono. Non-finite input samples are treated as 0.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    /// In place, two channels sharing one (linked) gain.
    void processStereo(float* left, float* right, std::size_t n) noexcept KM_REALTIME;
    /// The smoothing stage alone (D-452): the audible limiting, 0.15 dB under the ceiling. Its output can
    /// leave 4x peaks over the ceiling, so a verification stage has to follow. Non-finite input counts
    /// as 0. Output trails the input by smoothingLatencySamples(); mono only; do not mix with the other
    /// entry points without reset(). maxGainReductionDb() then reads this stage's own reduction.
    void processSmoothingOnly(float* data, std::size_t n) noexcept KM_REALTIME;
    int smoothingLatencySamples() const noexcept { return latency1_; }
    /// The verification stage alone, stage 1 bypassed (D-252, D-452). Its 4x bound holds for any finite
    /// input by construction, also input stage 1 never passes on. Output trails the input by
    /// verificationLatencySamples(); mono only; do not mix with the other entry points without reset().
    void processVerificationOnly(float* data, std::size_t n) noexcept KM_REALTIME;
    int verificationLatencySamples() const noexcept { return latency2_; }

private:
    static constexpr std::size_t kStraddleGroups = 19; // groups b - 10 .. b + 8 straddle boundary b
    static constexpr std::size_t kPairs = kStraddleGroups * 3 * 2;

    struct Segment {
        double maxInside = 0.0; // largest |value| of the points wholly inside (phase 0 included)
        double maxLeftPart = 0.0; // largest |P_a| of the points straddling its right boundary
        double gain = 1.0;
    };
    struct Boundary {
        // Index (channel * 3 + phase - 1) * 19 + group, group g = c - (b - 10) for the point c.
        std::array<double, kPairs> a{}; // P_a (samples before the boundary)
        std::array<double, kPairs> b{}; // P_b (samples from the boundary on)
        double maxWhole = 0.0;          // largest |P_a + P_b|: the points at gain 1 on both sides
    };

    template <int Channels>
    void run(float* const* io, std::size_t n) noexcept KM_REALTIME;
    template <int Channels>
    void stage1(float* const* io, std::size_t n) noexcept KM_REALTIME;
    template <int Channels>
    void stage2(float* const* io, std::size_t n) noexcept KM_REALTIME;
    template <int Channels>
    void endOfSegment(std::int64_t segment) noexcept KM_REALTIME;
    void decide(std::int64_t segment) noexcept KM_REALTIME;
    bool leftOk(const Boundary& left, double prev, double v, std::size_t pairs) const noexcept KM_REALTIME;
    /// Feasible interval of the next segment's gain for this segment's gain v (lo > hi: none).
    void nextRange(const Boundary& right, double v, double wMax, std::size_t pairs, double& lo, double& hi) const noexcept KM_REALTIME;

    double ceilingDb_ = kDefaultCeilingDb;
    double limitLin_ = 1.0; // stage 1 target: ceiling minus the internal headroom, linear
    double ceilLin_ = 1.0;  // stage 2 target: the ceiling, less a rounding margin
    double releaseCoef_ = 0.0;
    int latency1_ = 0;
    int latency2_ = 0;
    int attack_ = 1; // box length A
    int window_ = 1; // sliding-minimum length A + 2 H

    // Stage 1
    // Stage 1 detection in float: it only steers the gain, stage 2 checks the exact result.
    std::vector<float> lin1_[2];  // 20 past input samples, then the chunk
    std::vector<float> acc1_;     // one phase of the chunk
    std::vector<double> peaks_;
    std::vector<float> delay1_[2];
    std::size_t delay1Pos_ = 0;
    std::int64_t index_ = 0;
    std::vector<std::int64_t> dqIndex_;
    std::vector<double> dqValue_;
    std::size_t dqHead_ = 0, dqSize_ = 0;
    double deficit_ = 0.0;
    std::vector<double> box_;
    std::size_t boxPos_ = 0;
    double boxSum_ = 0.0;
    int boxNonZero_ = 0;
    std::vector<float> z_[2];   // stage 1 output of the chunk
    std::vector<double> g1_;    // stage 1 gain of the chunk

    // Stage 2
    // Previous and current segment of stage 1 output, then 8 zeros the masked tail lanes read.
    alignas(32) std::array<float, 2 * kSegment + 8> zbuf_[2]{};
    double segPeak0_ = 0.0;                       // largest |z| of the current segment
    std::vector<float> delay2_[2];
    std::vector<double> delayGain_;
    std::size_t delay2Pos_ = 0;
    std::int64_t zIndex_ = 0; // current segment of the stage 1 output
    std::size_t zPos_ = 0;    // next sample's place in it
    std::int64_t outSeg_ = 0; // segment of the next output sample
    std::int64_t outPos_ = 0; // its place in it (negative during the initial latency)
    std::array<Segment, 4> seg_;
    std::array<Boundary, 4> bnd_;
    double witness_ = 0.0; // a feasible gain for the next undecided segment (D-252 induction)
    double prevGain_ = 1.0;

    double minGain_ = 1.0;
    simd::Path path_ = simd::Path::Avx2; // requested; resolved in prepare() and setSimdPath()
    bool avx2_ = false;
};

} // namespace km::dsp
