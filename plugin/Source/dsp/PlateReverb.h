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

#include "dsp/ParamRamp.h"
#include "dsp/PreDelay.h"
#include "dsp/ReverbDamping.h"

#include <array>
#include <cstddef>
#include <vector>

namespace km::dsp {

class PlateReverb {
public:
    static constexpr float kMinDecay = 0.5f; // calibrated range (D-073)
    static constexpr float kMaxDecay = 20.0f;
    static constexpr float kMinHfRatio = 0.05f;
    static constexpr float kMaxModDepthMs = 1.5f;
    static constexpr float kMaxModRateHz = 4.0f;
    static constexpr float kMaxPreDelayMs = 100.0f;
    static constexpr float kDefaultDampingHz = 3000.0f;

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;

    void setDecay(float t60Seconds) noexcept;
    void setHfDamping(float ratio) noexcept;           // high-frequency T60 / T60 at DC
    void setDampingFrequency(float hz) noexcept;       // shelf transition, 500 Hz to 16 kHz
    void setModulation(float depthMs, float rateHz) noexcept;
    void setPreDelayMs(float ms) noexcept { pre_.setDelayMs(ms); }
    void setBandwidthHz(float hz) noexcept;            // input one-pole low-pass
    void setMix(float wet) noexcept;

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept;

    float decayGain() const noexcept { return decay_; }

private:
    /// Ring buffer delay with power-of-two size; read(k) is the sample written k steps ago.
    struct Line {
        std::vector<float> buf = std::vector<float>(1, 0.0f);
        std::size_t mask = 0, pos = 0;
        void allocate(std::size_t maxDelay);
        void clear() noexcept;
        void write(float v) noexcept { buf[pos] = v; }
        float read(std::size_t k) const noexcept { return buf[(pos - k) & mask]; }
        void advance() noexcept { pos = (pos + 1) & mask; }
    };

    /// Allpass (-g + z^-M) / (1 - g z^-M): w = x + g d, y = d - g w.
    float allpass(Line& l, std::size_t m, float g, float x) noexcept;
    /// Same with a modulated fractional delay (first-order Thiran allpass interpolation).
    float allpassModulated(Line& l, float delay, float g, float x, float& thiran) noexcept;
    void updateDecay() noexcept;

    double sr_ = 48000.0;
    std::size_t maxBlock_ = 1;
    PreDelay pre_;
    std::vector<float> wet_;

    std::array<Line, 4> diff_;
    std::array<std::size_t, 4> diffLen_{};
    Line apL_, dlL1_, apL2_, dlL2_, apR_, dlR1_, apR2_, dlR2_;
    std::size_t apLLen_ = 0, dlL1Len_ = 0, apL2Len_ = 0, dlL2Len_ = 0;
    std::size_t apRLen_ = 0, dlR1Len_ = 0, apR2Len_ = 0, dlR2Len_ = 0;
    std::array<std::size_t, 14> taps_{};

    float bw_ = 0.8f, bwState_ = 0.0f;
    float thiranL_ = 0.0f, thiranR_ = 0.0f;
    float decay_ = 0.5f, db0_ = 1.0f, db1_ = 0.0f, da1_ = 0.0f, dampL_ = 0.0f, dampR_ = 0.0f;
    float t60_ = 2.0f, hfRatio_ = 1.0f, dampingHz_ = kDefaultDampingHz, bandwidthHz_ = 12000.0f;
    float depth_ = 0.0f, depthMs_ = 0.5f, rateHz_ = 1.0f;
    double lfoC_ = 1.0, lfoS_ = 0.0, rotC_ = 1.0, rotS_ = 0.0;
    std::size_t tick_ = 0;
    ParamRamp mix_{1.0f};
};

} // namespace km::dsp
