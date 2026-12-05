#pragma once
// Memoryless shapers with antiderivative anti-aliasing (ADAA), BRIEF 6.2.
// Only for stages OUTSIDE feedback loops. Shapers inside feedback get oversampling only.
//
// ADAA1: y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]); when |dx| is below a relative epsilon
// the function is evaluated at the midpoint instead (ill-conditioning rule). The antiderivative
// difference is computed in double to avoid cancellation. ADAA1 adds a half-sample delay.
//
// ADAA2 (reference renderer only): second-order form of Bilbao, Esqueda, Parker and Valimaki,
// "Antiderivative antialiasing for memoryless nonlinearities", IEEE SPL 24(7), 2017:
//   y[n] = 2 / (x[n] - x[n-2]) * (D(x[n], x[n-1]) - D(x[n-1], x[n-2])),
//   D(a, b) = (F2(a) - F2(b)) / (a - b), or F(midpoint) when a and b are ill-conditioned.
// When x[n] and x[n-2] are ill-conditioned the limit form is used:
//   y = 2 / d * (F(xb) + (F2(x[n-1]) - F2(xb)) / d), xb = (x[n] + x[n-2]) / 2, d = xb - x[n-1],
// and when d is ill-conditioned too, y = f((xb + x[n-1]) / 2). ADAA2 adds one sample of delay.
// Each shaper provides f, F (first antiderivative) and F2 (second antiderivative, F2' = F),
// kSmallSignalGain, its slope at the origin, peak(a), the largest |f(x)| for |x| <= a, and
// kLiveHqSwitchLevel, the effective level (input level x drive x slope) above which the live
// renderer runs the shape at 8x. The live renderer counts the slope as drive and carries peak()
// through a group to find the level each stage sees (D-018, D-089). The concept Shape requires all
// six. Switch levels are set from the D-017 sweep at live IIR 4x: +3 dB (kLiveHqGainThreshold) for
// the smooth curves, 1.0 for HardClip, whose corner aliases above -60 dBFS as soon as it clips.
// Those levels hold for one shaper; a chain also carries the composite small-signal gain
// (NonlinearStage::liveQuality(), D-089). The slope is a proxy for how hard a curve is driven: it
// fails for curves with zero slope at the origin (x^3) or a jump there; such a shape needs its
// own drive rule before it is added.

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <numbers>

namespace km::dsp {

/// D-018: +3 dB, 10^(3/20). The default 8x switch level of a shape (D-089).
inline constexpr double kLiveHqGainThreshold = 1.4125375446227544;

namespace shape {

struct HardClip {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr double kLiveHqSwitchLevel = 1.0; // any clipping runs at 8x (D-089 round 5)
    static double f(double x) noexcept { return std::clamp(x, -1.0, 1.0); }
    static double peak(double a) noexcept { return std::min(std::abs(a), 1.0); }
    static double F(double x) noexcept {
        const double a = std::abs(x);
        return a <= 1.0 ? 0.5 * x * x : a - 0.5;
    }
    /// x^3/6 inside, sign(x) (x^2/2 - |x|/2 + 1/6) outside (C2 continuous at |x| = 1).
    static double F2(double x) noexcept {
        const double a = std::abs(x);
        if (a <= 1.0) return x * x * x / 6.0;
        const double g = 0.5 * a * a - 0.5 * a + 1.0 / 6.0;
        return x < 0.0 ? -g : g;
    }
};

struct Tanh {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static double f(double x) noexcept { return std::tanh(x); }
    static double peak(double a) noexcept { return std::tanh(std::abs(a)); }
    /// log(cosh(x)), stable for large |x|.
    static double F(double x) noexcept {
        const double a = std::abs(x);
        return a + std::log1p(std::exp(-2.0 * a)) - std::numbers::ln2;
    }

    /// Below this |x| F2 uses its Taylor series; the closed form cancels catastrophically near 0.
    static constexpr double kF2SeriesLimit = 0.125;

