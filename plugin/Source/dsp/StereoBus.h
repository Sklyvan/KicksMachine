#pragma once
// Stereo bus blocks (feature P3-DSP-019). BRIEF 6.1, DECISIONS D-104 and D-105. Used by: the bus.
//
// MonoBelowCrossover: side = (L - R) / 2 through the elliptic SideHighpass (Crossover.h), mid
// untouched: L = M + S', R = M - S'. Below the crossover the side is at least 80 dB down (the
// filter's whole stopband lies below it); above 1.5 x the crossover it passes within 0.1 dB. The
// phase of the kept side shifts against the mid above the crossover, which only moves the image,
// not the mono sum.
//
// StereoWidener: scales the existing side by `width` and adds a decorrelated copy of the mid
// (`spread`: a chain of four 2nd-order allpasses, so the added side has the mid's spectrum with a
// frequency-dependent phase), all through the same side high-pass, so the low end bypasses the
// widener: L += h, R -= h with h = HP((width - 1) S + spread D(M)). Width 1 and spread 0 add
// exactly nothing (bit-exact passthrough). The mid (L + R) / 2 never changes, so the block is
// mono compatible. A mono input stays L = R below the bypass frequency (80 dB).
//
// The crossover and bypass frequencies apply at prepare() or reset() (note-on), like the
// disperser settings (D-058): moving an 8th-order elliptic mid-note would click.

#include "dsp/Crossover.h"
#include "dsp/ParamRamp.h"

#include <array>
#include <cstddef>

namespace km::dsp {

class MonoBelowCrossover {
public:
    static constexpr float kDefaultCrossoverHz = 200.0f;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;
    /// 20 to 1000 Hz; applies at the next reset() (note-on).
    void setCrossoverHz(float hz) noexcept;
    float crossoverHz() const noexcept { return activeHz_; }

    /// In place, stereo.
    void process(float* left, float* right, std::size_t n) noexcept;

private:
    double sr_ = 48000.0;
    float pendingHz_ = kDefaultCrossoverHz, activeHz_ = kDefaultCrossoverHz;
    SideHighpass hp_;
};

class StereoWidener {
public:
    static constexpr float kDefaultBypassHz = 200.0f;
    static constexpr float kMinWidth = 1.0f, kMaxWidth = 2.0f;
    /// Allpass centres of the decorrelator, scaled by the sample rate nowhere: fixed in Hz.
    static constexpr std::array<double, 4> kDecorrelatorHz = {310.0, 1130.0, 3700.0, 9100.0};

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;
    void setWidth(float width) noexcept;   // 1 (unchanged) to 2; ramped. No narrowing (D-105)
    void setSpread(float spread) noexcept; // 0 to 1: decorrelated mid added to the side; ramped
    /// 20 to 1000 Hz; applies at the next reset() (note-on).
    void setBypassHz(float hz) noexcept;
    float bypassHz() const noexcept { return activeHz_; }

    /// In place, stereo.
    void process(float* left, float* right, std::size_t n) noexcept;

private:
    double sr_ = 48000.0;
    float pendingHz_ = kDefaultBypassHz, activeHz_ = kDefaultBypassHz;
    SideHighpass hp_;
    std::array<TptSvf, 4> decor_{};
    ParamRamp width_{1.0f}, spread_{0.0f};
};

} // namespace km::dsp
