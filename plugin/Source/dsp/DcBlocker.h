#pragma once
// One-pole DC blocker, cutoff 5 to 10 Hz (BRIEF 6.1). Use after every asymmetric stage
// and before the final clipper.

#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

class DcBlocker {
public:
    void prepare(double sampleRate, int /*maxBlock*/, double cutoffHz = 7.0) noexcept {
        r_ = static_cast<float>(std::exp(-2.0 * std::numbers::pi * cutoffHz / sampleRate));
        reset();
    }
    void reset() noexcept { x1_ = 0.0f; y1_ = 0.0f; }

    /// Peak (L-infinity) gain bound: the L1 norm of the impulse response, 1 + (1 - r) sum r^n = 2
    /// for any cutoff (a full-scale step from -1 to 1 passes as a jump of 2). A steady sine sees at
    /// most 2 / (1 + r). Used by NonlinearStage::liveQuality() (D-089).
    double peakGain() const noexcept { return 2.0; }

    /// Small-signal gain bound: the largest |H| over frequency. H(z) = (1 - z^-1) / (1 - r z^-1)
    /// rises monotonically to 2 / (1 + r) at Nyquist (1.0005 at 7 Hz and 44.1 kHz, closer to 1 at
    /// the oversampled rate). liveQuality() multiplies the composite small-signal gain by it
    /// (D-089); the peak level uses peakGain().
    double smallSignalGain() const noexcept { return 2.0 / (1.0 + static_cast<double>(r_)); }

    void process(float* data, std::size_t n) noexcept {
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

private:
    float r_ = 0.999f;
    float x1_ = 0.0f, y1_ = 0.0f;
};

} // namespace km::dsp