    /// Second antiderivative: the integral of log(cosh(t)) from 0 to x (odd). DECISIONS D-016.
    /// |x| >= 0.125: closed form x^2/2 - |x| ln 2 + Li2(-exp(-2|x|))/2 + pi^2/24 (from
    ///   log cosh t = t - ln 2 + log1p(exp(-2t)) and d/dt Li2(-exp(-2t)) = 2 log1p(exp(-2t))).
    ///   Li2(-u) is summed with its Bernoulli series in z = -log1p(u), Li2 = sum B_k z^(k+1)/(k+1)!,
    ///   which converges like (z / 2 pi)^2 per term; |z| <= ln 2, so the 8 terms kept truncate
    ///   below 1e-18. Large |x| needs no special case: exp underflows to 0 and z = 0.
    /// |x| < 0.125: Taylor series x^3/6 - x^5/60 + ... to x^15 (truncation below 1e-17 relative).
    /// Error: a few ulp of the cancelling terms (about 0.41) below |x| = 1, i.e. under 3e-16
    /// absolute, and near-ulp relative above; checked against quadrature in test_adaa2.
    static double F2(double x) noexcept {
        const double a = std::abs(x);
        double g;
        if (a < kF2SeriesLimit) {
            const double a2 = a * a;
            g = a * a2 *
                (1.0 / 6.0 +
                 a2 * (-1.0 / 60.0 +
                       a2 * (1.0 / 315.0 +
                             a2 * (-17.0 / 22680.0 +
                                   a2 * (31.0 / 155925.0 + a2 * (-691.0 / 12162150.0 + a2 * (21844.0 / 1277025750.0)))))));
        } else {
            // B_2k / (2k + 1)! for k = 1..8.
            constexpr double c1 = (1.0 / 6.0) / 6.0;
            constexpr double c2 = (-1.0 / 30.0) / 120.0;
            constexpr double c3 = (1.0 / 42.0) / 5040.0;
            constexpr double c4 = (-1.0 / 30.0) / 362880.0;
            constexpr double c5 = (5.0 / 66.0) / 39916800.0;
            constexpr double c6 = (-691.0 / 2730.0) / 6227020800.0;
            constexpr double c7 = (7.0 / 6.0) / 1307674368000.0;
            constexpr double c8 = (-3617.0 / 510.0) / 355687428096000.0;
            const double z = -std::log1p(std::exp(-2.0 * a));
            const double z2 = z * z;
            const double li2 =
                z - 0.25 * z2 + z * z2 * (c1 + z2 * (c2 + z2 * (c3 + z2 * (c4 + z2 * (c5 + z2 * (c6 + z2 * (c7 + z2 * c8)))))));
            g = (std::numbers::pi * std::numbers::pi / 24.0 - a * std::numbers::ln2) + 0.5 * a * a + 0.5 * li2;
        }
        return x < 0.0 ? -g : g;
    }
};

/// Cubic soft clip: 1.5x - 0.5x^3 on [-1, 1], saturates at +-1.
struct Cubic {
    static constexpr double kSmallSignalGain = 1.5; // +3.5 dB
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static double f(double x) noexcept {
        if (x >= 1.0) return 1.0;
        if (x <= -1.0) return -1.0;
        return 1.5 * x - 0.5 * x * x * x;
    }
    /// f rises monotonically on [0, 1] (slope 1.5 (1 - x^2)) and is 1 beyond.
    static double peak(double a) noexcept { return f(std::abs(a)); }
    static double F(double x) noexcept {
        const double a = std::abs(x);
        if (a >= 1.0) return a - 0.375; // continuity at |x| = 1: 0.75 - 0.125 = 0.625 = 1 - 0.375
        const double x2 = x * x;
        return 0.75 * x2 - 0.125 * x2 * x2;
    }
    /// x^3/4 - x^5/40 inside (0.225 at 1), sign(x) (x^2/2 - 0.375 |x| + 0.1) outside.
    static double F2(double x) noexcept {
        const double a = std::abs(x);
        if (a < 1.0) {
            const double x2 = x * x;
            return x * x2 * (0.25 - 0.025 * x2);
        }
        const double g = 0.5 * a * a - 0.375 * a + 0.1;
        return x < 0.0 ? -g : g;
    }
};

/// Sine fold: sin(x). Antiderivatives -cos(x) and -sin(x).
struct SineFold {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static double f(double x) noexcept { return std::sin(x); }
    static double peak(double a) noexcept {
        const double m = std::abs(a);
        return m >= 0.5 * std::numbers::pi ? 1.0 : std::sin(m);
    }
    static double F(double x) noexcept { return -std::cos(x); }
    static double F2(double x) noexcept { return -std::sin(x); }
};

/// Square-ish overdrive (P1-DSP-011, D-026): f(x) = sign(x) (1 - exp(-4 |x|)). Odd (no DC blocker
/// needed), bounded by 1, monotone, slope 4 at the origin; flatter tops than tanh (a 0 dBFS sine
/// at unity drive reads about 0.84 mean/peak against 0.69 for tanh).
/// F(x) = |x| + (exp(-4 |x|) - 1) / 4, F2(x) = sign(x) (x^2 / 2 - |x| / 4 + (1 - exp(-4 |x|)) / 16).
/// expm1 keeps f and F accurate near 0; F2 cancels there (its x and x^2 terms vanish), so below
/// kF2SeriesLimit it uses its Taylor series.
/// For aliasing, unity drive is +12 dB: the slope 4 at the origin acts as drive, so a 0 dBFS sine
/// at unity drive aliases like tanh at drive 4 (D-089; the live renderer runs it at 8x).
struct Overdrive {
    static constexpr double kSmallSignalGain = 4.0; // +12.04 dB
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static double f(double x) noexcept {
        const double g = -std::expm1(-4.0 * std::abs(x));
        return x < 0.0 ? -g : g;
    }
    static double peak(double a) noexcept { return f(std::abs(a)); }
    static double F(double x) noexcept {
        const double a = std::abs(x);
        return a + 0.25 * std::expm1(-4.0 * a);
    }

