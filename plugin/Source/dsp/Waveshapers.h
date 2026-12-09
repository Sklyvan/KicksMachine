#pragma once
// Remaining memoryless shapers (BRIEF 6.1 "clippers and shapers", feature P3-DSP-004): diode,
// waveshaper with selectable curves, inflator curve, half-sine, wavefolder and bitcrusher.
// Used by: every layer's clip/drive chain (all styles).
//
// Each shaper is a small value type with f (transfer curve), F (first antiderivative) and F2
// (second antiderivative), so it runs under Adaa1 (live), Adaa2 (reference) and inside a
// NonlinearStage (BRIEF 6.2; skill adaa-and-oversampling-rules). Antiderivatives are closed form,
// exact up to double rounding; derivations are next to each function and checked against
// numerical integration in tests/unit/test_waveshapers.cpp. Parameters are set from the control
// side (per block) through ShaperStage::setShaper(), which keeps the ADAA state consistent.
// Only `Diode` is asymmetric (kAsymmetric): NonlinearStage adds a DC blocker after it.
// Every shaper declares kSmallSignalGain, its slope at the origin (D-089); a parameterised one
// declares the largest slope over its parameter range and reports the slope of its current
// parameters through smallSignalGain() (D-122). Every shaper also gives peak(a), the exact largest
// |f(x)| for |x| <= a for its current parameters (Shape concept, NonlinearStage::liveQuality()),
// and kLiveHqSwitchLevel, the 8x switch level (D-089): +3 dB for curves that are C1 everywhere; a
// curve with a corner where its argument reaches +-1 (an input clamp) switches as soon as it gets
// there, at min(+3 dB, slope at the origin), like HardClip. Parameterised shapers declare the
// lowest level over their range and give the current one through liveHqSwitchLevel().
// DECISIONS D-040 (curve definitions) and D-041 (bitcrusher scope).

#include "dsp/Shapers.h"
#include "dsp/WaveshaperTables.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace km::dsp::shape {

namespace detail {
inline double sgn(double x) noexcept { return x < 0.0 ? -1.0 : 1.0; }

/// Antiderivatives of an odd curve from the binade tables of WaveshaperTables.h (D-022). `T` is
/// one of waveshaper_tables::Atan, ::Algebraic. Every function takes a = |x| >= 0.
namespace odd_table {
namespace wt = waveshaper_tables;
/// Interval of a in [kLo, kHi): binade from the exponent bits, sub-interval from the top mantissa bits.
inline int index(double a) noexcept {
    const auto bits = std::bit_cast<std::uint64_t>(a);
    const int e = static_cast<int>(bits >> 52) - 1023;
    const int s = static_cast<int>((bits >> (52 - wt::kSubBits)) & (wt::kSub - 1));
    return (e - wt::kMinExp) * wt::kSub + s;
}
template <typename T>
double F2(double a) noexcept {
    const auto k = static_cast<std::size_t>(index(a));
    const double t = a - T::kCentre[k]; // exact (Sterbenz): a and the centre share a binade
    const auto& b = T::kF2[k];
    double p = b[T::kDegree];
    for (int j = T::kDegree - 1; j >= 0; --j) p = p * t + b[static_cast<std::size_t>(j)];
    return p;
}
template <typename T>
double F(double a) noexcept {
    const auto k = static_cast<std::size_t>(index(a));
    const double t = a - T::kCentre[k];
    const auto& b = T::kF[k];
    double p = b[T::kDegree - 1];
    for (int j = T::kDegree - 2; j >= 0; --j) p = p * t + b[static_cast<std::size_t>(j)];
    return p;
}
/// Taylor series around 0 for a < kLo: F2 = a^3 P(a^2), F = a^2 Q(a^2).
template <typename T>
double seriesF2(double a) noexcept {
    const double a2 = a * a;
    double p = T::kSeriesF2[T::kSeriesTerms - 1];
    for (int j = T::kSeriesTerms - 2; j >= 0; --j) p = p * a2 + T::kSeriesF2[static_cast<std::size_t>(j)];
    return a * a2 * p;
}
template <typename T>
double seriesF(double a) noexcept {
    const double a2 = a * a;
    double p = T::kSeriesF[T::kSeriesTerms - 1];
    for (int j = T::kSeriesTerms - 2; j >= 0; --j) p = p * a2 + T::kSeriesF[static_cast<std::size_t>(j)];
    return a2 * p;
}
/// Even F of an odd curve: series, tables, then the closed form `closedF` (also for NaN).
template <typename T, typename Closed>
double evenF(double x, Closed closedF) noexcept {
    const double a = std::abs(x);
    if (a < wt::kLo) return seriesF<T>(a);
    if (a < wt::kHi) return F<T>(a);
    return closedF(a);
}
/// Odd F2 of an odd curve: series, tables, then the closed form `closedF2` (also for NaN).
template <typename T, typename Closed>
double oddF2(double x, Closed closedF2) noexcept {
    const double a = std::abs(x);
    double g;
    if (a < wt::kLo) g = seriesF2<T>(a);
    else if (a < wt::kHi) g = F2<T>(a);
    else g = closedF2(a);
    return x < 0.0 ? -g : g;
}
} // namespace odd_table
} // namespace detail

