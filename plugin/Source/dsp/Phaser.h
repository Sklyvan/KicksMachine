#pragma once
// Phaser: static high-resonance chain of identical 1st-order allpasses with zero-delay feedback.
// BRIEF 6.1, DECISIONS D-054, D-058. Used by: piep, tonal, industrial hollowing.
//
//   A(z) = ((a + z^-1) / (1 + a z^-1))^N,  a = (t - 1) / (t + 1),  t = tan(pi fb / fs)
//   chain input u = x + r HP(y) (solved without a unit delay),  y = A u
//   out = (1 - mix) x + mix y
// Each stage has phase -2 atan(tan(w / 2) / t), so at mix 0.5 the notches sit where the chain
// phase is an odd multiple of -pi: tan(w_m / 2) = t tan((2m + 1) pi / (2N)), for any resonance
// r >= 0 (the feedback only raises the peaks between them, to (2 - r) / (1 - r)).
// HP is a TPT one-pole high-pass at kFeedbackHighPassHz inside the loop: positive feedback through
// an allpass peaks at DC (1 / (1 - r), +34 dB at r = 0.98), and the high-pass takes that peak out,
// so DC (a shaper offset) passes at unity gain (D-058). The cutoff is 1 Hz because the phase of
// any loop filter near a notch is amplified by r / (1 - r): at 2 Hz the 40 Hz notch at r = 0.9
// already moves by 4%.
// The coefficient a and the resonance r are ramped per sample over 32 samples, so frequency and
// resonance changes mid-note do not zipper. Non-finite parameter values are ignored.

#include "dsp/ParamRamp.h"

#include <array>
#include <cstddef>

namespace km::dsp {

class Phaser {
public:
    static constexpr int kMaxStages = 12;
    static constexpr float kMaxResonance = 0.98f;
    static constexpr double kFeedbackHighPassHz = 1.0;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setStages(int n) noexcept;          // 1 to kMaxStages
    void setFrequency(float hz) noexcept;    // stage break frequency (90 degrees per stage), ramped
    void setResonance(float r) noexcept;     // 0 to kMaxResonance, ramped
    void setMix(float wet) noexcept;         // 0 to 1, ramped over 32 samples

    /// Predicted notch m (0-based) in Hz at mix 0.5, or a negative value if it does not exist.
    double notchHz(int m) const noexcept;

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    void updateLoop(float a, float r) noexcept;
    float coefficientFor(float hz) const noexcept;

    double sr_ = 48000.0;
    int stages_ = 6;
    float freq_ = 1000.0f;
    ParamRamp a_{0.0f};
    ParamRamp res_{0.0f};
    float loopScale_ = 1.0f; // 1 / (1 - r c a^N): solves the delay-free feedback loop
    float hpG_ = 0.0f;       // one-pole high-pass: G = g / (1 + g), g = tan(pi fc / fs)
    float hpC_ = 1.0f;       // 1 - G: HP(in) = c (in - state)
    float hpS_ = 0.0f;       // high-pass integrator state
    std::array<float, kMaxStages> s_{};
    ParamRamp mix_{0.5f};
};

} // namespace km::dsp
