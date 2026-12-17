#pragma once
// One-pole DC blocker, cutoff 5 to 10 Hz (BRIEF 6.1, P1-DSP-010). Use after every asymmetric stage
// and before the final clipper (KickRenderer: D-155). process() holds ScopedNoDenormals itself
// (D-154): the feedback term r * y1 decays into subnormals after the input stops.

#include "dsp/Denormals.h"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

class DcBlocker {
public:
    /// Supported domain of prepare() (debug-asserted): the rate it runs at, base or oversampled,
    /// is at least 44.1 kHz and the cutoff at most 10 Hz (BRIEF 6.1: 5 to 10 Hz).
    static constexpr double kMinSampleRate = 44100.0;
    static constexpr double kMaxCutoffHz = 10.0;
    /// Constant small-signal gain bound: at least 2 / (1 + r) over that whole domain (10 Hz at
    /// 44.1 kHz gives 1.000712 with r rounded to float) and for the unprepared state (1.0005).
    static constexpr double kSmallSignalGainBound = 1.0008;

    void prepare(double sampleRate, int /*maxBlock*/, double cutoffHz = 7.0) noexcept {
        assert(sampleRate >= kMinSampleRate && cutoffHz > 0.0 && cutoffHz <= kMaxCutoffHz &&
               "DcBlocker: outside the domain of kSmallSignalGainBound");
        r_ = static_cast<float>(std::exp(-2.0 * std::numbers::pi * cutoffHz / sampleRate));
        reset();
    }
    void reset() noexcept { x1_ = 0.0f; y1_ = 0.0f; }

    /// Peak (L-infinity) gain bound: the L1 norm of the impulse response, 1 + (1 - r) sum r^n = 2
    /// for any cutoff (a full-scale step from -1 to 1 passes as a jump of 2). A steady sine sees at
    /// most 2 / (1 + r). Used by NonlinearStage::liveQuality() (D-089).
    double peakGain() const noexcept { return 2.0; }

    /// Small-signal gain bound for liveQuality() (D-089): kSmallSignalGainBound, a constant, so a
    /// group's quality does not depend on the rate its blocker was last prepared at (PR #3 review
    /// round 7). At least nyquistGain() in every supported state. The peak level uses peakGain().
    static constexpr double smallSignalGain() noexcept { return kSmallSignalGainBound; }

    /// Largest |H| over frequency for the prepared state: H(z) = (1 - z^-1) / (1 - r z^-1) rises
    /// monotonically to 2 / (1 + r) at Nyquist (1.0005 unprepared, closer to 1 at the oversampled
    /// rate).
    double nyquistGain() const noexcept { return 2.0 / (1.0 + static_cast<double>(r_)); }

    void process(float* data, std::size_t n) noexcept {
        const ScopedNoDenormals noDenormals;
        float x1 = x1_, y1 = y1_;
        const float r = r_;
        for (std::size_t i = 0; i < n; ++i) {
            const float x = data[i];
            const float y = x - x1 + r * y1;
            x1 = x;
            y1 = y;
            data[i] = y;
        }
        x1_ = x1;
        y1_ = y1;
    }

    /// Same, with the output dead-zone flushed (DECISIONS D-078), for blocks with long decaying
    /// tails: without FTZ, r * y1 rounds back to the smallest subnormal forever, and with the
    /// add-subtract flush of D-051 it rounds back to the same tiny grid value. Identical to
    /// process() for |y| >= kTinyThreshold (-300 dBFS); silence in gives exact zeros out.
    void processFlushed(float* data, std::size_t n) noexcept {
        float x1 = x1_, y1 = y1_;
        const float r = r_;
        for (std::size_t i = 0; i < n; ++i) {
            const float x = data[i];
            const float y = flushTiny(x - x1 + r * y1);
            x1 = x;
            y1 = y;
            data[i] = y;
        }
        x1_ = x1;
        y1_ = y1;
    }

private:
    float r_ = 0.999f;
    float x1_ = 0.0f, y1_ = 0.0f;
};

} // namespace km::dsp