/// Arctangent soft clip scaled to unit slope at 0 and +-1 asymptotes: f = atan(c x) / c, c = pi/2.
/// F and F2 (D-022): Taylor series below 2^-6, Taylor tables on [2^-6, 1024) (WaveshaperTables.h,
/// tools/dsp_design/design_waveshaper_tables.py; truncation below 2^-58 relative, about 1 ulp
/// measured against mpmath), closed form beyond. No atan or log1p per call below 1024: the closed
/// form costs both and was the hot loop of four atan groups at 16x (PR #7 review round 2).
struct Atan {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static constexpr double c = 0.5 * std::numbers::pi;
    /// Unscaled antiderivatives of atan(u): A = u atan u - ln(1 + u^2) / 2,
    /// A2 = (u^2 - 1)/2 atan u + u/2 - u/2 ln(1 + u^2) (A2' = A).
    static double A(double u) noexcept { return u * std::atan(u) - 0.5 * std::log1p(u * u); }
    static double A2(double u) noexcept {
        return 0.5 * (u * u - 1.0) * std::atan(u) + 0.5 * u - 0.5 * u * std::log1p(u * u);
    }
    static double f(double x) noexcept { return std::atan(c * x) / c; }
    /// Odd and increasing: the value at |a|.
    static double peak(double a) noexcept { return f(std::abs(a)); }
    /// Closed forms, used for |x| >= 1024 (they cancel near 0, where the series takes over).
    static double FClosed(double x) noexcept { return A(c * x) / (c * c); }
    static double F2Closed(double x) noexcept { return A2(c * x) / (c * c * c); }
    static double F(double x) noexcept {
        return detail::odd_table::evenF<waveshaper_tables::Atan>(x, FClosed);
    }
    static double F2(double x) noexcept {
        return detail::odd_table::oddF2<waveshaper_tables::Atan>(x, F2Closed);
    }
};

/// Algebraic soft clip x / sqrt(1 + x^2). F and F2 as for Atan (D-022): series, tables, closed form
/// from 1024 on (the closed F2 costs an asinh per call).
struct Algebraic {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    static double f(double x) noexcept { return x / std::sqrt(1.0 + x * x); }
    /// Odd and increasing: the value at |a|.
    static double peak(double a) noexcept { return f(std::abs(a)); }
    /// sqrt(1 + x^2) - 1, written without cancellation near 0.
    static double FClosed(double x) noexcept {
        const double r = std::sqrt(1.0 + x * x);
        return x * x / (r + 1.0);
    }
    /// (x sqrt(1 + x^2) + asinh x) / 2 - x.
    static double F2Closed(double x) noexcept { return 0.5 * (x * std::sqrt(1.0 + x * x) + std::asinh(x)) - x; }
    static double F(double x) noexcept {
        return detail::odd_table::evenF<waveshaper_tables::Algebraic>(x, FClosed);
    }
    static double F2(double x) noexcept {
        return detail::odd_table::oddF2<waveshaper_tables::Algebraic>(x, F2Closed);
    }
};

/// Waveshaper with a selectable analytic curve (all odd). Per-sample switch, no virtual dispatch.
struct Waveshaper {
    enum class Curve { Tanh, Atan, Algebraic, Cubic, HardClip };
    /// Steepest curve at the origin: cubic, 1.5.
    static constexpr double kSmallSignalGain = Cubic::kSmallSignalGain;
    /// Every curve is a monotone saturator (D-211).
    static constexpr bool kMonotoneSaturator = true;
    /// Lowest switch level over the curves: the hard clip's corner, 1.
    static constexpr double kLiveHqSwitchLevel = HardClip::kLiveHqSwitchLevel;

