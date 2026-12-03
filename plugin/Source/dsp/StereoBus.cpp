// MonoBelowCrossover and StereoWidener (feature P3-DSP-019). DECISIONS D-104 and D-105.
#include "dsp/StereoBus.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

void MonoBelowCrossover::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    reset();
}

void MonoBelowCrossover::reset() noexcept {
    activeHz_ = pendingHz_;
    hp_.design(activeHz_, sr_);
    hp_.reset();
}

void MonoBelowCrossover::setCrossoverHz(float hz) noexcept {
    if (std::isfinite(hz)) pendingHz_ = std::clamp(hz, 20.0f, 1000.0f);
}

void MonoBelowCrossover::process(float* left, float* right, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals;
    for (std::size_t i = 0; i < n; ++i) {
        const float m = 0.5f * (left[i] + right[i]);
        const float s = hp_.tick(0.5f * (left[i] - right[i]));
        left[i] = m + s;
        right[i] = m - s;
    }
}

void StereoWidener::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    for (std::size_t i = 0; i < decor_.size(); ++i) decor_[i].setGain(tptGain(kDecorrelatorHz[i], sr_), 0.7f);
    reset();
}

void StereoWidener::reset() noexcept {
    activeHz_ = pendingHz_;
    hp_.design(activeHz_, sr_);
    hp_.reset();
    for (auto& f : decor_) f.reset();
    width_.snap(width_.target());
    spread_.snap(spread_.target());
}

void StereoWidener::setWidth(float width) noexcept {
    if (std::isfinite(width)) width_.setTarget(std::clamp(width, kMinWidth, kMaxWidth));
}

void StereoWidener::setSpread(float spread) noexcept {
    if (std::isfinite(spread)) spread_.setTarget(std::clamp(spread, 0.0f, 1.0f));
}

void StereoWidener::setBypassHz(float hz) noexcept {
    if (std::isfinite(hz)) pendingHz_ = std::clamp(hz, 20.0f, 1000.0f);
}

void StereoWidener::process(float* left, float* right, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals;
    for (std::size_t i = 0; i < n; ++i) {
        const float l = left[i], r = right[i];
        float d = 0.5f * (l + r);
        for (auto& f : decor_) d = f.allpass(d);
        const float u = (width_.next() - 1.0f) * (0.5f * (l - r)) + spread_.next() * d;
        const float h = hp_.tick(u);
        left[i] = l + h;
        right[i] = r - h;
    }
}

} // namespace km::dsp
