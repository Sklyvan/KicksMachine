#pragma once
// ZeroPhaseSubsonic: offline removal of DC and content below kCutoffHz from a whole rendered kick,
// with no phase shift (D-265). Used by: ReferenceRenderer (every style), on the timbre before the
// normaliser, and on the limited kick before each further limiter pass where the limiter reduced
// gain. Offline only: it reads the whole buffer, so it can never run in the voice.
//
// Why: the bus clipper makes DC again from an asymmetric waveform (a fundamental with its second
// harmonic gives a constant cubic term that follows the envelope) and resonant effects ring at a
// few Hz (BLOCKERS P1-ENG-008, P4-ENG-001). A causal high-pass after the clipper that removes it
// to 1e-3 shifts the 33 to 100 Hz fundamental by 40 to 70 degrees and tilts the clipped flat tops
// (peaks +1.5 to +5 dB); a zero-phase low-pass subtracted from the signal only lowers its baseline.
//
//   lp  = forward-backward second-order Butterworth low-pass at kCutoffHz (|H|^2: fourth order,
//         -6 dB at the cutoff, zero phase), computed in double over the kick plus kPadSeconds of
//         zeros, so the forward ringing past the buffer is part of the backward pass
//   out = x - w(n) lp(n),  w = raised cosine from 0 at sample 0 to 1 at kFadeInSeconds, times the
//         voice's end fade shape (1 until the last fadeSamples, 0 from `end - 1` on)
//
// The weight keeps the first sample and the last sample of the kick exactly as the voice made them:
// the zero-phase low-pass looks ahead into the attack, so without w the kick would start on a step,
// and it looks back from the end, so without w the faded last sample (exactly 0, D-263) would not be
// 0. The DC rule of P1-ENG-008 starts at 100 ms, where w is 1.
// Allocation: reserve() only (the renderer calls it before process, it allocates for a longer kick
// than any before, the scratch rule of ReferenceRenderer). process() allocates nothing.

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace km::dsp {

class ZeroPhaseSubsonic {
public:
    static constexpr double kCutoffHz = 12.0;
    static constexpr double kFadeInSeconds = 0.1;
    static constexpr double kPadSeconds = 0.3;

    void prepare(double sampleRate, std::size_t maxSamples) {
        sr_ = sampleRate > 0.0 ? sampleRate : 48000.0;
        const double k = std::tan(std::numbers::pi * std::min(kCutoffHz, 0.45 * sr_) / sr_);
        const double q = 1.0 / std::numbers::sqrt2;
        const double norm = 1.0 / (1.0 + k / q + k * k);
        b0_ = k * k * norm;
        b1_ = 2.0 * b0_;
        b2_ = b0_;
        a1_ = 2.0 * (k * k - 1.0) * norm;
        a2_ = (1.0 - k / q + k * k) * norm;
        pad_ = static_cast<std::size_t>(std::llround(kPadSeconds * sr_));
        fadeIn_ = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(kFadeInSeconds * sr_)));
        reserve(maxSamples);
    }

    /// Forgets the last low-pass (no allocation). process() keeps no state between calls otherwise.
    void reset() noexcept { lpCount_ = 0; }

    /// Work space for a buffer of n samples (n plus the pad). Allocates only when n is larger than
    /// any before. Not real-time safe.
    void reserve(std::size_t n) {
        if (work_.size() >= n + pad_) return;
        work_.reserve(n + pad_); // resize() alone takes up to twice that: 3 MB for the longest kick at 192 kHz
        work_.resize(n + pad_);
    }

    /// In place on x[0, n): lowPass(x, n), then subtractLowPass(x, n, end, fadeSamples). `end` is the
    /// kick's length (its last sample, end - 1, keeps the voice's value); `fadeSamples` the voice's end
    /// fade length in samples. Requires reserve(n) before.
    void process(float* x, std::size_t n, std::size_t end, double fadeSamples) noexcept {
        lowPass(x, n);
        subtractLowPass(x, n, end, fadeSamples);
    }

    /// The zero-phase low-pass of src[0, n) into the work space (read by subtractLowPass); non-finite
    /// samples of src count as 0.
    void lowPass(const float* src, std::size_t n) noexcept {
        assert(work_.size() >= n + pad_);
        lpCount_ = 0;
        if (n == 0 || work_.size() < n + pad_) return;
        const std::size_t m = n + pad_;
        double* w = work_.data();
        // Forward pass over the buffer and its zero pad.
        double s1 = 0.0, s2 = 0.0;
        for (std::size_t i = 0; i < m; ++i) {
            // A non-finite sample counts as 0 here, for the estimate only: it would otherwise spread
            // through both passes into every sample of the kick (the limiter later zeroes that one
            // sample, as it always did).
            const double v = i < n ? static_cast<double>(src[i]) : 0.0;
            const double in = std::isfinite(v) ? v : 0.0;
            const double y = b0_ * in + s1;
            s1 = b1_ * in - a1_ * y + s2;
            s2 = b2_ * in - a2_ * y;
            w[i] = y;
        }
        // Backward pass, from the end of the pad (zero state) to sample 0.
        s1 = s2 = 0.0;
        for (std::size_t j = m; j-- > 0;) {
            const double in = w[j];
            const double y = b0_ * in + s1;
            s1 = b1_ * in - a1_ * y + s2;
            s2 = b2_ * in - a2_ * y;
            w[j] = y;
        }
        lpCount_ = n;
    }

    /// dst[i] -= g(i) lp(i) for i < min(n, last lowPass length): g is the onset raised cosine times the
    /// voice's end fade shape, so dst[0] and dst[end - 1 ...] keep their exact values.
    void subtractLowPass(float* dst, std::size_t n, std::size_t end, double fadeSamples) const noexcept {
        const double* w = work_.data();
        const double fade = std::max(1.0, fadeSamples);
        const std::size_t count = std::min(n, lpCount_);
        for (std::size_t i = 0; i < count; ++i) {
            double g = 1.0;
            if (i < fadeIn_) g = 0.5 - 0.5 * std::cos(std::numbers::pi * static_cast<double>(i) / static_cast<double>(fadeIn_));
            const double remaining = static_cast<double>(end) - 1.0 - static_cast<double>(i);
            g *= std::clamp(remaining / fade, 0.0, 1.0);
            if (g == 0.0) continue; // dst keeps its exact value (and the sign of a zero)
            dst[i] = static_cast<float>(static_cast<double>(dst[i]) - g * w[i]);
        }
    }

    std::size_t padSamples() const noexcept { return pad_; }
    std::size_t heapBytes() const noexcept { return work_.capacity() * sizeof(double); }

private:
    double sr_ = 48000.0;
    double b0_ = 0.0, b1_ = 0.0, b2_ = 0.0, a1_ = 0.0, a2_ = 0.0;
    std::size_t pad_ = 0;
    std::size_t fadeIn_ = 1;
    std::size_t lpCount_ = 0; ///< length of the last lowPass() (0: none)
    std::vector<double> work_;
};

} // namespace km::dsp