    void setCurve(Curve c) noexcept { curve = c; }
    /// ADAA2 near-region fallback (D-120) for the tanh curve only; the other curves keep the eager form.
    bool adaa2NearFallback() const noexcept { return curve == Curve::Tanh; }
    /// Reference FIR 8x above drive 16 (D-121) for the tanh curve only.
    bool referenceFir8xAtHighDrive() const noexcept { return curve == Curve::Tanh; }
    /// The hard-clip curve is exactly linear for |x| <= 1 (D-124); the others curve from 0.
    double linearUpTo() const noexcept { return curve == Curve::HardClip ? 1.0 : 0.0; }
    /// Only the hard-clip curve has a corner (D-213); the cubic meets its flat part with slope 0.
    bool hasCorner() const noexcept { return curve == Curve::HardClip; }
    /// Slope at the origin of the current curve.
    double smallSignalGain() const noexcept {
        return curve == Curve::Cubic ? Cubic::kSmallSignalGain : 1.0; // tanh, atan, algebraic, hard clip: 1
    }
    /// 8x switch level of the current curve.
    double liveHqSwitchLevel() const noexcept {
        return curve == Curve::HardClip ? HardClip::kLiveHqSwitchLevel : kLiveHqGainThreshold;
    }

    double f(double x) const noexcept {
        switch (curve) {
        case Curve::Tanh: return Tanh::f(x);
        case Curve::Atan: return Atan::f(x);
        case Curve::Algebraic: return Algebraic::f(x);
        case Curve::Cubic: return Cubic::f(x);
        case Curve::HardClip: return HardClip::f(x);
        }
        return x;
    }
    double F(double x) const noexcept {
        switch (curve) {
        case Curve::Tanh: return Tanh::F(x);
        case Curve::Atan: return Atan::F(x);
        case Curve::Algebraic: return Algebraic::F(x);
        case Curve::Cubic: return Cubic::F(x);
        case Curve::HardClip: return HardClip::F(x);
        }
        return 0.5 * x * x;
    }
    double F2(double x) const noexcept {
        switch (curve) {
        case Curve::Tanh: return Tanh::F2(x);
        case Curve::Atan: return Atan::F2(x);
        case Curve::Algebraic: return Algebraic::F2(x);
        case Curve::Cubic: return Cubic::F2(x);
        case Curve::HardClip: return HardClip::F2(x);
        }
        return x * x * x / 6.0;
    }
    /// Every curve is odd and non-decreasing: the curve's own peak.
    double peak(double a) const noexcept {
        switch (curve) {
        case Curve::Tanh: return Tanh::peak(a);
        case Curve::Atan: return Atan::peak(a);
        case Curve::Algebraic: return Algebraic::peak(a);
        case Curve::Cubic: return Cubic::peak(a);
        case Curve::HardClip: return HardClip::peak(a);
        }
        return std::abs(a);
    }

    Curve curve = Curve::Tanh;
};

/// Diode-style asymmetric soft clip: the forward (positive) half saturates at +1 like tanh, the
/// reverse half is softer and saturates at -1/a: f = tanh(x) for x >= 0, tanh(a x)/a for x < 0,
/// a = 1 - 0.8 asymmetry. Slope 1 and curvature 0 on both sides of 0 (C2). Generates even
/// harmonics and DC, hence kAsymmetric.
struct Diode {
    static constexpr bool kAsymmetric = true;
    static constexpr double kSmallSignalGain = 1.0; // both halves leave 0 with slope 1
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold; // C2
    /// ADAA2 near-region fallback (D-120): sup|f''| * max(1, x^2) = 0.7698 / a, at most 3.85.
    static constexpr bool kAdaa2NearFallback = true;
    /// Reference FIR 8x above drive 16 (D-121): both halves are tanh curves, measured at every asymmetry.
    static constexpr bool kReferenceFir8xAtHighDrive = true;

    /// asymmetry in [0, 1]: 0 is a symmetric tanh, 1 lets the negative half reach -5.
    void setAsymmetry(double asymmetry) noexcept { a = 1.0 - 0.8 * std::clamp(asymmetry, 0.0, 1.0); }

