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
// own drive rule before it is added (the drawn curve has one: argument and reachable slope, D-123).
// Shapers are small value types: parameterless ones use static members, parameterised ones
// (Waveshapers.h, DrawnCurve.h) const members; Adaa1/Adaa2 hold an instance and call through it.
// For a parameterised shaper kSmallSignalGain is the steepest slope over its parameter range, and
// an optional member smallSignalGain() gives the slope for the current parameters (D-122); its
// peak(a) is exact for the current parameters. Likewise kLiveHqSwitchLevel is the lowest switch
// level over the parameter range and an optional member liveHqSwitchLevel() gives the current one.
// Optional `static constexpr bool kAsymmetric = true` marks shapers that are not odd, so
// ShaperStage runs a DC blocker right after them (BRIEF 6.3).

#include "dsp/Realtime.h"
#include "dsp/TanhTables.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace km::dsp {

/// D-018: +3 dB, 10^(3/20). The default 8x switch level of a shape (D-089).
inline constexpr double kLiveHqGainThreshold = 1.4125375446227544;

namespace shape {

struct HardClip {
    static constexpr double kSmallSignalGain = 1.0;
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = 1.0; // any clipping runs at 8x (D-089 round 5)
    static constexpr double kLinearUpTo = 1.0;         // f(x) = x for |x| <= 1 (D-124)
    static constexpr bool kHasCorner = true;           // the slope steps from 1 to 0 at |x| = 1 (D-213)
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
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
    static constexpr double kLiveHqSwitchLevel = kLiveHqGainThreshold;
    /// ADAA2 uses the near-region fallback (D-120): |f''| <= 0.7698, so f at the centroid is within
    /// 2.2e-8 of the exact ADAA2 output wherever it applies.
    static constexpr bool kAdaa2NearFallback = true;
    /// The reference renderer keeps FIR 8x above drive 16 (D-121, measured kick-band margin).
    static constexpr bool kReferenceFir8xAtHighDrive = true;
    static double f(double x) noexcept { return std::tanh(x); }
    static double peak(double a) noexcept { return std::tanh(std::abs(a)); }
    /// Evaluation paths by |x| (D-019; the reference renderer calls F2 once per oversampled sample,
    /// so this is the hot loop of a 16x ADAA2 render):
    /// |x| > 20: log1p(exp(-2|x|)) < 4.3e-18 is below half an ulp of the other terms of F and F2,
    ///   so they skip exp and log1p entirely.
    /// 4 <= |x| <= 20: u = exp(-2|x|) <= 3.4e-4, and log1p(u) and Li2(-u) are summed as their power
    ///   series in u to u^5 (truncation below 1e-21 absolute against values above 3).
    /// 0.125 <= |x| < 4: Taylor tables of F2 on 62 intervals of width 1/16, degree 12, generated with
    ///   mpmath (tools/dsp_design/design_tanh_tables.py, TanhTables.h); F is the derivative of the
    ///   same polynomial. Truncation is below 2^-58 relative; measured error is near 1 ulp against
    ///   mpmath values rounded once to double (tests/fixtures/TanhReference.h, D-049). No exp, no
    ///   log1p: 4 to 5 times cheaper than the closed form below 2
    ///   (exp + log1p + a Bernoulli series, which also cancelled to about 1300 ulp of F2 there) and
    ///   about 2 times cheaper than exp + two 10-term series from 2 to 4.
    /// |x| < 0.125: Taylor series of F and F2 around 0.
    /// All results agree with extended-precision references to a few ulp (tested), and every join
    /// is continuous to a few ulp.
    static constexpr double kSaturatedAbs = 20.0;
    static constexpr double kPowerSeriesAbs = tanh_tables::kHi;

    /// log1p(u) for 0 <= u <= 3.4e-4, to u^5.
    static double log1pSmall(double u) noexcept {
        return u * (1.0 - u * (1.0 / 2.0 - u * (1.0 / 3.0 - u * (1.0 / 4.0 - u * (1.0 / 5.0)))));
    }
    /// Li2(-u) = sum (-u)^k / k^2 for 0 <= u <= 3.4e-4, to u^5.
    static double li2NegSmall(double u) noexcept {
        return -u * (1.0 - u * (1.0 / 4.0 - u * (1.0 / 9.0 - u * (1.0 / 16.0 - u * (1.0 / 25.0)))));
    }

