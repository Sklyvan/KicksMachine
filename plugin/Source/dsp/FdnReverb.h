#pragma once
// FdnReverb: 8x8 feedback delay network reverb (feature P3-DSP-014). BRIEF 6.1, DECISIONS D-070
// to D-072. Used by: gated, kloenk, industrial, millennium and rumble styles (Reverb,
// GatedReverb, DistortedReverb).
//
//   x -> pre-delay -> 8 lines (short primes 7 to 40 ms, modulated, Thiran allpass reads)
//     -> per-line damping (Jot: first-order shelf per line, exact decay at DC and at high
//        frequencies above a fixed transition frequency, the same at every sample rate)
//     -> 8x8 orthogonal matrix (Hadamard / sqrt 8 by default, or Householder) -> back into the lines
//   y = (1 - mix) x + mix * sum of signed line outputs
// The lines are short, so arrivals pile up fast: a dense first 50 ms without input diffusers.
// The 8 lines run as one 8-wide vector on the SIMD layer (FdnKernels.h); every path is
// bit-identical. Mono in place. 100% wet capable (mix 1 has no dry path).
//
// FdnCore is the network alone, at any rate: DistortedReverb runs it oversampled with a loop
// shaper (P3-DSP-015).

#include "dsp/FdnKernels.h"
#include "dsp/FeedbackShaper.h"
#include "dsp/ParamRamp.h"
#include "dsp/PreDelay.h"
#include "dsp/ReverbDamping.h"
#include "dsp/Simd.h"

#include <array>
#include <cstddef>
#include <vector>

namespace km::dsp {

using simd::FdnMatrix;

class FdnCore {
public:
    static constexpr int kLines = 8;
    // T60 seconds. Below 0.2 s the lines (7 to 38 ms) recirculate too few times for a single
    // decay slope: 0.05 s measured 8 to 10% long with the EDC 7.8 dB off a straight line (D-073).
    static constexpr float kMinDecay = 0.2f;
    static constexpr float kMaxDecay = 20.0f;
    static constexpr float kMinHfRatio = 0.05f;  // HF T60 / LF T60
    static constexpr float kMaxModDepthMs = 2.0f;
    static constexpr float kMaxModRateHz = 8.0f;
    static constexpr float kDefaultDampingHz = 3000.0f;
    /// Nominal line lengths; prepare() rounds each to a distinct prime number of samples.
    static constexpr std::array<double, kLines> kLineMs = {7.1, 9.3, 11.9, 14.6, 18.1, 23.3, 29.6, 37.9};

    /// Allocates the delay memory for `rate` (Hz). Call off the audio thread.
    void prepare(double rate);
    void reset() noexcept;

    void setDecay(float t60Seconds) noexcept;            // low-frequency T60, kMinDecay to kMaxDecay
    void setHfDamping(float ratio) noexcept;             // high-frequency T60 / T60 at DC, kMinHfRatio to 1
    void setDampingFrequency(float hz) noexcept;         // shelf transition, 500 Hz to 16 kHz
    void setModulation(float depthMs, float rateHz) noexcept;
    void setMatrix(FdnMatrix m) noexcept { st_.matrix = m; }
    /// Loop shaper with drive >= 1 (feedback-safe shapes only, see FeedbackShaper.h). Only for an
    /// oversampled core (DistortedReverb): a shaper at the base rate would alias.
    void setLoopShape(LoopShape s, float drive) noexcept;
    void setSimdPath(simd::Path p) noexcept { path_ = simd::resolve(p); }

    /// out may alias in. Any n.
    void process(const float* in, float* out, std::size_t n) noexcept { simd::processFdn(path_, st_, ring_.data(), in, out, n); }

    int lineLength(int i) const noexcept { return len_[static_cast<std::size_t>(i)]; }
    double rate() const noexcept { return rate_; }
    float decay() const noexcept { return t60_; }
    /// T60 the damping filters give at `hz` (mean decay rate over the lines), for tests and UI.
    double designT60(double hz) const noexcept;

private:
    void updateDamping() noexcept;

    double rate_ = 48000.0;
    std::array<int, kLines> len_{};
    std::vector<simd::FdnFrame> ring_;
    simd::FdnState st_{};
    simd::Path path_ = simd::best();
    float t60_ = 1.0f, hfRatio_ = 1.0f, dampingHz_ = kDefaultDampingHz, depthMs_ = 0.0f, rateHz_ = 0.7f;
};

class FdnReverb {
public:
    static constexpr float kMaxPreDelayMs = 100.0f;

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;

    void setDecay(float t60Seconds) noexcept { core_.setDecay(t60Seconds); }
    void setHfDamping(float ratio) noexcept { core_.setHfDamping(ratio); }
    void setDampingFrequency(float hz) noexcept { core_.setDampingFrequency(hz); }
    void setModulation(float depthMs, float rateHz) noexcept { core_.setModulation(depthMs, rateHz); }
    void setPreDelayMs(float ms) noexcept { pre_.setDelayMs(ms); }
    void setMatrix(FdnMatrix m) noexcept { core_.setMatrix(m); }
    void setMix(float wet) noexcept; // 0 to 1, ramped over 32 samples
    void setSimdPath(simd::Path p) noexcept { core_.setSimdPath(p); }

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept;

    const FdnCore& core() const noexcept { return core_; }

private:
    PreDelay pre_;
    FdnCore core_;
    ParamRamp mix_{1.0f};
    std::vector<float> wet_;
    std::size_t maxBlock_ = 1;
};

} // namespace km::dsp
