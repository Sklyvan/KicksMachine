#pragma once
// PlateReverb: Dattorro plate (J. Dattorro, "Effect Design Part 1", JAES 1997), the alternative
// reverb colour (feature P3-DSP-017). BRIEF 6.1, DECISIONS D-073. Used by: Reverb, GatedReverb.
//
//   x -> pre-delay -> bandwidth one-pole -> 4 input allpass diffusers
//     -> figure-eight tank: each half = modulated allpass -> delay -> damping -> decay
//        -> allpass -> delay -> decay -> into the other half
//   y = (1 - mix) x + mix * (left + right output taps) / 2
// Delays are Dattorro's (at 29761 Hz) scaled to the sample rate. The decay gain comes from the
// requested T60 through the tank's effective loop time (calibrated, D-073); a damping shelf per
// tank half (ReverbDamping.h) gives T60 * ratio above its transition frequency. Modulated
// allpasses read with first-order Thiran allpass interpolation (lossless, as Dattorro advises).
// Scalar (serial structure). Mono in place, 100% wet capable.
// Parameter changes never step (D-087): the decay gain, the damping shelf, the modulation depth and
// the input bandwidth move to their new values over kRampSeconds (10 ms), per sample; reset() and
// prepare() land on the targets at once.
// All delays lie one behind the other in a single ring, each at its own offset from the write
// position. Size (D-678) scales them, the decay time stays; it takes effect at the next reset(). The
// memory can come from the owner, so that two reverbs that never sound together share it.

#include "dsp/ParamRamp.h"
#include "dsp/PreDelay.h"
#include "dsp/Realtime.h"
#include "dsp/ReverbDamping.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace km::dsp {

class PlateReverb {
public:
    static constexpr float kMinDecay = 0.55f; // shortest T60 within 10% for every modulation setting (D-073)
    static constexpr float kMaxDecay = 20.0f;
    static constexpr float kMinHfRatio = 0.05f;
    static constexpr float kMinSize = 0.5f;
    static constexpr float kMaxModDepthMs = 1.5f;
    static constexpr float kMaxModRateHz = 4.0f;
    static constexpr float kMaxPreDelayMs = 100.0f;
    static constexpr float kDefaultDampingHz = 3000.0f;
    static constexpr double kRampSeconds = 0.010; // parameter ramp (D-087)

    /// Allocates the delay memory for sizes up to maxSize, or takes `shared`, which holds at least
    /// samplesFor() floats and outlives this object. Call off the audio thread. With shared memory a
    /// copy is no independent reverb, and reset() must precede every use after another owner wrote to it.
    void prepare(double sampleRate, int maxBlock, double maxSize = 1.0, std::span<float> shared = {});
    static std::size_t samplesFor(double sampleRate, double maxSize) noexcept; // a power of two
    void reset() noexcept;

    /// Factor on every delay, kMinSize to prepare()'s maxSize, from the next reset() on.
    void setSize(float factor) noexcept;
    void setDecay(float t60Seconds) noexcept;
    void setHfDamping(float ratio) noexcept;           // high-frequency T60 / T60 at DC
    void setDampingFrequency(float hz) noexcept;       // shelf transition, 500 Hz to 16 kHz
    void setModulation(float depthMs, float rateHz) noexcept;
    void setPreDelayMs(float ms) noexcept { pre_.setDelayMs(ms); }
    void setBandwidthHz(float hz) noexcept;            // input one-pole low-pass
    void setMix(float wet) noexcept;

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

    /// Tank decay gain for the current settings (the value a running ramp ends on).
    float decayGain() const noexcept { return decay_.target; }

private:
    /// The delays in the order they lie in the ring.
    enum : std::size_t { kDiff0, kApL = 4, kDlL1, kApL2, kDlL2, kApR, kDlR1, kApR2, kDlR2, kNumLines };
    using Lengths = std::array<std::size_t, kNumLines>;
    static Lengths lengthsFor(double sampleRate, double size) noexcept;
    /// Samples a delay needs in the ring beyond its length: the interpolator's second tap, and the
    /// excursion of the modulated allpasses.
    static std::size_t spare(std::size_t line, double sampleRate) noexcept;
    void layOutLines() noexcept;

    /// One delay for the current sample: read(k) is the sample written k steps ago.
    struct Line {
        float* ring;
        std::size_t mask, at;
        void write(float v) const noexcept { ring[at & mask] = v; }
        float read(std::size_t k) const noexcept { return ring[(at - k) & mask]; }
    };

    /// Allpass (-g + z^-M) / (1 - g z^-M): w = x + g d, y = d - g w.
    float allpass(const Line& l, std::size_t m, float g, float x) noexcept;
    /// Same with a modulated fractional delay (first-order Thiran allpass interpolation).
    float allpassModulated(const Line& l, float delay, float g, float x, float& thiran) noexcept;
    void updateDecay() noexcept;

    /// A value that moves linearly to its target over the shared ramp (D-087).
    struct Smoothed {
        float cur = 0.0f, target = 0.0f, step = 0.0f;
        void snap() noexcept {
            cur = target;
            step = 0.0f;
        }
    };
    /// Restarts the ramp of every smoothed value from where it is to its target.
    void startRamp() noexcept;
    void advanceRamp() noexcept;

    double sr_ = 48000.0;
    std::size_t maxBlock_ = 1;
    PreDelay pre_;
    std::vector<float> wet_;

    std::vector<float> ring_ = std::vector<float>(1, 0.0f);
    std::span<float> shared_{};
    float* ring() noexcept { return shared_.empty() ? ring_.data() : shared_.data(); }
    std::size_t mask_ = 0, pos_ = 0, used_ = 1; // used_: samples of the ring that the delays take
    Lengths len_{}, base_{};
    float size_ = 1.0f, sizeTarget_ = 1.0f, maxSize_ = 1.0f;
    std::array<std::size_t, 14> taps_{};

    Smoothed bw_{0.8f, 0.8f}, decay_{0.5f, 0.5f}, db0_{1.0f, 1.0f}, db1_, da1_, depth_;
    std::uint32_t rampLeft_ = 0, rampSamples_ = 480;
    float bwState_ = 0.0f;
    float thiranL_ = 0.0f, thiranR_ = 0.0f;
    float dampL_ = 0.0f, dampR_ = 0.0f;
    float t60_ = 2.0f, hfRatio_ = 1.0f, dampingHz_ = kDefaultDampingHz, bandwidthHz_ = 12000.0f;
    float depthMs_ = 0.5f, rateHz_ = 1.0f;
    double lfoC_ = 1.0, lfoS_ = 0.0, rotC_ = 1.0, rotS_ = 0.0;
    std::size_t tick_ = 0;
    ParamRamp mix_{1.0f};
};

} // namespace km::dsp
