// TransientShaper (feature P3-DSP-019). DECISIONS D-103.
#include "dsp/TransientShaper.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

void TransientShaper::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    det_.prepare(sampleRate);
    cFast_ = onePoleCoef(kFastMs, sampleRate);
    cSlowAttack_ = onePoleCoef(kSlowAttackMs, sampleRate);
    cRelease_ = onePoleCoef(kReleaseMs, sampleRate);
    cSlowRelease_ = onePoleCoef(kSlowReleaseMs, sampleRate);
    reset();
}

void TransientShaper::reset() noexcept {
    det_.reset();
    e1_ = e2_ = e3_ = PowerDetector::kFloorDb;
    gainDb_ = 0.0f;
    attack_.snap(attack_.target());
    sustain_.snap(sustain_.target());
}

void TransientShaper::setAttack(float amount) noexcept {
    if (std::isfinite(amount)) attack_.setTarget(std::clamp(amount, -1.0f, 1.0f));
}

void TransientShaper::setSustain(float amount) noexcept {
    if (std::isfinite(amount)) sustain_.setTarget(std::clamp(amount, -1.0f, 1.0f));
}

void TransientShaper::process(float* left, float* right, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals;
    for (std::size_t i = 0; i < n; ++i) {
        const float p = right != nullptr ? 0.5f * (left[i] * left[i] + right[i] * right[i]) : left[i] * left[i];
        const float level = det_.tick(p);
        e1_ += (level > e1_ ? cFast_ : cRelease_) * (level - e1_);
        e2_ += (level > e2_ ? cSlowAttack_ : cRelease_) * (level - e2_);
        e3_ += (level > e3_ ? cFast_ : cSlowRelease_) * (level - e3_);
        const float a = std::min(std::max(e1_ - e2_, 0.0f), kMaxGainDb);
        const float s = std::min(std::max(e3_ - e1_, 0.0f), kMaxGainDb);
        gainDb_ = attack_.next() * a + sustain_.next() * s;
        const float g = dbToGain(gainDb_);
        left[i] *= g;
        if (right != nullptr) right[i] *= g;
    }
}

} // namespace km::dsp