    double f(double x) const noexcept { return x >= 0.0 ? std::tanh(x) : std::tanh(a * x) / a; }
    double F(double x) const noexcept { return x >= 0.0 ? Tanh::F(x) : Tanh::F(a * x) / (a * a); }
    double F2(double x) const noexcept { return x >= 0.0 ? Tanh::F2(x) : Tanh::F2(a * x) / (a * a * a); }
    /// Increasing: the larger of the two ends, |f(-m)| = tanh(a m) / a >= tanh(m) for a <= 1.
    double peak(double x) const noexcept {
        const double m = std::abs(x);
        return std::max(std::tanh(m), std::tanh(a * m) / a);
    }

    double a = 0.6;
};

/// Half-sine shaper: half a period of a sine as the transfer curve, f = sin(pi x / 2) on [-1, 1],
/// +-1 beyond. Unity-gain-ish soft clip whose slope reaches 0 exactly at the knee (C1), so it is
/// smoother than the hard clip and, unlike the sine fold, never folds back.
struct HalfSine {
    static constexpr double c = 0.5 * std::numbers::pi;
    static constexpr double kSmallSignalGain = c; // +3.92 dB
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold; // C1 at the knee

    static double f(double x) noexcept { return std::abs(x) <= 1.0 ? std::sin(c * x) : detail::sgn(x); }
    /// Odd and non-decreasing: the value at |a| (1 from the knee on).
    static double peak(double a) noexcept { return f(std::abs(a)); }
    /// (1 - cos(c s)) / c = 2 sin^2(c s / 2) / c for s = |x| <= 1; 1/c + (s - 1) beyond (even).
    static double F(double x) noexcept {
        const double s = std::abs(x);
        if (s <= 1.0) {
            const double h = std::sin(0.5 * c * s);
            return 2.0 * h * h / c;
        }
        return 1.0 / c + (s - 1.0);
    }
    /// (s - sin(c s)/c) / c inside; G2(1) + (s - 1)/c + (s - 1)^2/2 beyond, G2(1) = 1/c - 1/c^2 (odd).
    static double F2(double x) noexcept {
        const double s = std::abs(x);
        double g;
        if (s <= 1.0) {
            g = (s - std::sin(c * s) / c) / c;
        } else {
            const double t = s - 1.0;
            g = (1.0 / c - 1.0 / (c * c)) + t / c + 0.5 * t * t;
        }
        return x < 0.0 ? -g : g;
    }
};

/// Inflator curve (the widely used open reverse-engineering of the Oxford Inflator transfer curve):
/// on s = |x| < 1, g(s) = A s + B s^2 + C s^3 - D (s^2 - 2 s^3 + s^4) with
/// A = 1.5 + curve, B = -2 curve, C = curve - 0.5, D = 1/16 - curve/4 + curve^2/4; g(1) = 1, g'(1) = 0.
/// f = (1 - effect) clamp(x) + effect sign(x) g(|clamp(x)|): input clipped at 0 dBFS (the
/// original's clip switch, always on so the output is bounded), odd, C1 at the knee.
struct Inflator {
    /// Slope at 0 is (1 - effect) + effect (1.5 + curve): largest at curve +50 %, effect 100 %.
    static constexpr double kSmallSignalGain = 2.0;
    /// Non-decreasing for every curve and effect; its steepest slope is maxSlopeWithin() (D-210, D-211).
    static constexpr bool kMonotoneSaturator = true;
    /// Lowest switch level: below 100 % effect the dry part keeps the input clamp's corner at +-1,
    /// reached at level min(+3 dB, slope), and the gentlest slope is 1 (curve -50 %).
    static constexpr double kLiveHqSwitchLevel = 1.0;

    Inflator() noexcept { update(); }
    /// Slope at the origin for the current curve and effect.
    double smallSignalGain() const noexcept { return (1.0 - e_) + e_ * k1_; }
    /// 8x switch level for the current parameters: at 100 % effect the curve is C1 (g'(1) = 0), so
    /// +3 dB; below it the clamp corner at +-1 is reached at level = slope.
    double liveHqSwitchLevel() const noexcept {
        return e_ < 1.0 ? std::min(kLiveHqGainThreshold, smallSignalGain()) : kLiveHqGainThreshold;
    }
    /// Below 100 % effect the dry part keeps the input clamp's corner at +-1 (slope step
    /// 1 - effect, D-213); at 100 % the curve is C1.
    bool hasCorner() const noexcept { return e_ < 1.0; }

