#include "dsp/Phaser.h"

#include "dsp/Simd.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

using simd::flushDenormal;

void Phaser::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    update();
    reset();
}

void Phaser::reset() noexcept {
    s_.fill(0.0f);
    mix_.snap(mix_.target());
}

void Phaser::setStages(int n) noexcept {
    n = std::clamp(n, 1, kMaxStages);
    for (int i = n; i < kMaxStages; ++i) s_[static_cast<std::size_t>(i)] = 0.0f;
    stages_ = n;
    update();
}

void Phaser::setFrequency(float hz) noexcept {
    freq_ = hz;
    update();
}

void Phaser::setResonance(float r) noexcept {
    res_ = std::clamp(r, 0.0f, kMaxResonance);
    update();
}

void Phaser::setMix(float wet) noexcept { mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); }

void Phaser::update() noexcept {
    const double f = std::clamp(static_cast<double>(freq_), 10.0, 0.45 * sr_);
    const double t = std::tan(std::numbers::pi * f / sr_);
    const double a = (t - 1.0) / (t + 1.0);
    a_ = static_cast<float>(a);
    const double g = std::pow(a, stages_);
    loopScale_ = static_cast<float>(1.0 / (1.0 - static_cast<double>(res_) * g));
}

double Phaser::notchHz(int m) const noexcept {
    const double frac = (2.0 * m + 1.0) / (2.0 * stages_);
    if (m < 0 || frac >= 0.5) return -1.0;
    const double f = std::clamp(static_cast<double>(freq_), 10.0, 0.45 * sr_);
    const double t = std::tan(std::numbers::pi * f / sr_) * std::tan(frac * std::numbers::pi);
    return sr_ / std::numbers::pi * std::atan(t);
}

void Phaser::process(float* data, std::size_t n) noexcept {
    const float a = a_, r = res_, scale = loopScale_;
    const auto stages = static_cast<std::size_t>(stages_);
    float* st = s_.data();
    for (std::size_t i = 0; i < n; ++i) {
        const float x = data[i];
        // Chain output = a^N u + S, where S is its response to the stored state alone.
        float sum = 0.0f;
        for (std::size_t k = 0; k < stages; ++k) sum = a * sum + st[k];
        const float u = (x + r * sum) * scale; // u = x + r y, solved without a unit delay
        float v = u;
        for (std::size_t k = 0; k < stages; ++k) {
            const float y = a * v + st[k]; // (a + z^-1) / (1 + a z^-1), transposed
            st[k] = flushDenormal(v - a * y);
            v = y;
        }
        const float m = mix_.next();
        data[i] = (1.0f - m) * x + m * v;
    }
}

} // namespace km::dsp
