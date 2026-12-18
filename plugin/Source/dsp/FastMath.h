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
//         everywhere; tanh(0) == 0; tanh(NaN) is NaN. Not monotone: steps down by 1.49e-5 at
//         |x| = 4, so not a waveshaper as it stands (see tanh below).
//   exp2  max relative error < 1e-6 on [-126, 127] (gate on [-30, 30] and on the whole range).
//         Domain edges: x < -126 (and -inf) gives 0; x > 127 (and +inf) clamps to 2^127, finite;
//         exp2(NaN) is NaN. Non-decreasing over the whole line.
//         FTZ/DAZ: scalar and block give the same bits in either mode (tested). Between the
//         modes only a negative subnormal input differs, because DAZ reads it as 0: plain mode
//         gives 0x1.fffffap-1, FTZ/DAZ gives exactly 1.0, both within the bound (true value 1).
//         Outputs are never subnormal (2^-126 or 0 at the bottom), so FTZ changes nothing else.
//   log2  max abs error < 1e-5 for every positive finite float, subnormals included (gate on
//         [1e-6, 1e6], on 2^-149 to 2^128 and on a stride through every binade); exact on
//         powers of two. log2 of 0, of a negative number and of NaN is
//         -126 (finite: callers use it for levels, never for signs); log2(+inf) is 128.
//         Integer classification: FTZ and DAZ modes do not change any result.
//   Block forms exp2(in, out, n) and log2(in, out, n): bit for bit the scalar results (tested),
//         vectorised with xsimd; use them in loops.
// With the reference path the edges follow std::: log2(0) = -inf, log2(-1) = NaN, exp2 overflows
// to +inf. Callers must not rely on either edge behaviour.

#include <xsimd/xsimd.hpp>

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

// No floating-point contraction in the fast functions: arm64 clang would fuse a * b + c into one
// FMA (-ffp-contract=on), giving different bits from x86-64 and from the xsimd block forms, whose
// multiply and add stay separate. With it off the results are the same bits on every target.
// MSVC does not contract without /fp:contract. For GCC and clang the build sets -ffp-contract=off
// on every target (cmake/CompilerOptions.cmake, D-152), and configure fails when the global flags
// carry -ffp-contract=fast, -ffast-math, -Ofast or another unsafe-math flag. The clang pragma below
// stays as defence in depth for a unit compiled outside that build (GCC has no equivalent pragma
// and relies on the flag; its C++ default is -ffp-contract=fast). -ffast-math implies
// -ffp-contract=fast, which overrides the pragma and changes the bits (PR #3 review round 7), so a
// unit that sees it stops here too; a bare -ffp-contract=fast has no macro and is caught only by
// the configure check.
#if defined(__FAST_MATH__)
#error "FastMath.h: -ffast-math breaks the bit-exact fast functions (it implies -ffp-contract=fast). The KicksMachine build sets -fno-fast-math and -ffp-contract=off and rejects these flags at configure (D-152); remove -ffast-math or -Ofast from the flags of this unit."
#endif
#if defined(__clang__)
#define KM_FASTMATH_NO_CONTRACT _Pragma("clang fp contract(off)")
#else
#define KM_FASTMATH_NO_CONTRACT
#endif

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
inline void exp2(const float* in, float* out, std::size_t n) noexcept {
    for (std::size_t i = 0; i < n; ++i) out[i] = std::exp2(in[i]);
}
inline void log2(const float* in, float* out, std::size_t n) noexcept {
    for (std::size_t i = 0; i < n; ++i) out[i] = std::log2(in[i]);
}

/// Semitones to frequency ratio.
inline float semitonesToRatio(float semis) noexcept { return exp2(semis * (1.0f / 12.0f)); }

} // namespace reference

#else

