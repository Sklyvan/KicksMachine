#pragma once
// Block (SIMD) forms of per-sample fast math for the voice's base render (D-112). Each lane runs the
// same float operations in the same order as the scalar form in FastMath.h, so the results are the
// same bits; the tail past the last full SIMD batch uses the scalar form. semitonesToRatioTimes
// reuses the block exp2 of FastMath.h (D-148, D-247). No FMA: xsimd emits a
// separate multiply and add, and the build disables contraction (CompilerOptions.cmake, D-110).
// MSVC does not vectorise the scalar loops (exp2 has branches), which made them a measurable part
// of the repitch worst case there.

#include "dsp/FastMath.h"
#include "dsp/SimdArch.h"

#include <cstddef>
#include <cstdint>

namespace km::dsp::fastmath {

/// out[i] = scale * semitonesToRatio(semis[i]), bit for bit (NaN included). The exp2 is the
/// D-148 block form in FastMath.h, which equals the scalar exp2 bit for bit; the scale and the
/// division by 12 are single IEEE operations, so the steps around it give the scalar bits too (D-247).
inline void semitonesToRatioTimes(const float* semis, float scale, float* out, std::size_t n) noexcept {
    for (std::size_t i = 0; i < n; ++i) out[i] = semis[i] * (1.0f / 12.0f);
    exp2(out, out, n);
    for (std::size_t i = 0; i < n; ++i) out[i] = scale * out[i];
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
