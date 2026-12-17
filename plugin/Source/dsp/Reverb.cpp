// Reverb type switch with crossfade (feature P3-DSP-017). DECISIONS D-074.
#include "dsp/Reverb.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

void Reverb::prepare(double sampleRate, int maxBlock) {
    sr_ = sampleRate;
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    fdn_.prepare(sampleRate, maxBlock);
    plate_.prepare(sampleRate, maxBlock);
    fdn_.setMix(1.0f);
    plate_.setMix(1.0f);
    dry_.assign(maxBlock_, 0.0f);
    oldWet_.assign(maxBlock_, 0.0f);
    setCrossfadeMs(crossfadeMs_);
    reset();
}

void Reverb::reset() noexcept {
    fdn_.reset();
    plate_.reset();
    fadeLeft_ = 0;
    type_ = requested_; // both engines are clean: a pending switch needs no fade
    old_ = type_;
    mix_.snap(mix_.target());
}

void Reverb::setCrossfadeMs(float ms) noexcept {
    if (!std::isfinite(ms)) return; // D-058: a non-finite parameter keeps the previous value
    crossfadeMs_ = std::clamp(ms, 0.0f, kMaxCrossfadeMs); // the cap keeps lround below in range
    fadeLen_ = static_cast<std::size_t>(std::lround(crossfadeMs_ * 1e-3 * sr_));
    const double w = fadeLen_ > 0 ? std::numbers::pi / static_cast<double>(fadeLen_) : 0.0;
    fadeRotC_ = std::cos(w);
    fadeRotS_ = std::sin(w);
}

void Reverb::resetEngine(ReverbType t) noexcept {
    if (t == ReverbType::Fdn) fdn_.reset();
    else plate_.reset();
}

void Reverb::setType(ReverbType t) noexcept {
    requested_ = t;
    // During a crossfade the request waits: process() starts it on the sample where the running
    // fade ends, so the fading engine is never cut off (D-074). Only the latest request counts.
    if (fadeLeft_ == 0) startSwitch();
}

void Reverb::startSwitch() noexcept {
    if (requested_ == type_) return;
    old_ = type_;
    type_ = requested_;
    resetEngine(type_);
    if (fadeLen_ == 0) {
        resetEngine(old_);
        old_ = type_;
        fadeLeft_ = 0;
        return;
    }
    fadeLeft_ = fadeLen_;
    fadeC_ = 1.0;
    fadeS_ = 0.0;
}

void Reverb::setDecay(float t60Seconds) noexcept {
    if (!std::isfinite(t60Seconds)) return; // D-058, D-230: ignored, not clamped to a range end
    const float t = std::clamp(t60Seconds, kMinDecay, kMaxDecay);
    fdn_.setDecay(t);
    plate_.setDecay(t);
}

void Reverb::setHfDamping(float ratio) noexcept {
    fdn_.setHfDamping(ratio);
    plate_.setHfDamping(ratio);
}

void Reverb::setDampingFrequency(float hz) noexcept {
    fdn_.setDampingFrequency(hz);
    plate_.setDampingFrequency(hz);
}

void Reverb::setModulation(float depthMs, float rateHz) noexcept {
    fdn_.setModulation(depthMs, rateHz);
    plate_.setModulation(depthMs, rateHz);
}

void Reverb::setPreDelayMs(float ms) noexcept {
    fdn_.setPreDelayMs(ms);
    plate_.setPreDelayMs(ms);
}

void Reverb::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); // D-058, D-230
}

void Reverb::runEngine(ReverbType t, float* data, std::size_t n) noexcept {
    if (t == ReverbType::Fdn) fdn_.process(data, n);
    else plate_.process(data, n);
}

void Reverb::process(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    while (n > 0) {
        // A sub-block never runs past the end of a fade, so a waiting switch starts on that exact
        // sample whatever the block size.
        if (fadeLeft_ == 0 && requested_ != type_) startSwitch();
        const std::size_t m = fadeLeft_ > 0 ? std::min({n, maxBlock_, fadeLeft_}) : std::min(n, maxBlock_);
        float* dry = dry_.data();
        std::copy(data, data + m, dry);
        if (fadeLeft_ == 0) {
            runEngine(type_, data, m);
        } else {
            // a = (1 - cos(pi k / N)) / 2 for k = 1..N: new input in, old output out.
            float* old = oldWet_.data();
            std::copy(data, data + m, old);
            runEngine(old_, old, m);
            const std::size_t fadeM = std::min(m, fadeLeft_);
            double c = fadeC_, s = fadeS_;
            for (std::size_t i = 0; i < fadeM; ++i) {
                const double ns = s * fadeRotC_ + c * fadeRotS_;
                c = c * fadeRotC_ - s * fadeRotS_;
                s = ns;
                const float a = fadeLeft_ - i == 1 ? 1.0f : static_cast<float>(0.5 - 0.5 * c);
                data[i] *= a;
                old[i] *= 1.0f - a;
            }
            for (std::size_t i = fadeM; i < m; ++i) old[i] = 0.0f;
            fadeC_ = c;
            fadeS_ = s;
            runEngine(type_, data, m);
            for (std::size_t i = 0; i < m; ++i) data[i] += old[i];
            fadeLeft_ -= fadeM;
            if (fadeLeft_ == 0) {
                resetEngine(old_);
                old_ = type_;
            }
        }
        for (std::size_t i = 0; i < m; ++i) {
            const float k = mix_.next();
            data[i] = (1.0f - k) * dry[i] + k * data[i];
        }
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
