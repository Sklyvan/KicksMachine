// GatedReverb (feature P3-DSP-016). DECISIONS D-077.
#include "dsp/GatedReverb.h"

#include "dsp/Denormals.h"
#include "dsp/Simd.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace km::dsp {

void GatedReverb::prepare(double sampleRate, int maxBlock, RenderQuality quality) {
    sr_ = sampleRate;
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    reverb_.prepare(sampleRate, maxBlock);
    reverb_.setMix(1.0f);
    // Drive-aware factor for the top of the drive range (D-019, D-089, D-231): the factor is
    // fixed here, so a drive that moves across +3 dB while playing must not change the aliasing.
    // Eco follows the live switch (D-018, D-357): above +3 dB it runs the Live tier's factor, not
    // 2x. The top of the range is above +3 dB, so Eco runs IIR 8x + ADAA1 like Live.
    QualitySettings qs = dist_.qualitySettingsFor(quality, kMaxDrive);
    if (quality == RenderQuality::Eco) {
        const QualitySettings live = dist_.qualitySettingsFor(RenderQuality::Live, kMaxDrive);
        if (live.factor > 4) qs = live;
    }
    dist_.prepare(sampleRate, maxBlock, qs);
    const double highRate = sampleRate * dist_.oversampler().factor(); // the stage runs here
    dist_.stage<0>().setDriveGlide(static_cast<int>(std::lround(kDriveRampSeconds * highRate)),
                                   1.0 - std::exp(-1.0 / (kDriveSmoothingSeconds * highRate)));
    dc_.prepare(sampleRate, maxBlock);
    setGateSmoothingMs(smoothingMs_);
    reset();
}

void GatedReverb::reset() noexcept {
    reverb_.reset();
    dist_.reset();
    dc_.reset();
    gate_.snap(gate_.target());
    out_.snap(out_.target());
    s1_ = s2_ = gate_.target();
    primed_ = false;
}

void GatedReverb::setGateGain(float gain) noexcept {
    if (!std::isfinite(gain)) return; // D-058: a non-finite parameter keeps the previous value
    if (primed_) gate_.setTarget(std::max(gain, 0.0f));
    else gate_.snap(std::max(gain, 0.0f)); // first value after reset: no ramp from a stale one
}

void GatedReverb::setGateSmoothingMs(float ms) noexcept {
    if (!std::isfinite(ms)) return; // D-058: a non-finite parameter keeps the previous value
    smoothingMs_ = std::max(ms, 0.0f);
    k_ = smoothingMs_ > 0.0f ? static_cast<float>(1.0 - std::exp(-1.0 / (smoothingMs_ * 1e-3 * sr_))) : 1.0f;
}

void GatedReverb::setDrive(float drive) noexcept {
    if (!std::isfinite(drive)) return; // D-058: a non-finite parameter never reaches the audio path
    drive_ = std::clamp(drive, 1e-3f, kMaxDrive);
    dist_.stage<0>().glideDrive(drive_); // D-130
}

void GatedReverb::setOutputGain(float gain) noexcept {
    if (std::isfinite(gain)) out_.setTarget(std::max(gain, 0.0f)); // D-058, D-230
}

void GatedReverb::finish(float* data, std::size_t m) noexcept {
    dist_.process(data, m);
    dc_.processFlushed(data, m);
    for (std::size_t i = 0; i < m; ++i) data[i] = flushTiny(data[i] * out_.next()); // D-078
}

void GatedReverb::process(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-078
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        reverb_.process(data, m);
        for (std::size_t i = 0; i < m; ++i) data[i] *= smooth(gate_.next());
        finish(data, m);
        data += m;
        n -= m;
    }
}

void GatedReverb::process(float* data, const float* gateGain, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-078
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        reverb_.process(data, m);
        for (std::size_t i = 0; i < m; ++i) {
            const float g = gateGain[i];
            data[i] *= smooth(std::isfinite(g) ? std::max(g, 0.0f) : 0.0f); // a bad lane value closes the gate
        }
        finish(data, m);
        data += m;
        gateGain += m;
        n -= m;
    }
}

} // namespace km::dsp