    static int tableIndex(double a) noexcept {
        const int k = static_cast<int>((a - tanh_tables::kLo) * tanh_tables::kInvWidth);
        return k < 0 ? 0 : (k >= tanh_tables::kIntervals ? tanh_tables::kIntervals - 1 : k);
    }
    static double tableF2(double a) noexcept {
        const int k = tableIndex(a);
        const double t = a - tanh_tables::kCentre[static_cast<std::size_t>(k)];
        const auto& b = tanh_tables::kF2[static_cast<std::size_t>(k)];
        double p = b[tanh_tables::kDegree];
        for (int j = tanh_tables::kDegree - 1; j >= 0; --j) p = p * t + b[static_cast<std::size_t>(j)];
        return p;
    }
    static double tableF(double a) noexcept {
        const int k = tableIndex(a);
        const double t = a - tanh_tables::kCentre[static_cast<std::size_t>(k)];
        const auto& b = tanh_tables::kF[static_cast<std::size_t>(k)];
        double p = b[tanh_tables::kDegree - 1];
        for (int j = tanh_tables::kDegree - 2; j >= 0; --j) p = p * t + b[static_cast<std::size_t>(j)];
        return p;
    }

    /// log(cosh(x)), stable for large |x|.
    static double F(double x) noexcept {
        const double a = std::abs(x);
        if (a > kSaturatedAbs) return a - std::numbers::ln2;
        if (a >= kPowerSeriesAbs) return a + log1pSmall(std::exp(-2.0 * a)) - std::numbers::ln2;
        if (a >= tanh_tables::kLo) return tableF(a); // kHi == kPowerSeriesAbs
        // |x| < 0.125: Taylor series of log cosh to x^16 (next term below 0.2 ulp relative). The
        // closed form a + log1p(exp(-2a)) - ln 2 cancels to about 70 ulp here.
        const double a2 = a * a;
        return a2 * (0.5 + a2 * (-1.0 / 12.0 + a2 * (1.0 / 45.0 + a2 * (-17.0 / 2520.0 + a2 * (31.0 / 14175.0 +
               a2 * (-691.0 / 935550.0 + a2 * (21844.0 / 85135050.0 + a2 * (-9.098964919070739e-05))))))));
    }

    /// Below this |x| F2 uses its Taylor series; the closed form cancels catastrophically near 0.
    static constexpr double kF2SeriesLimit = 0.125;

