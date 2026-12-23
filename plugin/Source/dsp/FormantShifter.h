#pragma once
// FormantShifter: reference formant shifter, an LPC envelope warp with a minimum-phase filter.
// BRIEF 6.1, DECISIONS D-501, D-502, D-506, D-508. Meant for the offline render of the color punch
// and the gated reverb; nothing uses it yet, except as the reference in the LiveFormant tests.
//
// Every hop (6.7 ms, on a grid counted from reset()):
//   1. the last 50 ms under a window give a power spectrum, slightly emphasised towards 1.5 kHz,
//      then an autocorrelation with a lag window and a noise floor;
//   2. Levinson gives the model A, the envelope is P(f) = g^2 / |A(f)|^2; two more passes fill the
//      valleys between harmonics with the model, so that it follows the envelope and not them;
//   3. P'(f) = P(f / r), r = 2^(st / 12), clamped at Nyquist, goes back to an autocorrelation and
//      a second Levinson gives A' (stable by construction) and g'. P' stays within a fixed gain of
//      P. While the spectrum moves fast that gain closes and all resonances widen, so that they do
//      not ring up on a sweeping tone; for a steady lone tone the filter is almost an identity.
// The signal is filtered with y = (g' / g) A / A' x. The filter is causal and minimum phase, so
// nothing sounds before a kick's onset, and the harmonics stay where they are. Between frames the
// reflection coefficients of both models are interpolated per sub-block and turned into the
// polynomials of a direct form I over two allpass chains, not run as a lattice. Coefficients inside
// (-1, 1) stay there, so each frozen filter in between is stable; that does not bound the gain of
// the filter while it moves, which is measured instead (D-508).
//
// The models live on a frequency-warped axis: A is a polynomial in the allpass
// D(z) = (z^-1 - l) / (1 - l z^-1) instead of z^-1, with l chosen per sample rate. That gives an
// order of 36 the resolution at 400 to 700 Hz that takes an order above 128 at 48 kHz and above
// 500 at 192 kHz in z^-1, and the same analysis at every rate.
//
// The only latency is the look-ahead: the audio path runs latency() samples behind the analysis.
// Mix 0 and a settled shift of 0 copy the delayed input bit for bit. That skips the
// analysis and the output chain, not the input chain: its history is what the filter is entered
// with, as an identity (equal models, output history = input history). It is left by a crossfade of
// one hop, so neither handover clicks.

#include "dsp/ParamRamp.h"
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

class FormantShifter {
public:
    static constexpr float kMaxShift = 24.0f; // semitones, registry formant.shift

    void prepare(double sampleRate, int maxBlock); // the only place that allocates
    void reset() noexcept KM_REALTIME;             // silence; shift and mix jump to their targets

    void setShift(float semitones) noexcept KM_REALTIME; // -24 to 24; non-finite values are ignored
    void setMix(float wet) noexcept KM_REALTIME;         // 0 to 1; non-finite values are ignored

    /// Samples of delay, constant for a sample rate: at most 10.7 ms and at most 2048.
    int latency() const noexcept { return static_cast<int>(latency_); }

    void process(float* data, std::size_t n) noexcept KM_REALTIME; // in place, any n

    /// Heap memory held after prepare(), in bytes.
    std::size_t memoryBytes() const noexcept;

private:
    static constexpr std::size_t kOrder = 36;     // of A(z) and A'(z), a multiple of 4
    static constexpr std::size_t kGrid = 256;     // intervals from 0 to pi on the warped axis
    static constexpr std::size_t kSubBlocks = 8;  // coefficient updates per hop
    static constexpr int kGlideFrames = 4;        // a new shift is reached over this many hops
    static constexpr std::size_t kMotionFrames = 4; // hops over which a change of the spectrum is measured
    static constexpr int kSettleFrames = 4;       // hops at shift 0 before the crossfade to dry

    using Row = std::array<double, kOrder>;
    using GridRow = std::array<double, kGrid + 1>;

    struct Model {
        Row zero{}, pole{}; // reflection coefficients of A and A'
        double gain = 1.0;  // g' / g
    };
    // One frequency-warped delay line: section k is the input through k allpasses D(z).
    struct Chain {
        alignas(16) Row section{};
        double input = 0.0;
    };

    void frame() noexcept;
    bool analyse(Row& reflection) noexcept;
    void warp(Model& model) noexcept;
    void envelope(const GridRow& cosines, GridRow& out, std::array<double, kGrid + 2>& work) noexcept;
    void updateMap() noexcept;
    void measureTone() noexcept;
    void forgetPast() noexcept;
    void updateFilter(std::size_t subBlock) noexcept;
    void filter(const float* dry, float* wet, std::size_t n) noexcept;
    void transform() noexcept;
    void cosineSums(const GridRow& spectrum) noexcept;
    void fit(const GridRow& spectrum, double floor, double motion, Row& reflection) noexcept;
    double levinson(Row& reflection) noexcept;
    void stepUp(const Row& reflection) noexcept;

    double sr_ = 48000.0, lambda_ = 0.0, emphasisB_ = 0.0, emphasisA_ = 0.0;
    std::size_t latency_ = 0, window_ = 0, bins_ = 0; // bins_: half the FFT length
    std::size_t hop_ = kSubBlocks, sub_ = 1;

    std::vector<float> dry_;   // delay line of latency_ samples, bit patterns untouched
    std::vector<float> input_; // the last window_ samples without DC, written twice: always contiguous
    std::size_t dryPos_ = 0, inputPos_ = 0;
    double blocker_ = 0.0, blockerGain_ = 0.0;

    // Analysis.
    std::vector<float> taper_, re_, im_, re2_, im2_, cos_, sin_;
    std::vector<float> binWeight_, binFraction_;
    std::vector<std::uint16_t> binCell_;
    GridRow omega_{}, gridCos_{}, gridWeight_{}, gridCap_{}, spectrum_{}, filled_{};
    std::array<double, kGrid / 2 + 1> gridCos2_{};
    std::array<double, kGrid + 2> work0_{}, work1_{};
    std::array<double, kOrder + 1> lag_{}, lagMoving_{}, r_{};
    std::array<double, kOrder + 2> up_{};
    std::array<double, 2 * kOrder + 4> down_{};
    double error_ = 0.0;                                     // prediction error of the model in up_
    // Autocorrelations of the coefficients of A in the last frames; how fast the spectrum moves, and
    // how much it is one steady tone (0 to 1).
    std::array<std::array<double, kOrder + 1>, kMotionFrames> past_{};
    std::size_t pastPos_ = 0;
    double motion_ = 0.0, tone_ = 0.0;
    GridRow mapCos_{}, mapWeight_{};                         // the warped axis for mapRatio_
    float mapShift_ = 0.0f;

    Model from_, to_; // at both ends of the current hop

    // Filter.
    alignas(16) Row num_{}, den_{}, power_{}; // power_[k - 1] = (-lambda)^k
    double gain_ = 1.0, norm_ = 1.0;
    Chain x_, y_;
    std::vector<float> wet_;

    std::size_t hopPos_ = 0;
    bool active_ = false, closing_ = false, steady_ = false, silent_ = false;
    int quietFrames_ = 0;

    float shiftTarget_ = 0.0f, shift_ = 0.0f, shiftStep_ = 0.0f;
    int shiftLeft_ = 0;
    ParamRamp mix_{1.0f};
};

} // namespace km::dsp
