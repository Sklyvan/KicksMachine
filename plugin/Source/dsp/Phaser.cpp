#include "dsp/Phaser.h"

#include "dsp/Denormals.h"
#include "dsp/Simd.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

using simd::flushDenormal;

void Phaser::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    const double g = std::tan(std::numbers::pi * std::min(kFeedbackHighPassHz, 0.45 * sr_) / sr_);
    hpG_ = static_cast<float>(g / (1.0 + g));
    hpC_ = 1.0f - hpG_;
    a_.snap(coefficientFor(freq_));
    reset();
}

void Phaser::reset() noexcept {
    s_.fill(0.0f);
    hpS_ = 0.0f;
    mix_.snap(mix_.target());
    a_.snap(a_.target());
    res_.snap(res_.target());
    updateLoop(a_.current(), res_.current());
}

void Phaser::setStages(int n) noexcept {
    n = std::clamp(n, 1, kMaxStages);
    for (int i = n; i < kMaxStages; ++i) s_[static_cast<std::size_t>(i)] = 0.0f;
    stages_ = n;
    updateLoop(a_.current(), res_.current());
}

// Non-finite parameter values are ignored (D-058).
void Phaser::setFrequency(float hz) noexcept {
    if (!std::isfinite(hz)) return;
    freq_ = hz;
    a_.setTarget(coefficientFor(hz));
}

void Phaser::setResonance(float r) noexcept {
    if (std::isfinite(r)) res_.setTarget(std::clamp(r, 0.0f, kMaxResonance));
}

void Phaser::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

float Phaser::coefficientFor(float hz) const noexcept {
    const double f = std::clamp(static_cast<double>(hz), 10.0, 0.45 * sr_);
    const double t = std::tan(std::numbers::pi * f / sr_);
    return static_cast<float>((t - 1.0) / (t + 1.0));
}

void Phaser::updateLoop(float a, float r) noexcept {
    float g = 1.0f;
    for (int k = 0; k < stages_; ++k) g *= a;
    // |r c a^N| <= r < 1, so the loop is always solvable.
    loopScale_ = 1.0f / (1.0f - r * hpC_ * g);
}

double Phaser::notchHz(int m) const noexcept {
    const double frac = (2.0 * m + 1.0) / (2.0 * stages_);
    if (m < 0 || frac >= 0.5) return -1.0;
    const double f = std::clamp(static_cast<double>(freq_), 10.0, 0.45 * sr_);
    const double t = std::tan(std::numbers::pi * f / sr_) * std::tan(frac * std::numbers::pi);
    return sr_ / std::numbers::pi * std::atan(t);
}

void Phaser::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    const auto stages = static_cast<std::size_t>(stages_);
    const float hpG = hpG_, hpC = hpC_;
    float hs = hpS_;
    float* st = s_.data();
    for (std::size_t i = 0; i < n; ++i) {
        if (a_.ramping() || res_.ramping()) {
            const float an = a_.next();
            const float rn = res_.next();
            updateLoop(an, rn);
        }
        const float a = a_.current(), r = res_.current(), scale = loopScale_;
        const float x = data[i];
        // Chain output y = a^N u + S, where S is its response to the stored state alone. The
        // feedback is HP(y) = c (y - hs), so u = x + r c (a^N u + S - hs) solves to:
        float sum = 0.0f;
        for (std::size_t k = 0; k < stages; ++k) sum = a * sum + st[k];
        const float u = (x + r * (hpC * (sum - hs))) * scale;
        float v = u;
        for (std::size_t k = 0; k < stages; ++k) {
            const float y = a * v + st[k]; // (a + z^-1) / (1 + a z^-1), transposed
            st[k] = flushDenormal(v - a * y);
            v = y;
        }
        // TPT one-pole high-pass state update with the chain output.
        const float hv = (v - hs) * hpG;
        hs = flushDenormal(hv + hs + hv);
        // Dry tap (D-164): x + 2 m (u - x), the chain input with the feedback faded in towards
        // mix 0.5. At mix 0.5 the output is (u + A u) / 2 = (1 + A) u / 2, a true zero wherever
        // the chain phase is an odd multiple of -pi, whatever the resonance and the loop
        // high-pass do to u. Mix 0 is the input untouched, mix 1 the chain output.
        const float m = mix_.next();
        // Flushed: the sum of on-grid states with off-grid coefficients can nearly cancel (D-444).
        data[i] = flushDenormal((1.0f - m) * (x + 2.0f * m * (u - x)) + m * v);
    }
    hpS_ = hs;
}

} // namespace km::dsp
