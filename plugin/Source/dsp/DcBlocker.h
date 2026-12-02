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
