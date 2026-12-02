#pragma once
// Phaser: static high-resonance chain of identical 1st-order allpasses with zero-delay feedback.
// BRIEF 6.1, DECISIONS D-054. Used by: piep, tonal, industrial hollowing.
//
//   A(z) = ((a + z^-1) / (1 + a z^-1))^N,  a = (t - 1) / (t + 1),  t = tan(pi fb / fs)
//   chain input u = x + r y (solved without a unit delay),  y = A u
//   out = (1 - mix) x + mix y
// Each stage has phase -2 atan(tan(w / 2) / t), so at mix 0.5 the notches sit where the chain
// phase is an odd multiple of -pi: tan(w_m / 2) = t tan((2m + 1) pi / (2N)), for any resonance
// r >= 0 (the feedback only raises the peaks between them, to (2 - r) / (1 - r)).

#include "dsp/ParamRamp.h"

#include <array>
#include <cstddef>

namespace km::dsp {

class Phaser {
public:
    static constexpr int kMaxStages = 12;
    static constexpr float kMaxResonance = 0.98f;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setStages(int n) noexcept;          // 1 to kMaxStages
    void setFrequency(float hz) noexcept;    // stage break frequency (90 degrees per stage)
    void setResonance(float r) noexcept;     // 0 to kMaxResonance
    void setMix(float wet) noexcept;         // 0 to 1, ramped over 32 samples

    /// Predicted notch m (0-based) in Hz at mix 0.5, or a negative value if it does not exist.
    double notchHz(int m) const noexcept;

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    double sr_ = 48000.0;
    int stages_ = 6;
    void update() noexcept;

    float freq_ = 1000.0f, res_ = 0.0f, a_ = 0.0f;
    float loopScale_ = 1.0f; // 1 / (1 - r a^N): solves the delay-free feedback loop
    std::array<float, kMaxStages> s_{};
    ParamRamp mix_{0.5f};
};

} // namespace km::dsp