    /// Below this |x| F2 uses its Taylor series; the closed form cancels near 0.
    static constexpr double kF2SeriesLimit = 0.125;

    /// |x| < 0.125: sum_{k=3..16} (-1)^(k+1) 4^(k-2) |x|^k / k! (truncation below 1e-18 relative).
    /// Above: the closed form; its terms are at most a few times the result for |x| >= 0.125, so
    /// the error is a few ulp of 0.03, under 1e-17 absolute near the switch.
    static double F2(double x) noexcept {
        const double a = std::abs(x);
        double g;
        if (a < kF2SeriesLimit) {
            // c_k = (-1)^(k+1) 4^(k-2) / k!, k = 3..16, Horner in a.
            constexpr double c3 = 4.0 / 6.0;
            constexpr double c4 = -16.0 / 24.0;
            constexpr double c5 = 64.0 / 120.0;
            constexpr double c6 = -256.0 / 720.0;
            constexpr double c7 = 1024.0 / 5040.0;
            constexpr double c8 = -4096.0 / 40320.0;
            constexpr double c9 = 16384.0 / 362880.0;
            constexpr double c10 = -65536.0 / 3628800.0;
            constexpr double c11 = 262144.0 / 39916800.0;
            constexpr double c12 = -1048576.0 / 479001600.0;
            constexpr double c13 = 4194304.0 / 6227020800.0;
            constexpr double c14 = -16777216.0 / 87178291200.0;
            constexpr double c15 = 67108864.0 / 1307674368000.0;
            constexpr double c16 = -268435456.0 / 20922789888000.0;
            g = a * a * a *
                (c3 + a * (c4 + a * (c5 + a * (c6 + a * (c7 + a * (c8 + a * (c9 + a * (c10 + a * (c11 + a * (c12 + a * (c13 + a * (c14 + a * (c15 + a * c16)))))))))))));
        } else {
            g = (0.5 * a * a - 0.25 * a) - 0.0625 * std::expm1(-4.0 * a);
        }
        return x < 0.0 ? -g : g;
    }
};

} // namespace shape

/// A memoryless shape usable in ShaperStage: f, its antiderivatives F and F2, the slope at the
/// origin kSmallSignalGain, the output peak bound peak(a) and the 8x switch level
/// kLiveHqSwitchLevel (see the header comment).
template <typename Fn>
concept Shape = requires(double x) {
    { Fn::f(x) } -> std::convertible_to<double>;
    { Fn::F(x) } -> std::convertible_to<double>;
    { Fn::F2(x) } -> std::convertible_to<double>;
    { Fn::peak(x) } -> std::convertible_to<double>;
    { Fn::kSmallSignalGain } -> std::convertible_to<double>;
    { Fn::kLiveHqSwitchLevel } -> std::convertible_to<double>;
};

/// Relative epsilon for the ADAA ill-conditioning fallback.
inline constexpr double kAdaaRelEps = 1.0e-5;

/// True when a and b are too close for a divided difference (relative epsilon rule).
inline bool adaaIllConditioned(double a, double b) noexcept {
    return !(std::abs(a - b) > kAdaaRelEps * std::max(1.0, std::max(std::abs(a), std::abs(b))));
}

template <typename Fn>
class Adaa1 {
public:
    /// Block interface (P1-DSP-001): memoryless apart from one sample of state, so prepare() only
    /// resets. The rate and block size do not change the maths.
    void prepare(double /*sampleRate*/, int /*maxBlock*/) noexcept { reset(); }

