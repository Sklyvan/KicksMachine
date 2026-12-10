#pragma once
// AllpassDisperser: cascade of identical 2nd-order allpasses with a group-delay bump at a set
// frequency (the "laser" / dispersion colour). BRIEF 6.1, DECISIONS D-052. Used by: color base, laser.
// Up to 32 stages in the live renderer and 128 in the reference render (renderer policy).
// SIMD over the sections in double (2 lanes on SSE2 and NEON, 4 with AVX2: simd::cascadeLanes,
// D-175), bit-exact against the scalar path on x64. The output is flushed in double, rounded to
// float and flushed again in float, so a rung-out tail is exact zero and never drives a
// downstream float block into subnormals (D-175).
// Each section is exactly allpass for its float coefficients (k2 from the rounded a1, a2, a3,
// D-175), so the cascade stays flat within 0.01 dB at low frequency, high pinch and 128 stages.
// Settings are note-on only (D-058): the setters store pending values and reset() (note-on) or
// prepare() applies them; process() never changes the coefficients, so a mid-note change cannot
// step them (a per-sample ramp through the pole solve would be costly). Non-finite values are
// ignored.

#include "dsp/SimdKernels.h"

#include <cstddef>

namespace km::dsp {

class AllpassDisperser {
public:
    static constexpr int kMaxStages = 128;
    static constexpr int kMaxLiveStages = 32;
    static constexpr float kMinPinch = 0.7f; // below about 0.6 a section has no bump at all
    static constexpr float kMaxPinch = 30.0f;
    // Registry range of disperser.spread (PR #5 schema v1, log, default 1); see pinchForSpread.
    static constexpr float kMinSpread = 0.1f;
    static constexpr float kMaxSpread = 10.0f;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    // Pending until the next reset() or prepare().
    void setStages(int stages) noexcept;      // 0 (bypass) to kMaxStages
    void setFrequency(float hz) noexcept;     // group-delay peak, clamped to [10 Hz, 0.45 fs]
    void setPinch(float q) noexcept;          // Q of each section, kMinPinch to kMaxPinch
    void setSpread(float spread) noexcept;    // setPinch(pinchForSpread(spread)) (D-177)
    /// Registry spread (bump width, kMinSpread to kMaxSpread, clamped) to pinch: a power law
    /// through (kMinSpread, kMaxPinch) and (kMaxSpread, kMinPinch); spread 1 gives 4.58 (D-177).
    static float pinchForSpread(float spread) noexcept;
    void setSimdPath(simd::Path p) noexcept;  // default simd::best(); unavailable paths resolve
    simd::Path simdPath() const noexcept { return path_; }

    /// Applied settings (the ones process() runs with).
    int stages() const noexcept { return stages_; }
    /// Digital pole pair r e^(+-j theta) of every section, for the applied settings.
    double poleRadius() const noexcept { return radius_; }
    double poleAngle() const noexcept { return theta_; }

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    void applySettings() noexcept;

    double sr_ = 48000.0;
    int stages_ = 8;                                  // applied
    int pendingStages_ = 8;                           // set, applied at the next reset()
    float pendingFreq_ = 1000.0f, pendingPinch_ = 2.0f;
    double radius_ = 0.0, theta_ = 0.0;
    bool pathSet_ = false;
    simd::Path path_ = simd::Path::Scalar;
    simd::AllpassCascade c_{};
};

} // namespace km::dsp
