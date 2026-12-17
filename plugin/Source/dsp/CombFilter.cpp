#include "dsp/CombFilter.h"

#include "dsp/Denormals.h"
#include "dsp/Simd.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

using simd::flushDenormal;

void CombFilter::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    std::size_t size = 16;
    const auto need = static_cast<std::size_t>(std::ceil(kMaxDelaySeconds * sr_)) + 8;
    while (size < need) size <<= 1;
    buf_.assign(size, 0.0f);
    mask_ = size - 1;
    // Lagrange reads up to floor(D) + 2 samples back; keep that inside the ring.
    maxDelay_ = static_cast<double>(size - 4);
    updateDelay();
    reset();
}

void CombFilter::reset() noexcept {
    std::fill(buf_.begin(), buf_.end(), 0.0f);
    pos_ = 0;
    thiranU1_ = thiranY1_ = 0.0f;
    mix_.snap(mix_.target());
    feedback_.snap(feedback_.target());
}

// Non-finite parameter values are ignored (D-058).
void CombFilter::setNoteHz(float f0) noexcept {
    if (!std::isfinite(f0)) return;
    f0_ = std::max(f0, 1.0f);
    direct_ = false;
    updateDelay();
}

void CombFilter::setDelayRatio(float k) noexcept {
    if (!std::isfinite(k)) return;
    ratio_ = std::max(k, 0.0f);
    direct_ = false;
    updateDelay();
}

void CombFilter::setDelaySamples(double d) noexcept {
    if (!std::isfinite(d)) return;
    directDelay_ = d;
    direct_ = true;
    updateDelay();
}

void CombFilter::setFeedback(float g) noexcept {
    if (std::isfinite(g)) feedback_.setTarget(std::clamp(g, 0.0f, kMaxFeedback));
}

void CombFilter::setNegativePolarity(bool negative) noexcept { sign_ = negative ? -1.0f : 1.0f; }

void CombFilter::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

void CombFilter::updateDelay() noexcept {
    const double d = direct_ ? directDelay_ : static_cast<double>(ratio_) * sr_ / static_cast<double>(f0_);
    delay_ = std::clamp(d, kMinDelaySamples, std::max(maxDelay_, kMinDelaySamples));
    // Integer part N >= 1 (no delay-free loop) and Thiran fraction d in [0.5, 1.5), where the
    // 1st-order Thiran pole a = (1 - d) / (1 + d) stays in (-0.2, 0.34].
    const double n = std::floor(delay_ - 0.5);
    intDelay_ = static_cast<std::size_t>(n);
    const double frac = delay_ - n;
    thiranA_ = static_cast<float>((1.0 - frac) / (1.0 + frac));
}

void CombFilter::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    if (buf_.empty()) return;
    const float a = thiranA_, s = sign_;
    float u1 = thiranU1_, y1 = thiranY1_;
    const std::size_t mask = mask_, nd = intDelay_;
    std::size_t pos = pos_;
    float* buf = buf_.data();
    for (std::size_t i = 0; i < n; ++i) {
        const float x = data[i];
        const float u = buf[(pos - nd) & mask];   // w[n - N]
        const float d = a * u + u1 - a * y1;      // Thiran: (a + z^-1) / (1 + a z^-1)
        u1 = u;
        y1 = flushDenormal(d);
        const float w = flushDenormal(x + s * feedback_.next() * d);
        buf[pos] = w;
        pos = (pos + 1) & mask;
        const float m = mix_.next();
        data[i] = (1.0f - m) * x + m * (0.5f * (w + s * d));
    }
    thiranU1_ = u1;
    thiranY1_ = y1;
    pos_ = pos;
}

void CombFilter::processModulated(float* data, const float* delaySamples, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    if (buf_.empty()) return;
    const float s = sign_;
    const auto staticDelay = static_cast<float>(delay_);
    const auto lo = static_cast<float>(kMinDelaySamples), hi = static_cast<float>(maxDelay_);
    const std::size_t mask = mask_;
    std::size_t pos = pos_;
    float* buf = buf_.data();
    float d = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        const float x = data[i];
        const float req = delaySamples[i];
        // A NaN or infinite delay would make the index cast below undefined: use the static one.
        const float dl = std::clamp(std::isfinite(req) ? req : staticDelay, lo, hi);
        const auto m0 = static_cast<std::size_t>(dl);
        const float f = dl - static_cast<float>(m0);
        // 3rd-order Lagrange through w[n - M + 1], w[n - M], w[n - M - 1], w[n - M - 2], at M + f.
        const float xm1 = buf[(pos - m0 + 1) & mask];
        const float x0 = buf[(pos - m0) & mask];
        const float x1 = buf[(pos - m0 - 1) & mask];
        const float x2 = buf[(pos - m0 - 2) & mask];
        const float fp1 = f + 1.0f, fm1 = f - 1.0f, fm2 = f - 2.0f;
        const float cm1 = -f * fm1 * fm2 * (1.0f / 6.0f);
        const float c0 = fp1 * fm1 * fm2 * 0.5f;
        const float c1 = -fp1 * f * fm2 * 0.5f;
        const float c2 = fp1 * f * fm1 * (1.0f / 6.0f);
        d = cm1 * xm1 + c0 * x0 + c1 * x1 + c2 * x2;
        const float w = flushDenormal(x + s * feedback_.next() * d);
        buf[pos] = w;
        pos = (pos + 1) & mask;
        const float m = mix_.next();
        data[i] = (1.0f - m) * x + m * (0.5f * (w + s * d));
    }
    // Leave the Thiran state consistent with the last output so a switch back is smooth.
    if (n > 0) {
        thiranU1_ = buf[(pos - 1 - intDelay_) & mask];
        thiranY1_ = flushDenormal(d);
    }
    pos_ = pos;
}

} // namespace km::dsp
