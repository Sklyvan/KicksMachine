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
    // Same sums in the same order as kimpl::phase, but 32 samples at a time with the sums held in registers (D-625).
    std::size_t i = 0;
    for (; i + 32 <= n; i += 32) {
        __m256 a = _mm256_setzero_ps(), b = a, c = a, d = a;
        for (std::size_t u = 1; u <= 20; ++u) {
            const __m256 tap = _mm256_broadcast_ss(taps + u);
            const float* src = lin + i + u;
            a = _mm256_add_ps(a, _mm256_mul_ps(tap, _mm256_loadu_ps(src)));
            b = _mm256_add_ps(b, _mm256_mul_ps(tap, _mm256_loadu_ps(src + 8)));
            c = _mm256_add_ps(c, _mm256_mul_ps(tap, _mm256_loadu_ps(src + 16)));
            d = _mm256_add_ps(d, _mm256_mul_ps(tap, _mm256_loadu_ps(src + 24)));
        }
        _mm256_storeu_ps(acc + i, a);
        _mm256_storeu_ps(acc + i + 8, b);
        _mm256_storeu_ps(acc + i + 16, c);
        _mm256_storeu_ps(acc + i + 24, d);
    }
    if (i < n) kimpl::phase<Avx2Tag>(lin + i, n - i, taps, acc + i);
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
