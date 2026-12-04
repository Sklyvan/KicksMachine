#pragma once
// Block (SIMD) forms of per-sample fast math for the voice's base render (D-112). Each lane runs the
// same float operations in the same order as the scalar form in FastMath.h, so the results are the
// same bits; the tail past the last full SIMD batch uses the scalar form. No FMA: xsimd emits a
// separate multiply and add, and the build disables contraction (CompilerOptions.cmake, D-110).
// MSVC does not vectorise the scalar loops (exp2 has branches), which made them a measurable part
// of the repitch worst case there.

#include "dsp/FastMath.h"
#include "dsp/SimdArch.h"

#include <cstddef>
#include <cstdint>

namespace km::dsp::fastmath {

/// out[i] = scale * semitonesToRatio(semis[i]), bit for bit.
inline void semitonesToRatioTimes(const float* semis, float scale, float* out, std::size_t n) noexcept {
    using B = FloatBatch; // pinned architecture (SimdArch.h), not the including file's default
    using I = Int32Batch;
    constexpr std::size_t kW = B::size;
    std::size_t i = 0;
    for (; i + kW <= n; i += kW) {
        // exp2(semis / 12), as fastmath::exp2: below -126 gives 0, above 127 clamps to 127.
        B x = B::load_unaligned(semis + i) * B(1.0f / 12.0f);
        const auto under = x < B(-126.0f);
        x = xsimd::select(x > B(127.0f), B(127.0f), x);
        const I ti = xsimd::batch_cast<std::int32_t>(x); // truncation, as static_cast
        const B tf = xsimd::batch_cast<float>(ti);
        const B fi = xsimd::select(tf > x, xsimd::batch_cast<float>(ti - I(1)), tf);
        const B f = x - fi;
        const B p =
            B(1.0f) +
            f * (B(0.693151589f) +
                 f * (B(0.240164372f) + f * (B(0.0557937297f) + f * (B(0.0090311809f) + f * B(0.00185874787f)))));
        const I bits = (xsimd::batch_cast<std::int32_t>(fi) + I(127)) << 23;
        const B r = xsimd::select(under, B(0.0f), p * xsimd::bitwise_cast<float>(bits));
        (B(scale) * r).store_unaligned(out + i);
    }
    for (; i < n; ++i) out[i] = scale * semitonesToRatio(semis[i]);
}

/// out[i] = a[i] * b[i] * g (left to right), bit for bit.
inline void multiply3(const float* a, const float* b, float g, float* out, std::size_t n) noexcept {
    using B = FloatBatch;
    constexpr std::size_t kW = B::size;
    std::size_t i = 0;
    for (; i + kW <= n; i += kW)
        ((B::load_unaligned(a + i) * B::load_unaligned(b + i)) * B(g)).store_unaligned(out + i);
    for (; i < n; ++i) out[i] = a[i] * b[i] * g;
}

} // namespace km::dsp::fastmath
