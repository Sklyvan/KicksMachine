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
    aimStages();
    reset();
}

void Phaser::reset() noexcept {
    s_.fill(0.0f);
    hpS_ = 0.0f;
    mix_.snap(mix_.target());
    for (std::size_t k = 0; k < ramp_.size(); ++k) {
        ramp_[k].snap(ramp_[k].target());
        a_[k] = ramp_[k].current();
    }
    moving_ = 0;
    res_.snap(res_.target());
    updateLoop();
}

void Phaser::setStages(int n) noexcept {
    n = std::clamp(n, 1, kMaxStages);
    for (int i = n; i < kMaxStages; ++i) s_[static_cast<std::size_t>(i)] = 0.0f;
    stages_ = n;
    aimStages();
    updateLoop();
}

// Non-finite parameter values are ignored (D-058).
void Phaser::setFrequency(float hz) noexcept {
    if (!std::isfinite(hz)) return;
    freq_ = hz;
    aimStages();
}

void Phaser::setSpread(float octaves) noexcept {
    if (!std::isfinite(octaves)) return;
    spread_ = std::clamp(octaves, 0.0f, kMaxSpreadOctaves);
    aimStages();
}

void Phaser::setResonance(float r) noexcept {
    if (std::isfinite(r)) res_.setTarget(std::clamp(r, 0.0f, kMaxResonance));
}

void Phaser::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

double Phaser::breakHz(int stage) const noexcept {
    double f = static_cast<double>(freq_);
    if (spread_ != 0.0f && stages_ > 1)
        f *= std::exp2(static_cast<double>(spread_) * (static_cast<double>(std::min(stage, stages_ - 1)) / (stages_ - 1) - 0.5));
    return std::clamp(f, 10.0, 0.45 * sr_);
}

/// The coefficients each stage goes to. Stages beyond the last one follow it.
void Phaser::aimStages() noexcept {
    float a = coefficientFor(breakHz(0));
    for (int k = 0; k < kMaxStages; ++k) {
        if (spread_ != 0.0f && k > 0 && k < stages_) a = coefficientFor(breakHz(k));
        ramp_[static_cast<std::size_t>(k)].setTarget(a);
    }
    moving_ = ParamRamp::kRampSamples;
}

float Phaser::coefficientFor(double f) const noexcept {
    const double t = std::tan(std::numbers::pi * f / sr_);
    return static_cast<float>((t - 1.0) / (t + 1.0));
}

void Phaser::updateLoop() noexcept {
    float g = 1.0f;
    for (int k = 0; k < stages_; ++k) g *= a_[static_cast<std::size_t>(k)];
    // |r c a_1 ... a_N| <= r < 1, so the loop is always solvable.
    loopScale_ = 1.0f / (1.0f - res_.current() * hpC_ * g);
}

double Phaser::notchHz(int m) const noexcept {
    const double frac = (2.0 * m + 1.0) / (2.0 * stages_);
    if (m < 0 || frac >= 0.5) return -1.0;
    if (spread_ == 0.0f) {
        const double t = std::tan(std::numbers::pi * breakHz(0) / sr_) * std::tan(frac * std::numbers::pi);
        return sr_ / std::numbers::pi * std::atan(t);
    }
    // The phase falls steadily with the frequency: halve the interval that holds the notch.
    double lo = 0.0, hi = 0.5 * sr_;
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (lo + hi), w = std::tan(std::numbers::pi * mid / sr_);
        double sum = 0.0;
        for (int k = 0; k < stages_; ++k) sum += std::atan(w / std::tan(std::numbers::pi * breakHz(k) / sr_));
        (sum < frac * std::numbers::pi * stages_ ? lo : hi) = mid;
    }
    return lo;
}

void Phaser::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    const auto stages = static_cast<std::size_t>(stages_);
    const float hpG = hpG_, hpC = hpC_;
    float hs = hpS_;
    float* st = s_.data();
    const float* a = a_.data();
    for (std::size_t i = 0; i < n; ++i) {
        if (moving_ > 0 || res_.ramping()) {
            if (moving_ > 0) --moving_;
            for (std::size_t k = 0; k < ramp_.size(); ++k) a_[k] = ramp_[k].next();
            res_.next();
            updateLoop();
        }
        const float r = res_.current(), scale = loopScale_;
        const float x = data[i];
        // Chain output y = a_1 ... a_N u + S, where S is its response to the stored state alone. The
        // feedback is HP(y) = c (y - hs), so u = x + r c (a_1 ... a_N u + S - hs) solves to:
        float sum = 0.0f;
        for (std::size_t k = 0; k < stages; ++k) sum = a[k] * sum + st[k];
        const float u = (x + r * (hpC * (sum - hs))) * scale;
        float v = u;
        for (std::size_t k = 0; k < stages; ++k) {
            const float y = a[k] * v + st[k]; // (a + z^-1) / (1 + a z^-1), transposed
            st[k] = flushDenormal(v - a[k] * y);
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
