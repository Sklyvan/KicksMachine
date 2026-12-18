// DistortedReverb (feature P3-DSP-015). DECISIONS D-075, D-076, D-085 to D-087.
#include "dsp/DistortedReverb.h"

#include "dsp/Denormals.h"
#include "dsp/Simd.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace km::dsp {

void DistortedReverb::prepare(double sampleRate, int maxBlock, RenderQuality quality) {
    const QualitySettings q = loopQuality(quality);
    prepare(sampleRate, maxBlock, q.factor, q.filter);
}

void DistortedReverb::prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter) {
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    wet_.assign(maxBlock_, 0.0f);
    pre_.prepare(sampleRate, kMaxPreDelayMs);
    band_.prepare(sampleRate);
    os_.prepare(sampleRate, static_cast<int>(maxBlock_), factor, filter);
    core_.prepare(sampleRate * os_.factor());
    core_.setLoopShape(shape_, drive_);
    dc_.prepare(sampleRate, maxBlock);
    reset();
}

void DistortedReverb::reset() noexcept {
    pre_.reset();
    band_.reset();
    os_.reset();
    core_.reset();
    dc_.reset();
    mix_.snap(mix_.target());
}

void DistortedReverb::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); // D-058, D-230
}

void DistortedReverb::setDrive(float drive) noexcept {
    if (!std::isfinite(drive)) return; // D-058: a non-finite parameter keeps the previous value
    drive_ = std::clamp(drive, 1.0f, kMaxDrive);
    core_.setLoopShape(shape_, drive_);
}

void DistortedReverb::setShape(LoopShape s) noexcept {
    shape_ = s;
    core_.setLoopShape(shape_, drive_);
}

void DistortedReverb::process(float* data, std::size_t n) noexcept KM_REALTIME {
    // FTZ/DAZ for the whole call (primary rule); the explicit flushes in the loop, the
    // oversampler and the DC blocker stay as the defence for callers without the guard (D-078).
    const ScopedNoDenormals noDenormals;
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        float* wet = wet_.data();
        pre_.process(data, wet, m);
        band_.process(wet, m); // below 48 kHz: keeps tones out of the half-band transition band
        auto hi = os_.upsample(wet, m);
        core_.process(hi.data(), hi.data(), hi.size());
        os_.downsample(wet, m);
        dc_.processFlushed(wet, m);
        for (std::size_t i = 0; i < m; ++i) {
            const float k = mix_.next();
            // Dead zone (D-078): the decaying oversampler tail ends in exact zeros, never subnormals.
            data[i] = (1.0f - k) * data[i] + k * flushTiny(wet[i]);
        }
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
