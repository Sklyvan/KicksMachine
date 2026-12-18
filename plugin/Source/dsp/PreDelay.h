#pragma once
// PreDelay: whole-sample delay in front of a reverb, 0 to a maximum set in prepare. A change of
// delay crossfades from the old tap to the new one over 32 samples (the engine sub-block), so it
// never clicks and never glides in pitch. BRIEF 6.1 (reverb pre-delay). Used by: FdnReverb,
// PlateReverb, DistortedReverb.

#include "dsp/ParamRamp.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace km::dsp {

class PreDelay {
public:
    /// Allocates the ring for up to maxMs milliseconds. Call off the audio thread.
    void prepare(double sampleRate, float maxMs) {
        sr_ = sampleRate;
        const auto maxSamples = static_cast<std::size_t>(std::ceil(maxMs * 1e-3 * sampleRate)) + 1;
        std::size_t size = 1;
        while (size < maxSamples + 1) size <<= 1;
        buf_.assign(size, 0.0f);
        mask_ = size - 1;
        maxDelay_ = maxSamples;
        reset();
    }

    /// Clears the ring and jumps to the target delay (note-on).
    void reset() noexcept {
        std::fill(buf_.begin(), buf_.end(), 0.0f);
        pos_ = 0;
        cur_ = next_ = target_;
        fade_ = 0;
    }

    void setDelayMs(float ms) noexcept {
        if (!std::isfinite(ms)) return; // D-058: a non-finite parameter keeps the previous value
        // Clamp in double before the integer conversion: lround of 1e27 is undefined.
        const double s = std::min(std::max(0.0, static_cast<double>(ms)) * 1e-3 * sr_, static_cast<double>(maxDelay_));
        target_ = std::min(static_cast<std::size_t>(std::lround(s)), maxDelay_);
    }

    std::size_t delaySamples() const noexcept { return target_; }

    /// out may alias in. Any n.
    void process(const float* in, float* out, std::size_t n) noexcept {
        float* buf = buf_.data();
        constexpr float kStep = 1.0f / static_cast<float>(ParamRamp::kRampSamples);
        for (std::size_t i = 0; i < n; ++i) {
            buf[pos_] = in[i];
            if (fade_ == 0 && next_ != target_) {
                next_ = target_;
                fade_ = ParamRamp::kRampSamples;
            }
            float y = buf[(pos_ - cur_) & mask_];
            if (fade_ > 0) {
                const float a = static_cast<float>(ParamRamp::kRampSamples - fade_ + 1) * kStep;
                y = y + a * (buf[(pos_ - next_) & mask_] - y);
                if (--fade_ == 0) cur_ = next_;
            }
            out[i] = y;
            pos_ = (pos_ + 1) & mask_;
        }
    }

private:
    double sr_ = 48000.0;
    std::vector<float> buf_ = std::vector<float>(1, 0.0f);
    std::size_t mask_ = 0, pos_ = 0, maxDelay_ = 0;
    std::size_t cur_ = 0, next_ = 0, target_ = 0;
    int fade_ = 0;
};

} // namespace km::dsp
