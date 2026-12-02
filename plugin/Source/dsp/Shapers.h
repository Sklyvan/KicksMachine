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
// Each shaper provides f, F (first antiderivative) and F2 (second antiderivative, F2' = F).
// Shapers are small value types: parameterless ones use static members, parameterised ones
// (Waveshapers.h, DrawnCurve.h) const members; Adaa1/Adaa2 hold an instance and call through it.
// Optional `static constexpr bool kAsymmetric = true` marks shapers that are not odd, so
// ShaperStage runs a DC blocker right after them (BRIEF 6.3).

#include "dsp/Realtime.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

namespace shape {

struct HardClip {
    static double f(double x) noexcept { return std::clamp(x, -1.0, 1.0); }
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
    static double f(double x) noexcept { return std::tanh(x); }
    /// Fast paths for heavy drive (D-019: drives up to +48 dB keep most samples here).
    /// |x| > 20: log1p(exp(-2|x|)) < 4.3e-18 is below half an ulp of the other terms of F and F2,
    ///   so they skip exp and log1p entirely.
    /// |x| >= 2: u = exp(-2|x|) <= 0.0184, and log1p(u) and Li2(-u) are summed as their power
    ///   series in u to u^10 (truncation below 1e-19 absolute), which replaces log1p and the
    ///   Bernoulli series. Results agree with the closed form to a few ulp (tested).
    static constexpr double kSaturatedAbs = 20.0;
    static constexpr double kPowerSeriesAbs = 2.0;

    /// log1p(u) for 0 <= u <= 0.0184, to u^10.
    static double log1pSmall(double u) noexcept {
        return u * (1.0 - u * (1.0 / 2.0 - u * (1.0 / 3.0 - u * (1.0 / 4.0 - u * (1.0 / 5.0 - u * (1.0 / 6.0 -
                   u * (1.0 / 7.0 - u * (1.0 / 8.0 - u * (1.0 / 9.0 - u * (1.0 / 10.0))))))))));
    }
    /// Li2(-u) = sum (-u)^k / k^2 for 0 <= u <= 0.0184, to u^10.
    static double li2NegSmall(double u) noexcept {
        return -u * (1.0 - u * (1.0 / 4.0 - u * (1.0 / 9.0 - u * (1.0 / 16.0 - u * (1.0 / 25.0 - u * (1.0 / 36.0 -
                    u * (1.0 / 49.0 - u * (1.0 / 64.0 - u * (1.0 / 81.0 - u * (1.0 / 100.0))))))))));
    }

    /// log(cosh(x)), stable for large |x|.
    static double F(double x) noexcept {
        const double a = std::abs(x);
        if (a > kSaturatedAbs) return a - std::numbers::ln2;
        if (a >= kPowerSeriesAbs) return a + log1pSmall(std::exp(-2.0 * a)) - std::numbers::ln2;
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
        if (a > kSaturatedAbs) {
            g = (std::numbers::pi * std::numbers::pi / 24.0 - a * std::numbers::ln2) + 0.5 * a * a; // Li2 term < 2.2e-18
        } else if (a >= kPowerSeriesAbs) {
            const double li2 = li2NegSmall(std::exp(-2.0 * a));
            g = (std::numbers::pi * std::numbers::pi / 24.0 - a * std::numbers::ln2) + 0.5 * a * a + 0.5 * li2;
        } else if (a < kF2SeriesLimit) {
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
    static double f(double x) noexcept {
        if (x >= 1.0) return 1.0;
        if (x <= -1.0) return -1.0;
        return 1.5 * x - 0.5 * x * x * x;
    }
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
    static constexpr bool kBoundedDrive = true; // folds grow without bound with drive (D-019)
    static double f(double x) noexcept { return std::sin(x); }
    static double F(double x) noexcept { return -std::cos(x); }
    static double F2(double x) noexcept { return -std::sin(x); }
};

} // namespace shape

/// Drive mapping for folding shapers (DECISIONS D-019). A folder's bandwidth grows without bound
/// with drive (every extra unit of drive adds folds), so no oversampling factor keeps it alias-free
/// up to +48 dB. Shapers that declare `static constexpr bool kBoundedDrive = true` get their drive
/// mapped in dB: identity up to +12 dB (the literal aliasing gate is unchanged), then compressed
/// smoothly (C1 at +12 dB) towards +24 dB: dB_eff = 12 + 12 tanh((dB - 12) / 12). +24 dB in gives
/// +21.1 dB, +48 dB gives +23.9 dB, so the fold count stays bounded (under 8 folds per half cycle
/// of a full-scale input).
inline constexpr double kFoldDriveKneeDb = 12.0;
inline constexpr double kFoldDriveSpanDb = 12.0;

inline double boundedFoldDrive(double drive) noexcept {
    constexpr double knee = 3.9810717055349722; // 10^(12/20)
    if (!(drive > knee)) return drive;           // identity up to +12 dB (and for NaN)
    const double db = 20.0 * std::log10(drive);
    const double eff = kFoldDriveKneeDb + kFoldDriveSpanDb * std::tanh((db - kFoldDriveKneeDb) / kFoldDriveSpanDb);
    return std::pow(10.0, eff / 20.0);
}

template <typename Fn>
constexpr bool shaperHasBoundedDrive() noexcept {
    if constexpr (requires { Fn::kBoundedDrive; }) return Fn::kBoundedDrive;
    else return false;
}

/// The drive a shaper actually sees for a nominal drive (identity except for folding shapers).
template <typename Fn>
double effectiveDrive(double drive) noexcept {
    if constexpr (shaperHasBoundedDrive<Fn>()) return boundedFoldDrive(drive);
    else return drive;
}

/// True when Fn declares itself asymmetric (not odd), i.e. its output needs a DC blocker.
template <typename Fn>
constexpr bool shaperIsAsymmetric() noexcept {
    if constexpr (requires { Fn::kAsymmetric; }) return Fn::kAsymmetric;
    else return false;
}

/// Relative epsilon for the ADAA ill-conditioning fallback.
inline constexpr double kAdaaRelEps = 1.0e-5;

/// True when a and b are too close for a divided difference (relative epsilon rule).
inline bool adaaIllConditioned(double a, double b) noexcept {
    return !(std::abs(a - b) > kAdaaRelEps * std::max(1.0, std::max(std::abs(a), std::abs(b))));
}

template <typename Fn>
class Adaa1 {
public:
    /// Sets the shaper parameters. Keeps the ADAA state consistent (F of the last input is
    /// recomputed with the new curve), so a parameter change never produces a spike. Cheap, no allocation.
    /// Threading: audio thread only, between process() calls (not concurrent with process()). The
    /// new curve applies as a step at the block boundary: the engine must smooth parameter changes
    /// (per-block steps small enough not to click) before calling it.
    void setShaper(const Fn& fn) noexcept {
        fn_ = fn;
        F1_ = fn_.F(x1_);
    }
    const Fn& shaper() const noexcept { return fn_; }

