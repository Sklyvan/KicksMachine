// FDN kernel: scalar reference, baseline (SSE2 / NEON) instantiation and path dispatch. Compiled
// with the project's baseline flags only. DECISIONS D-050, D-070.
#include "dsp/FdnKernels.h"
#include "dsp/FdnKernelsImpl.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

#ifndef KM_SIMD_AVX2_DISPATCH
#define KM_SIMD_AVX2_DISPATCH 0
#endif

namespace km::dsp::simd {

namespace {

/// Scalar reference: 8 "vectors" of one float, so the kernel runs the same expressions.
struct ScalarOps {
    using B = float;
    static constexpr std::size_t kLanes = 1;
    static float load(const float* p) noexcept { return *p; }
    static void store(float* p, float v) noexcept { *p = v; }
    static float floor(float v) noexcept { return std::floor(v); }
    static void storeInt(std::int32_t* p, float v) noexcept { *p = static_cast<std::int32_t>(v); }
    static float reduce8(const float* p) noexcept {
        return ((p[0] + p[4]) + (p[2] + p[6])) + ((p[1] + p[5]) + (p[3] + p[7]));
    }
    template <std::size_t S>
    static float partner(float) noexcept; // never used: every stride is >= 1 lane
};

} // namespace

namespace detail {

void fdnScalar(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME { fdnimpl::run<ScalarOps>(s, ring, in, out, n); }

#if XSIMD_WITH_NEON64
void fdnBaseline(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    fdnimpl::run<fdnimpl::BatchOps<xsimd::neon64>>(s, ring, in, out, n);
}
#elif XSIMD_WITH_SSE2
void fdnBaseline(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    fdnimpl::run<fdnimpl::BatchOps<xsimd::sse2>>(s, ring, in, out, n);
}
#else
void fdnBaseline(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME { fdnScalar(s, ring, in, out, n); }
#endif

#if !KM_SIMD_AVX2_DISPATCH
// Never selected (isAvailable(Avx2) is false); defined so the dispatch links.
void fdnAvx2(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME { fdnScalar(s, ring, in, out, n); }
#endif

} // namespace detail

void processFdn(Path path, FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    switch (path) {
    case Path::Avx2:
        if (isAvailable(Path::Avx2)) return detail::fdnAvx2(s, ring, in, out, n);
        [[fallthrough]];
    case Path::Baseline: return detail::fdnBaseline(s, ring, in, out, n);
    case Path::Scalar: return detail::fdnScalar(s, ring, in, out, n);
    }
}

} // namespace km::dsp::simd