    /// Second antiderivative: the integral of log(cosh(t)) from 0 to x (odd). DECISIONS D-016.
    /// |x| >= 4: closed form x^2/2 - |x| ln 2 + Li2(-exp(-2|x|))/2 + pi^2/24 (from
    ///   log cosh t = t - ln 2 + log1p(exp(-2t)) and d/dt Li2(-exp(-2t)) = 2 log1p(exp(-2t))).
    /// 0.125 <= |x| < 4: the Taylor tables (their b_0 is this closed form at 60 digits).
    /// |x| < 0.125: Taylor series x^3/6 - x^5/60 + ... to x^15 (truncation below 1e-17 relative).
    /// Error: near 1 ulp relative everywhere. Checked against mpmath values rounded once to double
    ///   below 4 (test_waveshapers, tests/fixtures/TanhReference.h, D-049), against the closed form
    ///   in long double from 2 on (test_waveshapers, heavy drive) and against Simpson quadrature of F
    ///   to 1e-12 (test_adaa2, a consistency check, not the ulp bound).
    static double F2(double x) noexcept {
        const double a = std::abs(x);
        double g;
        if (a > kSaturatedAbs) {
            g = (std::numbers::pi * std::numbers::pi / 24.0 - a * std::numbers::ln2) + 0.5 * a * a; // Li2 term < 2.2e-18
        } else if (a >= kPowerSeriesAbs) {
            const double li2 = li2NegSmall(std::exp(-2.0 * a));
            g = (std::numbers::pi * std::numbers::pi / 24.0 - a * std::numbers::ln2) + 0.5 * a * a + 0.5 * li2;
        } else if (a >= kF2SeriesLimit) {
            g = tableF2(a);
        } else {
            const double a2 = a * a;
            g = a * a2 *
                (1.0 / 6.0 +
                 a2 * (-1.0 / 60.0 +
                       a2 * (1.0 / 315.0 +
                             a2 * (-17.0 / 22680.0 +
                                   a2 * (31.0 / 155925.0 + a2 * (-691.0 / 12162150.0 + a2 * (21844.0 / 1277025750.0)))))));
        }
        return x < 0.0 ? -g : g;
    }
};

/// Cubic soft clip: 1.5x - 0.5x^3 on [-1, 1], saturates at +-1.
struct Cubic {
    static constexpr double kSmallSignalGain = 1.5; // +3.5 dB
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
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
    static constexpr bool kBoundedDrive = true; // folds grow without bound with drive (D-019)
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
    static constexpr bool kMonotoneSaturator = true; // D-211: may share a group with one other saturator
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

/// Drive mapping for folding shapers (DECISIONS D-019). A folder's bandwidth grows without bound
/// with drive (every extra unit of drive adds folds), so no oversampling factor keeps it alias-free
/// up to +48 dB. Shapers that declare `static constexpr bool kBoundedDrive = true` get their drive
/// mapped in dB: identity up to +12 dB (the literal aliasing gate is unchanged), then compressed
/// smoothly (C1 at +12 dB) towards +24 dB: dB_eff = 12 + 12 tanh((dB - 12) / 12). +24 dB in gives
/// +21.1 dB, +48 dB gives +23.9 dB, so the fold count stays bounded (under 8 folds per half cycle
/// of a full-scale input).
inline constexpr double kFoldDriveKneeDb = 12.0;
inline constexpr double kFoldDriveSpanDb = 12.0;

/// Maps |drive| and keeps the sign (odd), as qualitySettings reads |maxDrive|: a phase-inverting
/// drive of -251 folds like +251.
inline double boundedFoldDrive(double drive) noexcept {
    constexpr double knee = 3.9810717055349722; // 10^(12/20)
    const double mag = std::abs(drive);
    if (!(mag > knee)) return drive; // identity up to +12 dB (and for NaN)
    const double db = 20.0 * std::log10(mag);
    const double eff = kFoldDriveKneeDb + kFoldDriveSpanDb * std::tanh((db - kFoldDriveKneeDb) / kFoldDriveSpanDb);
    const double out = std::pow(10.0, eff / 20.0);
    return drive < 0.0 ? -out : out;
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

/// Nominal to effective drive for the block processing functions, recomputed only when the
/// nominal drive changes (a compare per block; the mapping itself costs a log10, a tanh and a pow).
template <typename Fn>
class EffectiveDrive {
public:
    float operator()(float nominal) noexcept {
        if constexpr (!shaperHasBoundedDrive<Fn>()) {
            return nominal;
        } else {
            if (!(nominal == nominal_)) {
                nominal_ = nominal;
                effective_ = static_cast<float>(boundedFoldDrive(nominal));
            }
            return effective_;
        }
    }

private:
    float nominal_ = 1.0f;
    float effective_ = 1.0f;
};

/// True when Fn declares itself asymmetric (not odd), i.e. its output needs a DC blocker.
template <typename Fn>
constexpr bool shaperIsAsymmetric() noexcept {
    if constexpr (requires { Fn::kAsymmetric; }) return Fn::kAsymmetric;
    else return false;
}

/// A staircase shaper (`static constexpr bool kStaircase = true`, the bitcrusher's quantiser): its
/// output jumps between levels, so its steepest slope is unbounded and the slope-weighted argument
/// of the layout rule is not defined for it. Two of them outside their linear range in one
/// oversampling group miss the kick-band gate at every measured drive (D-190), and next to
/// another shaper the reading depends on the bit depth, which the rule cannot see (D-211, FIR 8x: 4 bit
/// at 1.5 into a hard clip at 3.25 -71.4 dBFS, 2 bit at 2 -60.5). It is not a monotone saturator
/// (shaperIsMonotoneSaturator()), so NonlinearStage::checkLayout() rejects it in any group with a
/// second shaper outside its linear range.
template <typename Fn>
constexpr bool shaperIsStaircase() noexcept {
    if constexpr (requires { Fn::kStaircase; }) return Fn::kStaircase;
    else return false;
}

/// A monotone saturator (`static constexpr bool kMonotoneSaturator = true`; D-210, D-211): f is
/// non-decreasing and bounded, with a finite steepest slope that the layout rule can read
/// (kSmallSignalGain or the member smallSignalGain() when the origin is the steepest point, else a
/// member maxSlopeWithin(a)). No folds (the sine fold and the wavefolder turn back), no steps (the
/// bitcrusher's slope is unbounded at every step) and no free-form table (a drawn curve can be
/// either). Only two monotone saturators may be outside their exactly linear range in one
/// oversampling group (NonlinearStage::checkLayout()): for them the slope-weighted argument
/// bounds the harmonics, and the committed grid measures every one of them in both orders
/// (test_aliasing_multi_shaper_grid.cpp). A shape without the flag is rejected in such a group,
/// so a new shape is excluded until it is measured and flagged.
template <typename Fn>
constexpr bool shaperIsMonotoneSaturator() noexcept {
    if constexpr (requires { Fn::kMonotoneSaturator; }) return Fn::kMonotoneSaturator;
    else return false;
}

/// True when the shape's curve has a CORNER, a step in its slope, at its current parameters
/// (D-213): the hard clip at |x| = 1, the waveshaper's hard-clip curve, the inflator's input clamp
/// below 100 % effect (the step is 1 - effect). A member hasCorner() (parameterised shapes) or
/// `static constexpr bool kHasCorner = true`; without either, false (a C1 curve).
/// Two corner shapes outside their linear range in one oversampling group are rejected by
/// NonlinearStage::checkLayout(): when the flat top the first one left lands just past the second
/// one's corner (argument 1.005 to 1.1), the pair cuts the same corner twice, and [hard clip at
/// 3.25, hard clip at 1.035] reads -82.0 dBFS in the kick band at FIR 8x, inside the gate but
/// past its 3 dB margin, although both arguments are within the limit. With the inflator at 25 %
/// effect as either stage the worst is -84.4, at 50 % -87.2. One corner shape next to a C1 saturator
/// keeps -90 dBFS or lower (worst -90.6: the inflator at curve -50 % and 100 % effect at its limit into
/// a hard clip 3.5 % past its corner).
template <typename Fn>
constexpr bool shaperHasCorner([[maybe_unused]] const Fn& fn) noexcept {
    if constexpr (requires { fn.hasCorner(); }) return fn.hasCorner();
    else if constexpr (requires { Fn::kHasCorner; }) return Fn::kHasCorner;
    else return false;
}

/// A memoryless shape usable in ShaperStage: f, its antiderivatives F and F2, the slope at the
/// origin kSmallSignalGain, the output peak bound peak(a) and the 8x switch level
/// kLiveHqSwitchLevel (see the header comment). The functions are called through an instance, so
/// static members (parameterless shapes) and const members (parameterised shapes, whose peak() is
/// exact for their current parameters) both qualify.
template <typename Fn>
concept Shape = requires(const Fn& fn, double x) {
    { fn.f(x) } -> std::convertible_to<double>;
    { fn.F(x) } -> std::convertible_to<double>;
    { fn.F2(x) } -> std::convertible_to<double>;
    { fn.peak(x) } -> std::convertible_to<double>;
    { Fn::kSmallSignalGain } -> std::convertible_to<double>;
    { Fn::kLiveHqSwitchLevel } -> std::convertible_to<double>;
};

/// Relative epsilon for the ADAA ill-conditioning fallback.
inline constexpr double kAdaaRelEps = 1.0e-5;

/// Width of the ADAA2 near region (DECISIONS D-120), relative to max(1, |x[n]|, |x[n-1]|, |x[n-2]|).
inline constexpr double kAdaa2NearRel = 1.0e-3;

/// Whether ADAA2 runs the near-region fallback for this shaper (D-120): a shaper opts in with
/// `static constexpr bool kAdaa2NearFallback = true` or, when it depends on its parameters, with a
/// member `bool adaa2NearFallback() const`. Only curves with a small bounded curvature qualify
/// (the error bound is sup|f''| * max(1, x^2) * kAdaa2NearRel^2 / 36).
template <typename Fn>
constexpr bool adaa2MayUseNear() noexcept {
    if constexpr (requires(const Fn& f) { f.adaa2NearFallback(); }) return true;
    else if constexpr (requires { Fn::kAdaa2NearFallback; }) return Fn::kAdaa2NearFallback;
    else return false;
}
template <typename Fn>
bool adaa2NearFallback(const Fn& fn) noexcept {
    if constexpr (requires(const Fn& f) { f.adaa2NearFallback(); }) return fn.adaa2NearFallback();
    else return adaa2MayUseNear<Fn>();
}

/// Whether the reference renderer may keep FIR 8x above drive 16 for this shaper (DECISIONS D-121):
/// a shaper opts in with `static constexpr bool kReferenceFir8xAtHighDrive = true` or, when it
/// depends on its parameters, with a member `bool referenceFir8xAtHighDrive() const`. Only curves
/// whose kick-band aliasing at FIR 8x is measured below -80 dBFS up to +48 dB qualify (the tanh
/// family, test_aliasing_kick_band.cpp); every other shaper keeps D-019's 16x.
template <typename Fn>
bool referenceFir8xAtHighDrive(const Fn& fn) noexcept {
    if constexpr (requires(const Fn& f) { f.referenceFir8xAtHighDrive(); }) return fn.referenceFir8xAtHighDrive();
    else if constexpr (requires { Fn::kReferenceFir8xAtHighDrive; }) return Fn::kReferenceFir8xAtHighDrive;
    else return false;
}

/// True when a and b are too close for a divided difference (relative epsilon rule).
inline bool adaaIllConditioned(double a, double b) noexcept {
    return !(std::abs(a - b) > kAdaaRelEps * std::max(1.0, std::max(std::abs(a), std::abs(b))));
}

/// What the block kernels do around the shape: nothing, or work at a bias (D-646): the argument is
/// x drive + bias, and the resting value f(bias) comes off the output, so a resting input gives exactly 0.
struct NoBias {
    static double in(double x) noexcept { return x; }
    static double out(double y) noexcept { return y; }
};
struct AtBias {
    double bias, rest;
    double in(double x) const noexcept { return x + bias; }
    double out(double y) const noexcept { return y - rest; }
};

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

    /// Block interface (P1-DSP-001): memoryless apart from one sample of state, so prepare() only
    /// resets. The rate and block size do not change the maths.
    void prepare(double /*sampleRate*/, int /*maxBlock*/) noexcept { reset(); }

    /// `x0`: the constant input the state comes from (the bias of a biased shaper, 0 otherwise).
    void reset(double x0 = 0.0) noexcept {
        x1_ = x0;
        F1_ = fn_.F(x0);
    }

    /// The state is the one reset(x0) leaves.
    [[nodiscard]] bool atRest(double x0 = 0.0) const noexcept { return x1_ == x0 && F1_ == fn_.F(x0); }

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

    /// In-place block processing with pre-gain (drive) and post-gain. `drive` is the NOMINAL drive:
    /// folding shapers (Fn::kBoundedDrive) map it through boundedFoldDrive here (D-019), so every
    /// path that processes blocks (Adaa1, Adaa2, processNaiveWith and ShaperStage, which forwards
    /// the nominal drive) applies the same effective drive. tick() takes the already-driven input
    /// and maps nothing.
    template <typename Around = NoBias>
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f, Around around = {}) noexcept KM_REALTIME {
        const float g = drive_(drive);
        const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(around.out(tick(around.in(static_cast<double>(data[i]) * g))) * outGain);
        }
    }

private:
    Fn fn_{};
    EffectiveDrive<Fn> drive_;
    double x1_ = 0.0;
    double F1_ = 0.0;
};

