#pragma once
// ParamRamp: linear ramp to a new parameter value over a fixed number of samples (32, the engine
// sub-block). Advanced per sample, so the output never depends on the host block size.
// BRIEF 6.3 (no zipper noise, block-size independence). Non-finite targets are ignored, so a NaN
// or infinite parameter can never latch into the audio path (DECISIONS D-058).
// Used by: comb (mix, feedback), ring modulator (mix), resonator bank (mix), phaser (mix,
// coefficient, resonance).

#include <cmath>
#include <cstddef>

namespace km::dsp {

class ParamRamp {
public:
    static constexpr int kRampSamples = 32;

    constexpr explicit ParamRamp(float initial = 0.0f) noexcept : cur_(initial), target_(initial) {}

    /// Jump to v with no ramp (prepare, reset, note-on). Ignored if v is not finite.
    void snap(float v) noexcept {
        if (!std::isfinite(v)) return;
        cur_ = target_ = v;
        left_ = 0;
    }
    /// Ramp to v over kRampSamples. Ignored if v is not finite.
    void setTarget(float v) noexcept {
        if (!std::isfinite(v) || v == target_) return;
        target_ = v;
        step_ = (target_ - cur_) / static_cast<float>(kRampSamples);
        left_ = kRampSamples;
    }
    float next() noexcept {
        if (left_ > 0) {
            cur_ = --left_ == 0 ? target_ : cur_ + step_;
        }
        return cur_;
    }
    bool ramping() const noexcept { return left_ > 0; }
    /// True when the value is settled exactly at v (no ramp in progress).
    bool settledAt(float v) const noexcept { return left_ == 0 && cur_ == v; }
    float current() const noexcept { return cur_; }
    float target() const noexcept { return target_; }

private:
    float cur_, target_, step_ = 0.0f;
    int left_ = 0;
};

} // namespace km::dsp