    void reset() noexcept {
        x1_ = 0.0;
        F1_ = fn_.F(0.0);
    }

    double tick(double x) noexcept {
        const double dx = x - x1_;
        const double F0 = fn_.F(x);
        double y;
        if (std::abs(dx) > kAdaaRelEps * std::max(1.0, std::max(std::abs(x), std::abs(x1_)))) {
            y = (F0 - F1_) / dx;
        } else {
            y = fn_.f(0.5 * (x + x1_));
        }
        x1_ = x;
        F1_ = F0;
        return y;
    }

    /// In-place block processing with pre-gain (drive) and post-gain.
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept KM_REALTIME {
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * drive) * outGain);
        }
    }

private:
    Fn fn_{};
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
    /// Sets the shaper parameters and recomputes the cached F2(x[n-1]) and D(x[n-1], x[n-2]) with
    /// the new curve, so a parameter change never produces a spike. Cheap, no allocation.
    /// Threading: audio thread only, between process() calls; the engine smooths parameter steps.
    void setShaper(const Fn& fn) noexcept {
        fn_ = fn;
        F2x1_ = fn_.F2(x1_);
        d12_ = adaaIllConditioned(x1_, x2_) ? fn_.F(0.5 * (x1_ + x2_)) : (F2x1_ - fn_.F2(x2_)) / (x1_ - x2_);
    }
    const Fn& shaper() const noexcept { return fn_; }

    void reset() noexcept {
        x1_ = 0.0;
        x2_ = 0.0;
        F2x1_ = fn_.F2(0.0);
        d12_ = fn_.F(0.0); // D(0, 0)
    }

    double tick(double x) noexcept {
        const double F2x = fn_.F2(x);
        const double d01 = adaaIllConditioned(x, x1_) ? fn_.F(0.5 * (x + x1_)) : (F2x - F2x1_) / (x - x1_);
        double y;
        if (!adaaIllConditioned(x, x2_)) {
            y = 2.0 * (d01 - d12_) / (x - x2_);
        } else {
            const double xb = 0.5 * (x + x2_);
            const double d = xb - x1_;
            y = adaaIllConditioned(xb, x1_) ? fn_.f(0.5 * (xb + x1_))
                                            : 2.0 / d * (fn_.F(xb) + (F2x1_ - fn_.F2(xb)) / d);
        }
        x2_ = x1_;
        x1_ = x;
        F2x1_ = F2x;
        d12_ = d01;
        return y;
    }

    /// In-place block processing with pre-gain (drive) and post-gain.
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept KM_REALTIME {
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * drive) * outGain);
        }
    }

private:
    Fn fn_{};
    double x1_ = 0.0;
    double x2_ = 0.0;
    double F2x1_ = 0.0;
    double d12_ = 0.0;
};

/// Naive (non anti-aliased) shaper, used as a reference in tests and inside oversampled feedback paths.
template <typename Fn>
inline void processNaiveWith(const Fn& fn, float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = static_cast<float>(fn.f(static_cast<double>(data[i]) * drive) * outGain);
    }
}

/// Naive shaper for parameterless shapers (default-constructed Fn).
template <typename Fn>
inline void processNaive(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
    processNaiveWith(Fn{}, data, n, drive, outGain);
}

} // namespace km::dsp
