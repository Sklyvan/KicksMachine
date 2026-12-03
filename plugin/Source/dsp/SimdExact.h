#pragma once
// Correctly rounded float division and square root for float and xsimd float batches (DECISIONS
// D-131). Used by: FdnKernelsImpl.h (Thiran coefficient), FeedbackShaper.h (loop shapes).
//
// xsimd's neon64 arch overrides division and square root for double only: a float batch falls back
// to the 32-bit NEON code, a reciprocal (square-root) estimate refined by Newton-Raphson steps,
// which is not IEEE correctly rounded. On Apple silicon the NEON path then differs from the scalar
// reference by an ulp now and then, and a feedback loop recirculates it. AArch64 has exact
// vdivq_f32 and vsqrtq_f32; these helpers use them there and the plain operators elsewhere (SSE2,
// AVX2 and scalar division and square root are IEEE exact already).

#include <xsimd/xsimd.hpp>

#include <cmath>
#include <type_traits>

namespace km::dsp::simd {

/// a / b, IEEE correctly rounded on every path.
template <class T>
inline T divExact(const T& a, const T& b) noexcept {
    if constexpr (std::is_same_v<T, float>) {
        return a / b;
#if XSIMD_WITH_NEON64
    } else if constexpr (std::is_same_v<typename T::arch_type, xsimd::neon64>) {
        return T(vdivq_f32(a, b));
#endif
    } else {
        return a / b;
    }
}

/// sqrt(x), IEEE correctly rounded on every path.
template <class T>
inline T sqrtExact(const T& x) noexcept {
    if constexpr (std::is_same_v<T, float>) {
        return std::sqrt(x);
#if XSIMD_WITH_NEON64
    } else if constexpr (std::is_same_v<typename T::arch_type, xsimd::neon64>) {
        return T(vsqrtq_f32(x));
#endif
    } else {
        return xsimd::sqrt(x);
    }
}

} // namespace km::dsp::simd