inline namespace fast {

inline constexpr bool kReferencePath = false;

inline float exp2(float x) noexcept;

/// tanh: Pade [7/6] rational on |x| <= 4 (abs error 1.5e-5), 1 - 2/(e^{2x}+1) beyond.
/// Max abs error < 1e-4 on [-5, 5] and bounded to [-1, 1] everywhere. NaN propagates.
/// Not monotone: at |x| = 4 the Pade branch ends 1.49e-5 above the exponential branch, so the
/// output steps down there. Do not use it as a waveshaper (the step is a discontinuity that
/// aliases, and ADAA needs a continuous curve) without removing the step first; the shapers in
/// Shapers.h use std::tanh.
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
/// In loops use the block form below: with MSVC this scalar form stays scalar and std::exp2 wins.
inline float exp2(float x) noexcept {
    KM_FASTMATH_NO_CONTRACT
    if (x != x) return x; // NaN
    if (x < -126.0f) return 0.0f;
    if (x > 127.0f) x = 127.0f;
    // floor(x) without a libm call on the SSE2 baseline (no roundss): truncate, then step down for
    // negative non-integers. The same value as std::floor on [-126, 127].
    const auto ti = static_cast<std::int32_t>(x);
    const float fi = static_cast<float>(ti) > x ? static_cast<float>(ti - 1) : static_cast<float>(ti);
    const float f = x - fi;
    // Weighted least-squares polynomial for 2^f on [0, 1) with p(0) = 1, rel error < 2e-7 (double).
    const float p = 1.0f + f * (0.693151589f + f * (0.240164372f + f * (0.0557937297f + f * (0.0090311809f + f * 0.00185874787f))));
    const auto bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(fi) + 127) << 23;
    return p * std::bit_cast<float>(bits);
}

/// log2(x) for x > 0: exponent bits plus an atanh series on the mantissa in [1, 2). Absolute
/// error < 1e-5 for every positive finite float; 0, negatives and NaN give -126.
/// Classification and subnormal renormalisation use integer operations only, so no floating-point
/// operation sees a subnormal operand: the result does not depend on flush-to-zero or
/// denormals-are-zero modes (under DAZ, which BRIEF 6.3 asks of the audio thread, a float scale
/// by 2^23 would read a subnormal as 0).
/// A subnormal x is bits * 2^-149, so it is read through float(bits), exact as bits < 2^23.
/// In loops use the block form below (see exp2).
inline float log2(float x) noexcept {
    KM_FASTMATH_NO_CONTRACT
    auto bits = std::bit_cast<std::uint32_t>(x);
    const auto si = static_cast<std::int32_t>(bits);
    if (!(si > 0 && si <= 0x7F800000)) return -126.0f; // +0, sign bit set (incl. -0), NaN
    float bias = 127.0f;
    if (bits < 0x00800000u) { // subnormal: x = bits * 2^-149, renormalise exactly
        bits = std::bit_cast<std::uint32_t>(static_cast<float>(si)); // exact: si < 2^23
        bias = 276.0f; // 127 + 149
    }
    const float e = static_cast<float>((bits >> 23) & 0xFFu) - bias;
    const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u); // [1, 2)
    // log2(m) via atanh series in t = (m-1)/(m+1): log2(m) = 2/ln2 (t + t^3/3 + t^5/5 + t^7/7 + t^9/9)
    const float t = (m - 1.0f) / (m + 1.0f);
    const float t2 = t * t;
    const float s = t * (1.0f + t2 * (1.0f / 3.0f + t2 * (1.0f / 5.0f + t2 * (1.0f / 7.0f + t2 * (1.0f / 9.0f)))));
    return e + 2.8853900817779268f * s;
}