/// True when a and b are the same double bit for bit (so any pure function of them is too).
inline bool sameBits(double a, double b) noexcept {
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// Second-order ADAA (reference renderer only, BRIEF 6.2). One sample of delay. Precision: the
/// second divided difference of F2 amplifies its rounding error by about 4 / (dx01 * dx02), so at
/// the ill-conditioning threshold (dx ~ 1e-5 relative) the output error is about 1e-6 (-120 dB)
/// for |x| <= 1 and about 4e-6 (-108 dB) above |x| = 1, where F2 grows like x^2 / 2 and the
/// threshold step grows with |x| (measured, PR #7 review round 3); for oversampled audio the steps
/// are far larger and the error is negligible.
///
/// Flat tops (DECISIONS D-022): a saturated group outputs flat tops, so the next group sees long runs
/// of identical or nearly identical oversampled values (a half-band cascade turns a constant into a
/// short cycle of values that differ in the last bits). There every sample takes the doubly
/// ill-conditioned branch, whose output is f(midpoint) alone, but the eager form still computed
/// F2(x) and D(x, x[n-1]) for the next sample (for the tanh family two more exp per sample, wasted
/// while the run lasts). That branch now only marks them pending; the first sample that needs them
/// computes F2(x[n-1]) and D(x[n-1], x[n-2]) with exactly the eager expressions, and f keeps a
/// one-entry memo keyed on the argument's bits (an exactly constant input costs a compare). Every
/// other branch is the eager form unchanged. A pure function of the same bits gives the same bits,
/// so the output is identical to the eager form (tested bit for bit).
///
/// Near region (DECISIONS D-120, shapers that opt in: the tanh family). On flat tops under a noise
/// floor the steps sit at the 1e-5 threshold, the flat and ill-conditioning tests become coin
/// tosses and the mispredictions cost more than the evaluations. For these shapers every sample
/// whose three inputs lie within kAdaa2NearRel = 1e-3 of max(1, |x[n]|, |x[n-1]|, |x[n-2]|) takes one
/// predictable path: f at the triangle's centroid, or, where the flat test holds, the eager
/// innermost fallback (so flat runs keep their bits). The choice between the two is a select, not
/// a branch. ADAA2 is the mean of f over the triangle, so the centroid is within
/// sup|f''| * span^2 / 36 of it: 2.2e-8 for tanh, 1.1e-7 for the diode at asymmetry 1, far below the
/// eager form's own error there (up to 1.1e-5 measured; tests/unit/test_adaa2_near.cpp against
/// mpmath). Every sample outside the near region, and every sample of any other shaper, is the
/// eager form bit for bit. F2 and D stay pending in the near region as in a flat run.
template <typename Fn>
class Adaa2 {
public:
    Adaa2() noexcept { // every cached value is consistent from construction on
        near_ = adaa2NearFallback(fn_);
        reset();
    }

    /// Sets the shaper parameters and recomputes the cached F2(x[n-1]) and D(x[n-1], x[n-2]) with
    /// the new curve (and empties the f memo), so a parameter change never produces a spike or a
    /// stale value. Cheap, no allocation.
    /// Threading: audio thread only, between process() calls; the engine smooths parameter steps.
    void setShaper(const Fn& fn) noexcept {
        fn_ = fn;
        near_ = adaa2NearFallback(fn_);
        materialize();
        forgetMemo();
    }
    const Fn& shaper() const noexcept { return fn_; }

    /// Block interface (P1-DSP-001): prepare() only resets (two samples of state, no buffers).
    void prepare(double /*sampleRate*/, int /*maxBlock*/) noexcept { reset(); }

    /// `x0`: see Adaa1::reset().
    void reset(double x0 = 0.0) noexcept {
        x1_ = x0;
        x2_ = x0;
        F2x1_ = fn_.F2(x0);
        d12_ = fn_.F(x0); // D(x0, x0)
        pending_ = false;
        forgetMemo();
    }

    double tick(double x) noexcept {
        if constexpr (kMayNear) {
            if (near_) {
                if (isNear(x, x1_, x2_)) return nearCommit(x, nearValue(x, x1_, x2_));
                return regularTick(x, fn_.F2(x)); // never flat: the flat test implies the near one
            }
        }
        if (isFlat(x, x1_, x2_)) [[unlikely]] return flatTick(x);
        return regularTick(x, fn_.F2(x));
    }

    /// In-place block processing with pre-gain (drive) and post-gain. `drive` is the NOMINAL drive:
    /// folding shapers (Fn::kBoundedDrive) map it through boundedFoldDrive here (D-019), so every
    /// path that processes blocks (Adaa1, Adaa2, processNaiveWith and ShaperStage, which forwards
    /// the nominal drive) applies the same effective drive. tick() takes the already-driven input
    /// and maps nothing.
    /// Two passes per chunk of kChunk samples, same results as tick() per sample (tested): the first
    /// computes the inputs and F2 of every sample that is not flat (the ill-conditioning tests read
    /// only inputs, so they are known in advance), with no dependency between samples, so the
    /// evaluations overlap in the CPU; the second runs the recursion. With the near region (D-120)
    /// the first pass also computes the output of every near sample, which reads only inputs.
    template <typename Around = NoBias>
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f, Around around = {}) noexcept KM_REALTIME {
        const float g = drive_(drive);
        const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
        if constexpr (kMayNear) {
            if (near_) {
                processNear(data, n, g, outGain, around);
                return;
            }
        }
        double xs[kChunk], F2s[kChunk];
        bool flat[kChunk];
        for (std::size_t i0 = 0; i0 < n; i0 += kChunk) {
            const std::size_t m = std::min(kChunk, n - i0);
            double p1 = x1_, p2 = x2_;
            for (std::size_t j = 0; j < m; ++j) {
                const double x = around.in(static_cast<double>(data[i0 + j]) * g);
                xs[j] = x;
                flat[j] = isFlat(x, p1, p2);
                if (!flat[j]) F2s[j] = fn_.F2(x);
                p2 = p1;
                p1 = x;
            }
            for (std::size_t j = 0; j < m; ++j) {
                const double y = flat[j] ? flatTick(xs[j]) : regularTick(xs[j], F2s[j]);
                data[i0 + j] = static_cast<float>(around.out(y) * outGain);
            }
        }
    }

private:
    static constexpr std::size_t kChunk = 64;
    static constexpr bool kMayNear = adaa2MayUseNear<Fn>();

    /// x[n] close to x[n-2] and their midpoint close to x[n-1]: the output is f at the midpoint.
    static bool isFlat(double x, double x1, double x2) noexcept {
        return adaaIllConditioned(x, x2) && adaaIllConditioned(0.5 * (x + x2), x1);
    }
    /// All three inputs within kAdaa2NearRel of the largest magnitude (at least 1); NaN counts as near.
    static bool isNear(double x, double x1, double x2) noexcept {
        const double lo = std::min(x, std::min(x1, x2));
        const double hi = std::max(x, std::max(x1, x2));
        const double s = std::max(std::max(1.0, std::abs(x)), std::max(std::abs(x1), std::abs(x2)));
        return !(hi - lo > kAdaa2NearRel * s);
    }
    /// Output of a near sample (D-120), from the inputs only: f at the centroid, or the eager flat
    /// fallback f((xb + x[n-1]) / 2) when the flat test holds, picked by a select.
    double nearValue(double x, double x1, double x2) const noexcept {
        const double xb = 0.5 * (x + x2);
        const double cFlat = 0.5 * (xb + x1);
        const double cMean = x1 + ((x - x1) + (x2 - x1)) / 3.0;
        // Both tests evaluated (no short circuit), so the choice compiles to a select.
        const int flat = static_cast<int>(adaaIllConditioned(x, x2)) & static_cast<int>(adaaIllConditioned(xb, x1));
        return fn_.f(flat != 0 ? cFlat : cMean);
    }
    /// Advances the state past a near sample: F2(x) and D(x, x[n-1]) stay pending.
    double nearCommit(double x, double y) noexcept {
        x2_ = x1_;
        x1_ = x;
        pending_ = true;
        return y;
    }
    /// process() with the near region on: pass 1 classifies every sample and evaluates either its
    /// near output or its F2 (both read only inputs, no dependency between samples); pass 2 runs the
    /// recursion for the others. In the near region the choice is predictable over long stretches.
    template <typename Around>
    void processNear(float* data, std::size_t n, float g, float outGain, Around around) noexcept KM_REALTIME {
        double xs[kChunk], vs[kChunk];
        bool nr[kChunk];
        for (std::size_t i0 = 0; i0 < n; i0 += kChunk) {
            const std::size_t m = std::min(kChunk, n - i0);
            double p1 = x1_, p2 = x2_;
            for (std::size_t j = 0; j < m; ++j) {
                const double x = around.in(static_cast<double>(data[i0 + j]) * g);
                xs[j] = x;
                nr[j] = isNear(x, p1, p2);
                vs[j] = nr[j] ? nearValue(x, p1, p2) : fn_.F2(x);
                p2 = p1;
                p1 = x;
            }
            for (std::size_t j = 0; j < m; ++j) {
                const double y = nr[j] ? nearCommit(xs[j], vs[j]) : regularTick(xs[j], vs[j]);
                data[i0 + j] = static_cast<float>(around.out(y) * outGain);
            }
        }
    }
    /// Every sample that is not flat: the eager form, given F2(x).
    double regularTick(double x, double F2x) noexcept {
        if (pending_) [[unlikely]] materialize();
        const double d01 = adaaIllConditioned(x, x1_) ? fn_.F(0.5 * (x + x1_)) : (F2x - F2x1_) / (x - x1_);
        double y;
        if (!adaaIllConditioned(x, x2_)) [[likely]] {
            y = 2.0 * (d01 - d12_) / (x - x2_);
        } else {
            const double xb = 0.5 * (x + x2_);
            const double d = xb - x1_;
            y = 2.0 / d * (fn_.F(xb) + (F2x1_ - fn_.F2(xb)) / d);
        }
        x2_ = x1_;
        x1_ = x;
        F2x1_ = F2x;
        d12_ = d01;
        return y;
    }
    /// Doubly ill-conditioned sample: f at the midpoint; F2(x) and D(x, x[n-1]) stay pending.
    KM_NOINLINE double flatTick(double x) noexcept KM_REALTIME {
        const double xb = 0.5 * (x + x2_);
        const double y = fat(0.5 * (xb + x1_));
        x2_ = x1_;
        x1_ = x;
        pending_ = true;
        return y;
    }
    /// F2(x[n-1]) and D(x[n-1], x[n-2]) from x[n-1] and x[n-2], exactly as the eager form computes them.
    KM_NOINLINE void materialize() noexcept KM_REALTIME {
        F2x1_ = fn_.F2(x1_);
        d12_ = adaaIllConditioned(x1_, x2_) ? fn_.F(0.5 * (x1_ + x2_)) : (F2x1_ - fn_.F2(x2_)) / (x1_ - x2_);
        pending_ = false;
    }
    /// Empty memo: a quiet NaN as key and value, which is also what f gives for that NaN.
    void forgetMemo() noexcept { fArg_ = fVal_ = std::numeric_limits<double>::quiet_NaN(); }
    /// f(v) with a one-entry memo.
    double fat(double v) noexcept {
        if (!sameBits(v, fArg_)) {
            fArg_ = v;
            fVal_ = fn_.f(v);
        }
        return fVal_;
    }

    Fn fn_{};
    EffectiveDrive<Fn> drive_;
    double x1_ = 0.0;
    double x2_ = 0.0;
    double F2x1_ = 0.0; ///< F2(x1_) unless pending_
    double d12_ = 0.0;  ///< D(x1_, x2_) unless pending_
    bool pending_ = false;
    bool near_ = false; ///< near-region fallback on (D-120), from the shaper
    double fArg_ = 0.0, fVal_ = 0.0; ///< fVal_ == f(fArg_)
};

/// Naive (non anti-aliased) shaper, used as a reference in tests and inside oversampled feedback paths.
/// `drive` is the nominal drive, mapped like Adaa1::process (D-019; stateless, so a folding shaper
/// above +12 dB pays the mapping once per call).
template <typename Fn, typename Around = NoBias>
inline void processNaiveWith(const Fn& fn, float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f,
                             Around around = {}) noexcept KM_REALTIME {
    const auto g = static_cast<float>(effectiveDrive<Fn>(drive));
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = static_cast<float>(around.out(fn.f(around.in(static_cast<double>(data[i]) * g))) * outGain);
    }
}

/// Naive shaper for parameterless shapers (default-constructed Fn).
template <typename Fn>
inline void processNaive(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
    processNaiveWith(Fn{}, data, n, drive, outGain);
}

} // namespace km::dsp
