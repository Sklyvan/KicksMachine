#pragma once
// Float kernels of the true-peak limiter (P1-DSP-020, D-252), shared by the baseline translation unit
// (TruePeak.cpp) and the AVX2 one (TruePeakAvx2.cpp, D-050). Both instantiate the same templates with
// their own tag type, so no inline symbol built with AVX2 flags can be picked for a baseline caller
// (D-058). Plain loops only, no std:: calls.
//
// Bit identity between the paths: every lane sums its taps in increasing u from +0. A wider block only
// adds taps whose coefficient is 0 in that lane; those add exactly +0 or -0 to a finite accumulator,
// which never changes it (the accumulator is never -0), so the 4-lane and 8-lane blocks give the same
// bits. The axpy pass is lane-wise and the build never contracts a * b + c (D-152).
#include "dsp/Realtime.h"

#include <cstddef>

namespace km::dsp::truepeak {

/// Stage 2 tap tables of one phase: [u][g], u = 0..20, 24 lanes (lanes 20..23 are 0).
inline constexpr std::size_t kLanes = 24;

namespace kimpl {

/// acc[i] = sum over u = 1..20 of taps[u] * lin[i + u], in increasing u.
template <class Tag>
inline void phase(const float* lin, std::size_t n, const float* taps, float* acc) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < n; ++i) acc[i] = 0.0f;
    for (std::size_t u = 1; u <= 20; ++u) {
        const float c = taps[u];
        const float* src = lin + u;
        for (std::size_t i = 0; i < n; ++i) acc[i] += c * src[i];
    }
}

/// Right parts of boundary s (lane g: the point sL - 10 + g reads zb[g + u]) and left parts of
/// boundary s + 1 (zb[20 + g + u]) for one phase, in blocks of W lanes; zb holds at least 48 floats.
template <class Tag, std::size_t W>
inline void segment(const float* zb, const float* right, const float* left, float* outB, float* outA) noexcept KM_REALTIME {
    // Local accumulators: through the out pointers the compiler would have to assume they alias the
    // tables or zb and would not vectorise (measured: the AVX2 build ran 2x slower than baseline).
    alignas(32) float accB[kLanes] = {}, accA[kLanes] = {};
    for (std::size_t g0 = 0; g0 < 20; g0 += W) {
        // Right taps reach a lane of the block from u = 20 - (g0 + W - 1) on; left taps up to u = 19 - g0.
        const std::size_t uB = g0 + W - 1 >= 19 ? 1 : 20 - (g0 + W - 1);
        for (std::size_t u = uB; u <= 20; ++u) {
            const float* c = right + u * kLanes + g0;
            const float* z = zb + g0 + u;
            for (std::size_t l = 0; l < W; ++l) accB[g0 + l] += c[l] * z[l];
        }
        for (std::size_t u = 1; u + g0 <= 19; ++u) {
            const float* c = left + u * kLanes + g0;
            const float* z = zb + 20 + g0 + u;
            for (std::size_t l = 0; l < W; ++l) accA[g0 + l] += c[l] * z[l];
        }
    }
    for (std::size_t g = 0; g < kLanes; ++g) {
        outB[g] = accB[g];
        outA[g] = accA[g];
    }
}

} // namespace kimpl

namespace detail {
void phaseAvx2(const float* lin, std::size_t n, const float* taps, float* acc) noexcept KM_REALTIME;
void segmentAvx2(const float* zb, const float* right, const float* left, float* accB, float* accA) noexcept KM_REALTIME;
bool truePeakAvx2UnitHasAvx2() noexcept;
} // namespace detail

} // namespace km::dsp::truepeak