    /// curve in [-0.5, 0.5] (the original's -50..+50 %), effect in [0, 1] (dry/wet of the curve).
    void setCurve(double curve) noexcept {
        curve_ = std::clamp(curve, -0.5, 0.5);
        update();
    }
    void setEffect(double effect) noexcept { e_ = std::clamp(effect, 0.0, 1.0); }

    double f(double x) const noexcept {
        const double s = std::abs(x);
        const double wet = s < 1.0 ? s * (k1_ + s * (k2_ + s * (k3_ + s * k4_))) : 1.0;
        return (1.0 - e_) * HardClip::f(x) + e_ * detail::sgn(x) * wet;
    }
    /// Odd and non-decreasing for every curve and effect (g' >= 0 on [0, 1], zero at the knee):
    /// the value at |a|.
    double peak(double a) const noexcept { return f(std::abs(a)); }
    /// Steepest slope of f over |x| <= a (D-210): (1 - effect) + effect max g'(s) over s in
    /// [0, min(|a|, 1)]; beyond the knee the curve is flat. g' is a cubic, so its maximum sits at an
    /// end of that range or at a root of g'' inside it. At curve -50 % the slope rises from 1 at the
    /// origin to about 1.30 at s = 0.366; from curve 0 upwards the origin is the steepest point.
    /// Never below smallSignalGain(). Control side (the layout rule and the live policy); NaN reads
    /// the whole curve.
    double maxSlopeWithin(double a) const noexcept {
        const double m0 = std::abs(a);
        const double m = m0 < 1.0 ? m0 : 1.0; // NaN: the whole curve
        const auto slope = [this](double s) noexcept { return k1_ + s * (2.0 * k2_ + s * (3.0 * k3_ + s * 4.0 * k4_)); };
        double best = std::max(slope(0.0), slope(m));
        // g''(s) = 2 k2 + 6 k3 s + 12 k4 s^2
        const double qa = 12.0 * k4_, qb = 6.0 * k3_, qc = 2.0 * k2_;
        const auto consider = [&](double s) noexcept {
            if (s > 0.0 && s < m) best = std::max(best, slope(s));
        };
        if (qa != 0.0) {
            const double disc = qb * qb - 4.0 * qa * qc;
            if (disc >= 0.0) {
                const double r = std::sqrt(disc);
                consider((-qb + r) / (2.0 * qa));
                consider((-qb - r) / (2.0 * qa));
            }
        } else if (qb != 0.0) {
            consider(-qc / qb);
        }
        return (1.0 - e_) + e_ * best;
    }
    double F(double x) const noexcept { return (1.0 - e_) * HardClip::F(x) + e_ * G(std::abs(x)); }
    double F2(double x) const noexcept {
        const double g = G2(std::abs(x));
        return (1.0 - e_) * HardClip::F2(x) + e_ * (x < 0.0 ? -g : g);
    }

private:
    void update() noexcept {
        const double c = curve_;
        const double A = 1.5 + c, B = -2.0 * c, C = c - 0.5, D = 0.0625 - 0.25 * c + 0.25 * c * c;
        // g(s) = k1 s + k2 s^2 + k3 s^3 + k4 s^4
        k1_ = A;
        k2_ = B - D;
        k3_ = C + 2.0 * D;
        k4_ = -D;
        G1_ = Gin(1.0);
        G21_ = G2in(1.0);
    }
    /// Antiderivatives of the wet half-curve g on [0, 1).
    double Gin(double s) const noexcept {
        return s * s * (k1_ / 2.0 + s * (k2_ / 3.0 + s * (k3_ / 4.0 + s * k4_ / 5.0)));
    }
    double G2in(double s) const noexcept {
        return s * s * s * (k1_ / 6.0 + s * (k2_ / 12.0 + s * (k3_ / 20.0 + s * k4_ / 30.0)));
    }
    /// Even antiderivative of the wet curve (g = 1 beyond the knee).
    double G(double s) const noexcept { return s < 1.0 ? Gin(s) : G1_ + (s - 1.0); }
    /// Second antiderivative for s >= 0 (made odd by the caller).
    double G2(double s) const noexcept {
        if (s < 1.0) return G2in(s);
        const double t = s - 1.0;
        return G21_ + G1_ * t + 0.5 * t * t;
    }

