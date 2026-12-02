#include "dsp/RingModulator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

void RingModulator::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    updateRotation();
    reset();
}

void RingModulator::reset() noexcept {
    c_ = std::cos(startPhase_);
    s_ = std::sin(startPhase_);
    sinceNorm_ = 0;
    mix_.snap(mix_.target());
}

void RingModulator::setNoteHz(float f0) noexcept {
    f0_ = std::max(f0, 0.0f);
    updateRotation();
}

void RingModulator::setRatio(float ratio) noexcept {
    ratio_ = std::max(ratio, 0.0f);
    updateRotation();
}

void RingModulator::setStartPhase(double radians) noexcept { startPhase_ = radians; }

void RingModulator::setMix(float wet) noexcept { mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); }

void RingModulator::updateRotation() noexcept {
    const double w = 2.0 * std::numbers::pi * static_cast<double>(f0_) * static_cast<double>(ratio_) / sr_;
    rc_ = std::cos(w);
    rs_ = std::sin(w);
}

void RingModulator::process(float* data, std::size_t n) noexcept {
    double c = c_, s = s_;
    const double rc = rc_, rs = rs_;
    int since = sinceNorm_;
    // Dry only: leave the input untouched (bit-identical) but keep the carrier running so the
    // phase never depends on how the mix was automated or on the block size.
    const bool bypass = !mix_.ramping() && mix_.current() == 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        if (!bypass) {
            const float x = data[i];
            const float m = mix_.next();
            data[i] = (1.0f - m) * x + m * (x * static_cast<float>(s));
        }
        const double cn = c * rc - s * rs;
        s = s * rc + c * rs;
        c = cn;
        if (++since == 32) { // renormalise on a fixed sample grid (one Newton step on |z| = 1)
            since = 0;
            const double k = 1.5 - 0.5 * (c * c + s * s);
            c *= k;
            s *= k;
        }
    }
    c_ = c;
    s_ = s;
    sinceNorm_ = since;
}

} // namespace km::dsp
