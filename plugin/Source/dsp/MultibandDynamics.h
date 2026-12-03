#pragma once
// MultibandDynamics: OTT-style three-band upward and downward compressor (feature P3-DSP-018).
// BRIEF 6.1, DECISIONS D-100 to D-102. Used by: raw, gated, industrial and uptempo chains (mono
// layers or the stereo bus).
//
//   x -> input gain -> LR4 three-band split (ThreeBandSplit, flat sum) -> per band:
//        level (PowerDetector, linked over channels) -> gain computer (dB) -> attack / release
//        -> band gain -> sum -> output gain
// Gain computer per band, level L in dB:
//   downward: L > Td: -(L - Td)(1 - 1/Rd)          upward: L < Tu: +(Tu - L)(1 - 1/Ru), at most
//   maxUpwardDb.  Mode: Both, UpwardOnly (downward off: the gain is never below 0 dB) or
//   DownwardOnly (never above 0 dB). Depth scales the dB gain (0 = neutral: every band gain is
//   exactly 1 and the output is the allpass sum of the split).
// Attack and release are one-pole time constants on the dB gain: attack while the gain falls
// (the level rose), release while it rises. The detector adds its own 2 ms (two one-poles on the
// power). Everything runs per sample, so the output does not depend on the block size.
// Gains, depth and crossover frequencies are ramped over 32 samples (ParamRamp).

#include "dsp/Crossover.h"
#include "dsp/ParamRamp.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

enum class DynamicsMode : std::uint8_t { Both = 0, UpwardOnly = 1, DownwardOnly = 2 };

class MultibandDynamics {
public:
    static constexpr int kBands = 3;
    static constexpr int kMaxChannels = 2;
    static constexpr float kDefaultLowHz = 120.0f;
    static constexpr float kDefaultHighHz = 2500.0f;
    static constexpr float kMinAttackMs = 0.1f, kMaxAttackMs = 200.0f;
    static constexpr float kMinReleaseMs = 5.0f, kMaxReleaseMs = 2000.0f;
    static constexpr float kMaxUpwardLimitDb = 36.0f;

    struct Band {
        float downThresholdDb = -24.0f;
        float downRatio = 4.0f; // >= 1; infinity is a limiter
        float upThresholdDb = -40.0f;
        float upRatio = 4.0f;   // >= 1
    };

    /// Allocation-free; may be called off or on the audio thread.
    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    /// Crossovers, 40 to 1000 Hz and 500 Hz to 16 kHz, high >= 2 x low; ramped.
    void setCrossovers(float lowHz, float highHz) noexcept;
    void setMode(DynamicsMode m) noexcept { mode_ = m; }
    void setDepth(float depth) noexcept;                     // 0 to 1, ramped
    void setTimes(float attackMs, float releaseMs) noexcept; // shared by every band
    void setMaxUpwardDb(float db) noexcept;                  // 0 to kMaxUpwardLimitDb
    void setBand(int band, const Band& b) noexcept;
    void setBandGainDb(int band, float db) noexcept;         // -24 to +24 dB, ramped
    void setInputGainDb(float db) noexcept;                  // ramped
    void setOutputGainDb(float db) noexcept;                 // ramped

    /// In place. right == nullptr processes one (mono) channel. Detection is linked: both
    /// channels get the same band gains.
    void process(float* left, float* right, std::size_t n) noexcept;

    /// Current dynamics gain of a band in dB (after attack / release, before the band gain).
    float gainDb(int band) const noexcept { return gainDb_[static_cast<std::size_t>(band)]; }
    /// Static gain-computer value (dB, depth 1) for a level, for tests and the UI.
    float staticGainDb(int band, float levelDb) const noexcept;

private:
    void updateSplit(float g1, float g2) noexcept;

    double sr_ = 48000.0;
    std::array<ThreeBandSplit, kMaxChannels> split_{};
    std::array<PowerDetector, kBands> det_{};
    std::array<Band, kBands> band_{};
    std::array<float, kBands> gainDb_{};
    std::array<ParamRamp, kBands> bandGain_{ParamRamp{1.0f}, ParamRamp{1.0f}, ParamRamp{1.0f}};
    ParamRamp g1_{0.0f}, g2_{0.0f}, depth_{1.0f}, inGain_{1.0f}, outGain_{1.0f};
    float lowHz_ = kDefaultLowHz, highHz_ = kDefaultHighHz;
    float attackMs_ = 3.0f, releaseMs_ = 80.0f, attackC_ = 1.0f, releaseC_ = 1.0f;
    float maxUpDb_ = 24.0f;
    DynamicsMode mode_ = DynamicsMode::Both;
};

} // namespace km::dsp
