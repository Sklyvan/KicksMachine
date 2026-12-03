#pragma once
// BandLimit: keeps a signal out of the oversampler's transition band at rates below 48 kHz
// (DECISIONS D-086). BRIEF 6.2. Used by: DistortedReverb (loop input).
//
// The half-band designs are normalised (D-015): their passband ends at 20 kHz at 48 kHz but at
// 18.4 kHz at 44.1 kHz, so tones between 18.4 and 20 kHz leave images in the transition band. A
// shaper inside a feedback loop mixes tone and image and the loop resonance lifts the product
// (P3-DSP-026C family). Below kMaxActiveRate this block runs an order-5 elliptic low-pass
// (BandLimitCoeffs.h, from tools/dsp_design/design_band_limit.py): flat within 0.1 dB to 17.5 kHz,
// at least 50 dB down from 19.9 kHz at 44.1 kHz, edges scaled with the rate. At 48 kHz and above
// it is a bypass (bit-exact). Minimum phase, not counted in any latency report.
//
// Float coefficients and state, transposed direct form II, dead-zone flush on the state (D-078).

#include "dsp/BandLimitCoeffs.h"
#include "dsp/Denormals.h"

#include <array>
#include <cstddef>

namespace km::dsp {

class BandLimit {
public:
    /// Rates below this get the filter; 48 kHz and up pass the signal through unchanged.
    static constexpr double kMaxActiveRate = 47000.0;
    static constexpr std::size_t kSections = bandlimit::kSections.size();

    void prepare(double sampleRate) noexcept {
        active_ = sampleRate < kMaxActiveRate;
        reset();
    }
    void reset() noexcept { s_ = {}; }
    bool active() const noexcept { return active_; }

    /// In place, any n.
    void process(float* data, std::size_t n) noexcept {
        if (!active_) return;
        for (std::size_t i = 0; i < n; ++i) {
            float v = data[i];
            for (std::size_t k = 0; k < kSections; ++k) {
                const auto& c = bandlimit::kSections[k];
                const float y = c[0] * v + s_[k][0];
                s_[k][0] = flushTiny(c[1] * v - c[3] * y + s_[k][1]);
                s_[k][1] = flushTiny(c[2] * v - c[4] * y);
                v = y;
            }
            data[i] = v;
        }
    }

private:
    std::array<std::array<float, 2>, kSections> s_{};
    bool active_ = false;
};

} // namespace km::dsp