    double curve_ = 0.0, e_ = 1.0;
    double k1_ = 0.0, k2_ = 0.0, k3_ = 0.0, k4_ = 0.0, G1_ = 0.0, G21_ = 0.0;
};

/// Triangle wavefolder with rounded corners: reflects the signal at +-1 (period 4, odd).
/// softness h in [0.25, 1] rounds every fold corner with a parabola over |d| < h around it (the
/// triangle convolved with a box of width 2h, so the curve is C1 and its harmonics fall like 1/k^3
/// instead of 1/k^2). h = 1 is all parabolas, close to a sine fold. Peaks reach 1 - h/2. The
/// floor 0.25 keeps the aliasing gate at +12 dB drive (the sharp triangle, h = 0, reaches only
/// -77 dBFS reference / -58 dBFS live HQ at 16 to 20 kHz). DECISIONS D-042.
/// With u = x + 1 = 4 n + p (p in [0, 4)), one period is five polynomial segments in p; F and F2
/// are their exact integrals: F(x) = Phi1(p) (f has zero mean), F2(x) = n Gp + Phi2(p) with Gp the
/// integral of Phi1 over one period.
struct Wavefolder {
    static constexpr bool kBoundedDrive = true; // drive maps to a bounded fold count (D-019)
    static constexpr double kSmallSignalGain = 1.0; // the rising edge through 0, at every softness
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold; // rounded corners: C1

    Wavefolder() noexcept { setSoftness(0.5); }

    static constexpr double kMinSoftness = 0.25;

    void setSoftness(double softness) noexcept {
        const double h = std::clamp(softness, kMinSoftness, 1.0);
        // f on each segment as a0 + a1 t + a2 t^2, t = p - start.
        const double c = h > 0.0 ? 0.5 / h : 0.0;
        const double starts[kSegs] = {0.0, h, 2.0 - h, 2.0 + h, 4.0 - h};
        const double a[kSegs][3] = {{-1.0 + 0.5 * h, 0.0, c},  // valley at p = 0 (right half)
                                    {-1.0 + h, 1.0, 0.0},      // rising edge
                                    {1.0 - h, 1.0, -c},        // peak at p = 2
                                    {1.0 - h, -1.0, 0.0},      // falling edge
                                    {-1.0 + h, -1.0, c}};      // valley at p = 4 (left half)
        double F = 0.0, G = 0.0;
        for (int k = 0; k < kSegs; ++k) {
            Seg& s = seg_[k];
            s.start = starts[k];
            s.a0 = a[k][0];
            s.a1 = a[k][1];
            s.a2 = a[k][2];
            s.F0 = F;
            s.G0 = G;
            const double w = (k + 1 < kSegs ? starts[k + 1] : 4.0) - starts[k];
            G = s.Phi2(w);
            F = s.Phi1(w);
        }
        Gp_ = G; // integral of F over one period: F2 drifts by Gp per period
        peak_ = f(1.0);
    }

    /// Odd; rises from 0 to its peak 1 - h/2 at x = 1 (rising edge, then the rounded corner), and
    /// every later fold stays within that peak: the value at |a| up to 1, the peak beyond.
    double peak(double a) const noexcept {
        const double m = std::abs(a);
        return m < 1.0 ? f(m) : peak_;
    }

    double f(double x) const noexcept {
        double n, p;
        const Seg& s = locate(x, n, p);
        const double t = p - s.start;
        return s.a0 + t * (s.a1 + t * s.a2);
    }
    double F(double x) const noexcept {
        double n, p;
        const Seg& s = locate(x, n, p);
        return s.Phi1(p - s.start);
    }
    double F2(double x) const noexcept {
        double n, p;
        const Seg& s = locate(x, n, p);
        return n * Gp_ + s.Phi2(p - s.start);
    }

private:
    static constexpr int kSegs = 5;
    struct Seg {
        double start = 0.0, a0 = 0.0, a1 = 0.0, a2 = 0.0, F0 = 0.0, G0 = 0.0;
        double Phi1(double t) const noexcept { return F0 + t * (a0 + t * (a1 / 2.0 + t * a2 / 3.0)); }
        double Phi2(double t) const noexcept { return G0 + t * (F0 + t * (a0 / 2.0 + t * (a1 / 6.0 + t * a2 / 12.0))); }
    };

