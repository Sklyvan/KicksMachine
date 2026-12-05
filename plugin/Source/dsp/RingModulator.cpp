#include "dsp/RingModulator.h"

#include "dsp/Denormals.h"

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

// Non-finite parameter values are ignored (D-058).
void RingModulator::setNoteHz(float f0) noexcept {
    if (!std::isfinite(f0)) return;
    f0_ = std::max(f0, 0.0f);
    updateRotation();
}

void RingModulator::setRatio(float ratio) noexcept {
    if (!std::isfinite(ratio)) return;
    ratio_ = std::max(ratio, 0.0f);
    updateRotation();
}

void RingModulator::setStartPhase(double radians) noexcept {
    if (std::isfinite(radians)) startPhase_ = radians;
}

void RingModulator::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

void RingModulator::updateRotation() noexcept {
    const double w = 2.0 * std::numbers::pi * static_cast<double>(f0_) * static_cast<double>(ratio_) / sr_;
    rc_ = std::cos(w);
    rs_ = std::sin(w);
}

void RingModulator::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    double c = c_, s = s_;
    const double rc = rc_, rs = rs_;
    int since = sinceNorm_;
    for (std::size_t i = 0; i < n; ++i) {
        // Dry decided per sample (D-058): at mix 0 the input stays untouched, bit for bit (signed
        // zeros too), from the first sample the ramp reaches 0, whatever the block size. The
        // carrier keeps running so its phase never depends on the mix automation.
        const float m = mix_.next();
        if (m != 0.0f) {
            const float x = data[i];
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
