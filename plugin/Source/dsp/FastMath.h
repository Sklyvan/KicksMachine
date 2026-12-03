#pragma once
// Fast approximations with a selectable std:: reference path (BRIEF 6.3, P1-DSP-003, D-026).
//
// Paths: by default tanh, exp2 and log2 are the fast approximations below. With the compile
// definition KM_FASTMATH_REFERENCE=1 (CMake option KM_FASTMATH_REFERENCE, default OFF) they
// forward to the float std:: functions, bit for bit; that path is for tests and comparisons,
// shipping builds use the fast path (configuring it with KM_BUILD_PLUGIN=ON fails,
// cmake/FastMathGuard.cmake). Each path lives in its own inline namespace (fast or reference), so
// the fastmath symbols themselves (tanh, exp2, log2, semitonesToRatio, kReferencePath) never get
// two definitions across translation units built with and without the flag. The guarantee covers
// fastmath symbols only: any other inline function or template that calls them keeps one name
// for both meanings, so units that mix the flag must not share such callers (one-definition
// rule). kReferencePath reports which path a unit sees.
//
// Tested bounds of the fast path (tests/unit/test_fastmath.cpp; never loosen them, BRIEF 0.8):
//   tanh  max abs error < 1e-4 on [-5, 5] (Pade [7/6] alone: 1.5e-5 on [-4, 4]); |tanh| <= 1
//         everywhere; tanh(0) == 0; tanh(NaN) is NaN.
//   exp2  max relative error < 1e-6 on [-126, 127] (gate on [-30, 30] and on the whole range).
//         Domain edges: x < -126 (and -inf) gives 0; x > 127 (and +inf) clamps to 2^127, finite;
//         exp2(NaN) is NaN. Non-decreasing over the whole line.
//   log2  max abs error < 1e-5 for every positive finite float, subnormals included (gate on
//         [1e-6, 1e6] and on 2^-149 to 2^128). log2 of 0, of a negative number and of NaN is
//         -126 (finite: callers use it for levels, never for signs); log2(+inf) is 128.
//         Under DAZ a subnormal input reads as 0 and gives -126.
// With the reference path the edges follow std::: log2(0) = -inf, log2(-1) = NaN, exp2 overflows
// to +inf. Callers must not rely on either edge behaviour.

#include <bit>
#include <cmath>
#include <cstdint>

#if defined(KM_FASTMATH_REFERENCE) && KM_FASTMATH_REFERENCE
#define KM_FASTMATH_USE_REFERENCE 1
#else
#define KM_FASTMATH_USE_REFERENCE 0
#endif

namespace km::dsp::fastmath {

#if KM_FASTMATH_USE_REFERENCE

inline namespace reference {

inline constexpr bool kReferencePath = true;

inline float tanh(float x) noexcept { return std::tanh(x); }
inline float exp2(float x) noexcept { return std::exp2(x); }
inline float log2(float x) noexcept { return std::log2(x); }

/// Semitones to frequency ratio.
inline float semitonesToRatio(float semis) noexcept { return exp2(semis * (1.0f / 12.0f)); }

} // namespace reference

#else

inline namespace fast {

inline constexpr bool kReferencePath = false;

inline float exp2(float x) noexcept;

/// tanh: Pade [7/6] rational on |x| <= 4 (abs error 1.5e-5), 1 - 2/(e^{2x}+1) beyond.
/// Max abs error < 1e-4 on [-5, 5] and bounded to [-1, 1] everywhere. NaN propagates.
inline float tanh(float x) noexcept {
    constexpr float kPadeRange = 4.0f;
    if (x > kPadeRange || x < -kPadeRange) {
        const float ax = x < 0.0f ? -x : x;
        const float e = exp2(2.0f * 1.4426950408889634f * (ax > 40.0f ? 40.0f : ax));
        const float t = 1.0f - 2.0f / (e + 1.0f);
        return x < 0.0f ? -t : t;
    }
    const float x2 = x * x;
    // Pade [7/6] of tanh: x (135135 + 17325 x^2 + 378 x^4 + x^6) / (135135 + 62370 x^2 + 3150 x^4 + 28 x^6)
    const float num = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float den = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return num / den;
}

/// 2^x: integer part via exponent bits, fraction via a degree-5 polynomial. Relative error
/// < 1e-6 on [-126, 127]; below -126 the result is 0, above 127 it clamps to 2^127; NaN is
/// returned unchanged (guarded: converting NaN to an integer is undefined behaviour).
inline float exp2(float x) noexcept {
    if (x != x) return x; // NaN
    if (x < -126.0f) return 0.0f;
    if (x > 127.0f) x = 127.0f;
    const float fi = std::floor(x);
    const float f = x - fi;
    // Weighted least-squares polynomial for 2^f on [0, 1) with p(0) = 1, rel error < 2e-7 (double).
    const float p = 1.0f + f * (0.693151589f + f * (0.240164372f + f * (0.0557937297f + f * (0.0090311809f + f * 0.00185874787f))));
    const auto bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(fi) + 127) << 23;
    return p * std::bit_cast<float>(bits);
}

/// log2(x) for x > 0: exponent bits plus an atanh series on the mantissa in [1, 2). Subnormal
/// inputs are scaled by 2^23 first, so their exponent and mantissa are read correctly. Absolute
/// error < 1e-5 for every positive finite float; 0, negatives and NaN give -126.
inline float log2(float x) noexcept {
    if (!(x > 0.0f)) return -126.0f;
    auto bits = std::bit_cast<std::uint32_t>(x);
    float bias = 127.0f;
    if ((bits & 0x7F800000u) == 0u) { // subnormal: renormalise (exact, a power-of-two scale)
        bits = std::bit_cast<std::uint32_t>(x * 8388608.0f); // 2^23
        bias = 150.0f;                                        // 127 + 23
    }
    const float e = static_cast<float>((bits >> 23) & 0xFFu) - bias;
    const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u); // [1, 2)
    // log2(m) via atanh series in t = (m-1)/(m+1): log2(m) = 2/ln2 (t + t^3/3 + t^5/5 + t^7/7 + t^9/9)
    const float t = (m - 1.0f) / (m + 1.0f);
    const float t2 = t * t;
    const float s = t * (1.0f + t2 * (1.0f / 3.0f + t2 * (1.0f / 5.0f + t2 * (1.0f / 7.0f + t2 * (1.0f / 9.0f)))));
    return e + 2.8853900817779268f * s;
}

/// Semitones to frequency ratio.
inline float semitonesToRatio(float semis) noexcept { return exp2(semis * (1.0f / 12.0f)); }

} // namespace fast

#endif

/// MIDI note number (A4 = 69 = 440 Hz) to Hz. Uses the std path on both paths: called per note or
/// segment, not per sample.
inline double midiToHz(double note) noexcept { return 440.0 * std::exp2((note - 69.0) / 12.0); }

} // namespace km::dsp::fastmath

#undef KM_FASTMATH_USE_REFERENCE
