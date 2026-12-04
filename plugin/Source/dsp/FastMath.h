#pragma once
// Fast approximations with a selectable std:: reference path (BRIEF 6.3).
// Error bounds are unit-tested in tests/unit/test_fastmath.cpp.

#include <bit>
#include <cmath>
#include <cstdint>

namespace km::dsp::fastmath {

inline float exp2(float x) noexcept;

/// tanh: Pade [7/6] rational on |x| <= 4 (abs error 1.5e-5), 1 - 2/(e^{2x}+1) beyond.
/// Max abs error < 1e-4 on [-5, 5] and bounded to [-1, 1] everywhere.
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

/// 2^x for x in roughly [-126, 127]: integer part via exponent bits, fraction via degree-5 polynomial.
inline float exp2(float x) noexcept {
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

/// log2(x) for x > 0: exponent bits plus polynomial on the mantissa in [1, 2).
inline float log2(float x) noexcept {
    if (!(x > 0.0f)) return -126.0f;
    const auto bits = std::bit_cast<std::uint32_t>(x);
    const auto e = static_cast<float>(static_cast<std::int32_t>((bits >> 23) & 0xFFu) - 127);
    const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u); // [1, 2)
    // log2(m) via atanh series in t = (m-1)/(m+1): log2(m) = 2/ln2 (t + t^3/3 + t^5/5 + t^7/7 + t^9/9)
    const float t = (m - 1.0f) / (m + 1.0f);
    const float t2 = t * t;
    const float s = t * (1.0f + t2 * (1.0f / 3.0f + t2 * (1.0f / 5.0f + t2 * (1.0f / 7.0f + t2 * (1.0f / 9.0f)))));
    return e + 2.8853900817779268f * s;
}

/// Semitones to frequency ratio.
inline float semitonesToRatio(float semis) noexcept { return exp2(semis * (1.0f / 12.0f)); }

/// MIDI note number (A4 = 69 = 440 Hz) to Hz. Uses the std path: called per note/segment, not per sample.
inline double midiToHz(double note) noexcept { return 440.0 * std::exp2((note - 69.0) / 12.0); }

} // namespace km::dsp::fastmath
