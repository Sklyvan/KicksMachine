#pragma once
// Wavetable: mip-mapped single-cycle frames for WavetableOscillator (BRIEF 6.1, P1-DSP-005,
// DECISIONS D-200). Sample-rate independent and immutable once built. Build it off the audio
// thread (it allocates); the oscillator only reads it.
//
// Every frame is stored at kLevelCount mip levels: 35 harmonic limits a quarter octave apart
// (kLevelHarmonics, 1024 down to 1) plus a silent level. A level with K harmonics has length
// L = max(32, next power of two >= 4 K) and stores degree-7 B-spline coefficients: harmonic k is
// pre-divided by the B-spline response sinc^8(k / L), so evaluating the spline reproduces every
// stored harmonic exactly. The spline images at (j L +- k) are attenuated by (k / (j L +- k))^8,
// at least 76 dB for the top harmonic. DC is removed. Frames come from plugin-generated data only
// (rule 1: never library audio).

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace km::dsp {

class Wavetable {
public:
    static constexpr std::size_t kMaxFrames = 64;
    static constexpr std::size_t kMaxHarmonics = 1024;
    static constexpr std::size_t kMinFrameLength = 4;
    static constexpr std::size_t kMaxFrameLength = 8192;

    /// Spline degree and taps. Coefficient c of a level sits at stored index c + kGuardBefore;
    /// the table is periodic, with kGuardBefore wrapped samples before and kGuardAfter after.
    static constexpr int kSplineDegree = 7;
    static constexpr std::size_t kTaps = kSplineDegree + 1;
    static constexpr std::size_t kGuardBefore = (kSplineDegree - 1) / 2;
    static constexpr std::size_t kGuardAfter = (kSplineDegree + 1) / 2;

    /// Harmonic limit per level, richest first: floor(1024 * 2^(-j/4)) with duplicates removed,
    /// then 0 (the silent level).
    static constexpr std::array<int, 36> kLevelHarmonics = {
        1024, 861, 724, 608, 512, 430, 362, 304, 256, 215, 181, 152, 128, 107, 90, 76, 64, 53,
        45,   38,  32,  26,  22,  19,  16,  13,  11,  9,   8,   6,   5,   4,   3,   2,  1,  0};
    static constexpr std::size_t kLevelCount = kLevelHarmonics.size();

    struct Level {
        int harmonics = 0;          ///< K: harmonics 1..K are stored (0: silent, no data)
        std::size_t length = 0;     ///< L: coefficients per frame (power of two)
        std::size_t stride = 0;     ///< L + guards: distance between frames
        std::size_t offset = 0;     ///< index of frame 0's first stored value in data()
    };

    /// Build from harmonic amplitudes: frame f is
    ///   sum over k = 1..K of sinAmp[f K + k - 1] sin(2 pi k t) + cosAmp[f K + k - 1] cos(2 pi k t)
    /// for phase t in [0, 1), with K = sinAmp.size() / frameCount (harmonics above kMaxHarmonics
    /// are dropped). Returns false, leaving the table empty, for 0 or more than kMaxFrames frames,
    /// mismatched sizes, K == 0 or non-finite amplitudes. Allocates: never on the audio thread.
    bool buildFromHarmonics(std::span<const double> sinAmp, std::span<const double> cosAmp, std::size_t frameCount);

    /// Build from time-domain single cycles: samples holds samples.size() / frameLength frames of
    /// frameLength samples each (a power of two in [kMinFrameLength, kMaxFrameLength]). Each frame is
    /// analysed with an FFT; DC and the Nyquist bin are dropped. Returns false, leaving the table
    /// empty, for invalid sizes or non-finite samples. Allocates: never on the audio thread.
    bool buildFromFrames(std::span<const float> samples, std::size_t frameLength);

    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept { return frameCount_ == 0; }
    [[nodiscard]] std::size_t frameCount() const noexcept { return frameCount_; }
    [[nodiscard]] std::size_t levelCount() const noexcept { return empty() ? 0 : kLevelCount; }
    [[nodiscard]] const Level& level(std::size_t j) const noexcept { return levels_[j]; }
    [[nodiscard]] const float* data() const noexcept { return data_.data(); }
    /// Bytes held by the coefficient storage.
    [[nodiscard]] std::size_t memoryBytes() const noexcept { return data_.capacity() * sizeof(float); }

private:
    std::vector<float> data_;
    std::array<Level, kLevelCount> levels_{};
    std::size_t frameCount_ = 0;
};

} // namespace km::dsp