    const Seg& locate(double x, double& n, double& p) const noexcept {
        const double u = x + 1.0;
        n = std::floor(u * 0.25);
        p = std::clamp(u - 4.0 * n, 0.0, 4.0); // clamp: rounding guard
        int k = kSegs - 1;
        while (k > 0 && p < seg_[k].start) --k;
        return seg_[k];
    }

    Seg seg_[kSegs]{};
    double Gp_ = 0.0;
    double peak_ = 1.0;
};

/// Bitcrusher pre-quantiser: f = Q(clamp(x, -1, 1)), Q(v) = round(v L) / L, L = 2^(bits - 1)
/// (round half away from zero, so Q is odd). Bit-depth reduction only: sample-rate reduction has
/// memory and is not a memoryless shaper (D-041).
/// With u = v - Q(v) (|u| <= q/2, q = 1/L), for |x| <= 1:
///   F = x^2/2 - u^2/2                  (the error t - Q(t) integrates to u^2/2 over whole steps)
///   F2 = x^3/6 - Q(x) q^2/24 - u^3/6   (u^2/2 integrates to q^3/24 per step)
/// and beyond the clip point both continue with the constant level Q1 = Q(1).
struct Bitcrusher {
    /// A staircase (D-190): at most one per oversampling group outside its linear range.
    static constexpr bool kStaircase = true;
    /// The staircase is flat inside its first step; its gain is the chord slope over whole steps, 1.
    static constexpr double kSmallSignalGain = 1.0;
    /// The input clamp's corner at +-1 (slope 1): any clipping runs at 8x, as HardClip.
    static constexpr double kLiveHqSwitchLevel = HardClip::kLiveHqSwitchLevel;

    Bitcrusher() noexcept { setBits(8.0); }

    /// Registry mapping (DECISIONS D-020): the generic Character parameter 0..1 maps linearly to
    /// 8..16 bits (clamped; NaN reads as 0). The aliasing gate holds over that whole range; depths
    /// below 8 bits are not reachable from the parameter (BLOCKERS P3-DSP-004).
    static constexpr double bitsForCharacter(double character) noexcept {
        const double c = character >= 0.0 ? (character <= 1.0 ? character : 1.0) : 0.0;
        return 8.0 + 8.0 * c;
    }
    void setCharacter(double character) noexcept { setBits(bitsForCharacter(character)); }

    /// bits in [1, 24]; fractional values give intermediate level counts.
    void setBits(double bits) noexcept {
        L_ = std::exp2(std::clamp(bits, 1.0, 24.0) - 1.0);
        q_ = 1.0 / L_;
        Q1_ = quant(1.0);
        const double u1 = 1.0 - Q1_;
        F1_ = 0.5 - 0.5 * u1 * u1;
        F21_ = 1.0 / 6.0 - (Q1_ * q_ * q_ / 24.0 + u1 * u1 * u1 / 6.0);
    }

    double f(double x) const noexcept { return quant(std::clamp(x, -1.0, 1.0)); }
    /// Odd (rounding half away from zero) and non-decreasing: the value at |a|.
    double peak(double a) const noexcept { return f(std::abs(a)); }
    double F(double x) const noexcept {
        const double s = std::abs(x);
        if (s <= 1.0) {
            const double u = x - quant(x);
            return 0.5 * (x * x - u * u);
        }
        return F1_ + Q1_ * (s - 1.0);
    }
    double F2(double x) const noexcept {
        const double s = std::abs(x);
        if (s <= 1.0) {
            const double Q = quant(x);
            const double u = x - Q;
            return x * x * x / 6.0 - Q * q_ * q_ / 24.0 - u * u * u / 6.0;
        }
        const double t = s - 1.0;
        const double g = F21_ + F1_ * t + 0.5 * Q1_ * t * t;
        return x < 0.0 ? -g : g;
    }

private:
    double quant(double v) const noexcept { return std::round(v * L_) * q_; }

    double L_ = 128.0, q_ = 1.0 / 128.0, Q1_ = 1.0, F1_ = 0.5, F21_ = 1.0 / 6.0;
};

} // namespace km::dsp::shape
