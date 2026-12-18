// AVX2 kernels of the true-peak limiter, selected at runtime only (D-050, D-252). Built with AVX2 flags
// (plugin/Source/dsp/CMakeLists.txt). Only template instantiations on the local tag live here.
#include "dsp/TruePeakKernels.h"

#include <immintrin.h>

#if !defined(__AVX2__)
#error "TruePeakAvx2.cpp must be compiled with AVX2 enabled (see plugin/Source/dsp/CMakeLists.txt)"
#endif

namespace km::dsp::truepeak::detail {

namespace {
struct Avx2Tag {};
} // namespace

void phaseAvx2(const float* lin, std::size_t n, const float* taps, float* acc) noexcept KM_REALTIME {
    kimpl::phase<Avx2Tag>(lin, n, taps, acc);
}

// kimpl::segment<_, 8> written out: the generic loops stayed scalar in this unit (measured 5x slower
// than the baseline). Per lane the same order: multiply, then add, u increasing, from +0; no FMA.
void segmentAvx2(const float* zb, const float* right, const float* left, float* accB, float* accA) noexcept KM_REALTIME {
    for (std::size_t g0 = 0; g0 < 24; g0 += 8) {
        __m256 sb = _mm256_setzero_ps(), sa = _mm256_setzero_ps();
        {
            const std::size_t uB = g0 + 7 >= 19 ? 1 : 20 - (g0 + 7);
            for (std::size_t u = uB; u <= 20; ++u)
                sb = _mm256_add_ps(sb, _mm256_mul_ps(_mm256_loadu_ps(right + u * kLanes + g0), _mm256_loadu_ps(zb + g0 + u)));
            for (std::size_t u = 1; u + g0 <= 19; ++u)
                sa = _mm256_add_ps(sa, _mm256_mul_ps(_mm256_loadu_ps(left + u * kLanes + g0), _mm256_loadu_ps(zb + 20 + g0 + u)));
        }
        _mm256_storeu_ps(accB + g0, sb);
        _mm256_storeu_ps(accA + g0, sa);
    }
}

bool truePeakAvx2UnitHasAvx2() noexcept { return true; }

} // namespace km::dsp::truepeak::detail
