#pragma once
// CombFilter: static flanger / comb with a key-tracked fractional delay D = k / f0 and feedback.
// BRIEF 6.1, DECISIONS D-053. Used by: kloenk, gated, raw punch.
//
//   w[n] = x[n] + s g d[n],   d[n] = w[n - D],   c[n] = (w[n] + s d[n]) / 2   (the flanger)
//   y[n] = (1 - mix) x[n] + mix c[n]
//   C(z) = (1 + s z^-D) / (2 (1 - s g z^-D)),   s = +1 or -1 (polarity switch)
// Positive polarity: notches (true zeros, for any feedback) halfway between multiples of f0 / k,
// feedback peaks on the multiples. Negative polarity: the other way round (notch at DC).
// Mix 0 is the clean dry signal.
// process() uses a 1st-order Thiran allpass for the fractional part (static delay: exact DC
// group delay, unity magnitude, so the loop gain is g). processModulated() reads the delay per
// sample with 3rd-order Lagrange interpolation (|H| <= 1 for the centred interval, so also stable).
// Feedback and mix are ramped per sample over 32 samples, so changes mid-note do not zipper; a
// static delay change (note, ratio) applies at once and is meant for note-on. Non-finite
// parameter values are ignored, and a non-finite per-sample delay falls back to the static delay
// (D-058).

#include "dsp/ParamRamp.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

class CombFilter {
public:
    static constexpr float kMaxFeedback = 0.95f;
    static constexpr double kMaxDelaySeconds = 0.25;
    static constexpr double kMinDelaySamples = 2.0;

    void prepare(double sampleRate, int maxBlock) noexcept; // allocates the delay line
    void reset() noexcept;

    void setNoteHz(float f0) noexcept;           // key tracking
    void setDelayRatio(float k) noexcept;        // delay = k / f0 seconds
    void setDelaySamples(double d) noexcept;     // direct, overrides k / f0 until the next note or ratio change
    void setFeedback(float g) noexcept;          // 0 to kMaxFeedback, ramped over 32 samples
    void setNegativePolarity(bool negative) noexcept;
    void setMix(float wet) noexcept;             // 0 to 1, ramped over 32 samples

    /// Static delay in samples, clamped to [kMinDelaySamples, buffer].
    double delaySamples() const noexcept { return delay_; }

    void process(float* data, std::size_t n) noexcept; // static delay, Thiran
    /// Modulated delay: delaySamples[i] is the delay for sample i (clamped like delaySamples();
    /// a NaN or infinite entry uses delaySamples()).
    void processModulated(float* data, const float* delaySamples, std::size_t n) noexcept;

private:
    void updateDelay() noexcept;

    double sr_ = 48000.0;
    std::vector<float> buf_;
    std::size_t mask_ = 0, pos_ = 0;
    float f0_ = 55.0f, ratio_ = 1.0f, sign_ = 1.0f;
    double delay_ = 2.0, maxDelay_ = 2.0;
    std::size_t intDelay_ = 1;
    float thiranA_ = 0.0f, thiranU1_ = 0.0f, thiranY1_ = 0.0f;
    bool direct_ = false;
    double directDelay_ = 2.0;
    ParamRamp mix_{1.0f};
    ParamRamp feedback_{0.0f};
};

} // namespace km::dsp
