#pragma once
// ParametricEq: up to 20 bells (BRIEF 6.1 "parametric EQ"; feature P3-DSP-003). Used by: all styles.
//
// Two bell implementations with the same transfer function (RBJ peaking: prewarped bilinear
// transform of (s^2 + s A/Q + 1) / (s^2 + s/(A Q) + 1), A = 10^(dB/40)):
//  - static bells: RBJ biquad, transposed direct form II in double. Coefficients are recomputed in
//    setBell() (control side, per block) and only when the values changed.
//  - automated bells: TPT/ZDF state-variable bell (A. Simper, "Linear trapezoidal integrated SVF",
//    2013; V. Zavalishin, "The Art of VA Filter Design"), which stays well behaved when its
//    coefficients move every sample. While a lane modulates the bell (setModulation() for the next
//    process() call) the coefficients are recomputed per sample; otherwise once per block in
//    setBell() (DECISIONS D-046).
// A bell is static or automated for the whole preset (the "automated" flag), never switched
// mid-kick. process() sets FTZ/DAZ (ScopedNoDenormals): every bell is a feedback path.
// Parameter ranges: 10 Hz to 0.49 fs, Q 0.1 to 40, gain -36 to +36 dB (clamped).

#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

struct BellSettings {
    bool enabled = false;
    bool automated = false; ///< true: TPT SVF bell that a lane may modulate per sample
    float freqHz = 1000.0f;
    float gainDb = 0.0f;
    float q = 0.707f;
};

class ParametricEq {
public:
    static constexpr std::size_t kMaxBells = 20;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept; ///< clears the filter states (no allocation)

    /// Control side, block rate. Recomputes the bell's coefficients only when its values changed.
    void setBell(std::size_t index, const BellSettings& settings) noexcept;
    const BellSettings& bell(std::size_t index) const noexcept { return bells_[index].settings; }

    /// Per-sample modulation of an automated bell for the NEXT process() call only. Any pointer may
    /// be null (that parameter keeps its setBell() value); non-null buffers hold n samples.
    /// Ignored for static bells.
    void setModulation(std::size_t index, const float* freqHz, const float* gainDb, const float* q) noexcept;

    /// In place, any n. Real-time safe.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

    /// Number of coefficient computations so far (per-block updates count 1, modulated blocks n).
    std::uint64_t coefficientUpdates() const noexcept { return updates_; }

private:
    struct Svf {
        double a1 = 1.0, a2 = 0.0, a3 = 0.0, m1 = 0.0; // TPT bell coefficients
    };
    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; // normalised by a0
    };
    struct Bell {
        BellSettings settings{};
        bool valid = false; ///< coefficients computed for `settings`
        Svf svf{};
        Biquad bq{};
        double s1 = 0.0, s2 = 0.0; ///< biquad state (TDF2) or SVF ic1eq / ic2eq
        const float* modFreq = nullptr;
        const float* modGain = nullptr;
        const float* modQ = nullptr;
    };

    double clampFreq(double hz) const noexcept;
    Svf svfCoefs(double hz, double gainDb, double q) const noexcept;
    Biquad rbjCoefs(double hz, double gainDb, double q) const noexcept;
    void processStatic(Bell& b, float* data, std::size_t n) noexcept KM_REALTIME;
    void processSvf(Bell& b, const Svf& c, float* data, std::size_t n) noexcept KM_REALTIME;
    void processSvfModulated(Bell& b, float* data, std::size_t n) noexcept KM_REALTIME;

    std::array<Bell, kMaxBells> bells_{};
    double sampleRate_ = 48000.0;
    std::uint64_t updates_ = 0;
};

} // namespace km::dsp