    void reset() noexcept {
        x1_ = 0.0;
        F1_ = Fn::F(0.0);
    }

    double tick(double x) noexcept {
        const double dx = x - x1_;
        const double F0 = Fn::F(x);
        double y;
        if (std::abs(dx) > kAdaaRelEps * std::max(1.0, std::max(std::abs(x), std::abs(x1_)))) {
            y = (F0 - F1_) / dx;
        } else {
            y = Fn::f(0.5 * (x + x1_));
        }
        x1_ = x;
        F1_ = F0;
        return y;
    }

    /// In-place block processing with pre-gain (drive) and post-gain.
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
        const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * drive) * outGain);
        }
    }

private:
    double x1_ = 0.0;
    double F1_ = 0.0;
};

/// Second-order ADAA (reference renderer only, BRIEF 6.2). One sample of delay. Precision: the
/// second divided difference of F2 amplifies its rounding error by about 4 / (dx01 * dx02), so at
/// the ill-conditioning threshold (dx ~ 1e-5) the output error is about 1e-6 (-120 dB); for
/// oversampled audio the steps are far larger and the error is negligible.
template <typename Fn>
class Adaa2 {
public:
    /// Block interface (P1-DSP-001): prepare() only resets (two samples of state, no buffers).
    void prepare(double /*sampleRate*/, int /*maxBlock*/) noexcept { reset(); }

    void reset() noexcept {
        x1_ = 0.0;
        x2_ = 0.0;
        F2x1_ = Fn::F2(0.0);
        d12_ = Fn::F(0.0); // D(0, 0)
    }

    double tick(double x) noexcept {
        const double F2x = Fn::F2(x);
        const double d01 = adaaIllConditioned(x, x1_) ? Fn::F(0.5 * (x + x1_)) : (F2x - F2x1_) / (x - x1_);
        double y;
        if (!adaaIllConditioned(x, x2_)) {
            y = 2.0 * (d01 - d12_) / (x - x2_);
        } else {
            const double xb = 0.5 * (x + x2_);
            const double d = xb - x1_;
            y = adaaIllConditioned(xb, x1_) ? Fn::f(0.5 * (xb + x1_))
                                            : 2.0 / d * (Fn::F(xb) + (F2x1_ - Fn::F2(xb)) / d);
        }
        x2_ = x1_;
        x1_ = x;
        F2x1_ = F2x;
        d12_ = d01;
        return y;
    }

    /// In-place block processing with pre-gain (drive) and post-gain.
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
        const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * drive) * outGain);
        }
    }

private:
    double x1_ = 0.0;
    double x2_ = 0.0;
    double F2x1_ = 0.0;
    double d12_ = 0.0;
};

/// Naive (non anti-aliased) shaper, used as a reference in tests and inside oversampled feedback paths.
template <typename Fn>
inline void processNaive(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = static_cast<float>(Fn::f(static_cast<double>(data[i]) * drive) * outGain);
    }
}

} // namespace km::dsp