// Block forms: out[i] = exp2(in[i]) or log2(in[i]) for i < n, bit for bit equal to the scalar
// functions above, xsimd::batch<float>::size lanes at a time (SSE2 on the x86-64 baseline, NEON
// on arm64), the tail through the scalar form. in may equal out. Every lane runs the scalar
// recipe with the same operations in the same order (floor by truncation plus a correction,
// which equals std::floor exactly), so the results do not depend on the lane count. Why: MSVC
// does not vectorise the scalar loops (bit casts and branches) but does vectorise std::exp2 and
// std::log2, so per sample the fast functions lost to std:: there (PR #3 evaluator, P1-DSP-003).
namespace detail {
/// Correctly rounded a / b, as the scalar `/`. xsimd's NEON float division (also taken on arm64)
/// is a reciprocal estimate with two Newton steps, not correctly rounded: the arm64 block log2
/// read 1 ulp off the scalar form in about 0.5% of inputs (PR #3 macOS CI). vdivq_f32 is IEEE.
inline xsimd::batch<float> divide(const xsimd::batch<float>& a, const xsimd::batch<float>& b) noexcept {
#if XSIMD_WITH_NEON64
    return xsimd::batch<float>(vdivq_f32(a, b));
#else
    static_assert(!XSIMD_WITH_NEON, "32-bit NEON has no IEEE vector division: add a path before using it");
    return a / b; // x86: divps, IEEE
#endif
}
} // namespace detail

inline void exp2(const float* in, float* out, std::size_t n) noexcept {
    KM_FASTMATH_NO_CONTRACT
    using B = xsimd::batch<float>;
    using I = xsimd::batch<std::int32_t>;
    constexpr std::size_t kLanes = B::size;
    std::size_t i = 0;
    for (; i + kLanes <= n; i += kLanes) {
        const B x0 = B::load_unaligned(in + i);
        const B x = xsimd::min(x0, B(127.0f)); // NaN lanes are restored below
        I k = xsimd::to_int(x);                // truncation toward zero
        const B kt = xsimd::to_float(k);
        k = xsimd::select(xsimd::batch_bool_cast<std::int32_t>(kt > x), k - I(1), k); // floor
        const B fi = xsimd::to_float(k);
        const B f = x - fi;
        const B p = B(1.0f) +
                    f * (B(0.693151589f) +
                         f * (B(0.240164372f) +
                              f * (B(0.0557937297f) + f * (B(0.0090311809f) + f * B(0.00185874787f)))));
        const B scale = xsimd::bitwise_cast<float>((k + I(127)) << 23);
        B y = p * scale;
        y = xsimd::select(x0 < B(-126.0f), B(0.0f), y);
        y = xsimd::select(x0 != x0, x0, y);
        y.store_unaligned(out + i);
    }
    for (; i < n; ++i) out[i] = exp2(in[i]);
}

inline void log2(const float* in, float* out, std::size_t n) noexcept {
    KM_FASTMATH_NO_CONTRACT
    using B = xsimd::batch<float>;
    using I = xsimd::batch<std::int32_t>;
    constexpr std::size_t kLanes = B::size;
    std::size_t i = 0;
    for (; i + kLanes <= n; i += kLanes) {
        const I raw = xsimd::bitwise_cast<std::int32_t>(B::load_unaligned(in + i));
        const auto valid = (raw > I(0)) && (raw <= I(0x7F800000));
        const I renorm = xsimd::bitwise_cast<std::int32_t>(xsimd::to_float(raw)); // used on subnormals
        const auto sub = raw < I(0x00800000);
        const I bits = xsimd::select(sub, renorm, raw);
        const B bias = xsimd::select(xsimd::batch_bool_cast<float>(sub), B(276.0f), B(127.0f));
        const B e = xsimd::to_float((bits >> 23) & I(0xFF)) - bias;
        const B m = xsimd::bitwise_cast<float>((bits & I(0x007FFFFF)) | I(0x3F800000));
        const B t = detail::divide(m - B(1.0f), m + B(1.0f));
        const B t2 = t * t;
        const B s = t * (B(1.0f) +
                         t2 * (B(1.0f / 3.0f) + t2 * (B(1.0f / 5.0f) + t2 * (B(1.0f / 7.0f) + t2 * B(1.0f / 9.0f)))));
        const B y = e + B(2.8853900817779268f) * s;
        xsimd::select(xsimd::batch_bool_cast<float>(valid), y, B(-126.0f)).store_unaligned(out + i);
    }
    for (; i < n; ++i) out[i] = log2(in[i]);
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
#undef KM_FASTMATH_NO_CONTRACT
