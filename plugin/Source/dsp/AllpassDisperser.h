#pragma once
// AllpassDisperser: cascade of identical 2nd-order allpasses with a group-delay bump at a set
// frequency (the "laser" / dispersion colour). BRIEF 6.1, DECISIONS D-052. Used by: color base, laser.
// Up to 32 stages in the live renderer and 128 in the reference render (renderer policy).
// SIMD over the sections (4 lanes baseline, 8 with AVX2), bit-exact against the scalar path on x64.

#include "dsp/SimdKernels.h"

#include <cstddef>

namespace km::dsp {

class AllpassDisperser {
public:
    static constexpr int kMaxStages = 128;
    static constexpr int kMaxLiveStages = 32;
    static constexpr float kMinPinch = 0.7f; // below about 0.6 a section has no bump at all
    static constexpr float kMaxPinch = 30.0f;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setStages(int stages) noexcept;      // 0 (bypass) to kMaxStages
    void setFrequency(float hz) noexcept;     // group-delay peak, clamped to [10 Hz, 0.45 fs]
    void setPinch(float q) noexcept;          // Q of each section, kMinPinch to kMaxPinch
    void setSimdPath(simd::Path p) noexcept;  // default simd::best(); unavailable paths resolve
    simd::Path simdPath() const noexcept { return path_; }

    int stages() const noexcept { return stages_; }
    /// Digital pole pair r e^(+-j theta) of every section (after the next process or update call).
    double poleRadius() const noexcept { return radius_; }
    double poleAngle() const noexcept { return theta_; }
    void updateCoefficients() noexcept; // applies pending setter changes now (process does it too)

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    double sr_ = 48000.0;
    int stages_ = 8;
    float freq_ = 1000.0f, pinch_ = 2.0f;
    double radius_ = 0.0, theta_ = 0.0;
    bool dirty_ = true;
    bool pathSet_ = false;
    simd::Path path_ = simd::Path::Scalar;
    simd::AllpassCascade c_{};
};

} // namespace km::dsp
