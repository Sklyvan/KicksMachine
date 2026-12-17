#pragma once
// Arch-templated kernel bodies for SimdKernels.h. DECISIONS D-050, D-052.
// Include ONLY from Simd.cpp (baseline) and SimdAvx2.cpp (AVX2). Everything here is a template on
// the xsimd arch, so each translation unit emits distinct symbols for its own instruction set.

#include "dsp/Denormals.h"
#include "dsp/SimdKernels.h"

#include <xsimd/xsimd.hpp>

#include <cstddef>
#include <cstdint>

namespace km::dsp::simd::impl {

/// Allpass cascade as a wavefront over L sections at a time: at step t lane k processes sample
/// t - k of section g + k, its input being lane k - 1's output from step t - 1 (lane 0 takes
/// buf[t]). Steps run from 0 to n + L - 2; a lane only commits its state while 0 <= t - k < n,
/// so the fill and drain steps add no latency and every section sees exactly the samples (and
/// performs exactly the operations) of the scalar reference. The samples stay double from the
/// first section to the last (kCascadeChunk at a time, on the stack) and are rounded to float
/// once, as in the scalar reference. Each output is flushed in double before that rounding: the
/// double states settle on a limit cycle near 1e-36 (D-051 flush in double), which would round
/// to a float subnormal (D-175). cascade() flushes it again in float after the rounding.
template <class A>
inline void cascadeChunk(AllpassCascade& c, double* buf, std::size_t n) noexcept {
    using B = xsimd::batch<double, A>;
    constexpr std::size_t L = B::size;
    static_assert(kGroup % L == 0, "group must be a whole number of vectors");

    alignas(64) double idx[L];
    for (std::size_t j = 0; j < L; ++j) idx[j] = static_cast<double>(j);
    const B lane = B::load_aligned(idx);
    const auto lane0 = lane == B(0.0);
    const B two(2.0);
    const B nf(static_cast<double>(n));
    const std::size_t steps = n + L - 1;

    for (std::size_t g = 0; g < c.padded; g += L) {
        const B a1 = B::load_aligned(c.a1 + g);
        const B a2 = B::load_aligned(c.a2 + g);
        const B a3 = B::load_aligned(c.a3 + g);
        const B k2 = B::load_aligned(c.k2 + g);
        B ic1 = B::load_aligned(c.ic1 + g);
        B ic2 = B::load_aligned(c.ic2 + g);
        B prev(0.0);
        for (std::size_t t = 0; t < steps; ++t) {
            // Lanes move up by one: lane k takes lane k - 1's previous output.
            const B shifted = xsimd::bitwise_cast<double>(
                xsimd::slide_left<sizeof(double)>(xsimd::bitwise_cast<std::int64_t>(prev)));
            const B in = xsimd::select(lane0, B(t < n ? buf[t] : 0.0), shifted);
            const B v3 = in - ic2;
            const B v1 = a1 * ic1 + a2 * v3;
            const B v2 = (ic2 + a2 * ic1) + a3 * v3;
            const B n1 = flushDenormal(two * v1 - ic1);
            const B n2 = flushDenormal(two * v2 - ic2);
            const B y = in - k2 * v1;
            if (t + 1 >= L && t < n) {
                ic1 = n1;
                ic2 = n2;
            } else {
                const B tf(static_cast<double>(t));
                const auto active = (lane <= tf) & (lane > tf - nf); // 0 <= t - k < n
                ic1 = xsimd::select(active, n1, ic1);
                ic2 = xsimd::select(active, n2, ic2);
            }
            prev = y;
            if (t + 1 >= L) buf[t + 1 - L] = y.get(L - 1);
        }
        ic1.store_aligned(c.ic1 + g);
        ic2.store_aligned(c.ic2 + g);
    }
}

template <class A>
inline void cascade(AllpassCascade& c, float* x, std::size_t n) noexcept {
    alignas(64) double buf[kCascadeChunk];
    // The output flushes are written out here, not as flushDenormal<double> and <float>: a scalar
    // template instantiated in the AVX2 unit is a COMDAT symbol shared with the baseline objects,
    // and the linker may keep the AVX2 copy for them (ODR, D-050; avx2_symbol_isolation catches it
    // in Debug and MSVC builds). Same operations as flushDenormal, so the bits match the scalar path.
    // The second flush, in float after the rounding, is the downstream floor (D-175): the double
    // states leave a residue of about 1e-36 to 5e-35, a normal float that any float block after
    // this one turns subnormal when it scales it down; the float flush sends it to exact zero.
    const double flush = static_cast<double>(kAntiDenormal);
    while (n > 0) {
        const std::size_t m = n < kCascadeChunk ? n : kCascadeChunk;
        for (std::size_t i = 0; i < m; ++i) buf[i] = static_cast<double>(x[i]);
        cascadeChunk<A>(c, buf, m);
        for (std::size_t i = 0; i < m; ++i) {
            const float f = static_cast<float>((buf[i] + flush) - flush);
            x[i] = (f + kAntiDenormal) - kAntiDenormal;
        }
        x += m;
        n -= m;
    }
}

/// Parallel TPT band-pass bank: each vector holds L resonators of one logical group of 8; the
/// gain-weighted outputs are accumulated per lane over groups (first group stores).
template <class A>
inline void svfBank(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept {
    using B = xsimd::batch<float, A>;
    constexpr std::size_t L = B::size;
    static_assert(kGroup % L == 0, "group must be a whole number of vectors");
    const B two(2.0f);

    for (std::size_t r = 0; r < b.padded; r += L) {
        const B a1 = B::load_aligned(b.a1 + r);
        const B a2 = B::load_aligned(b.a2 + r);
        const B a3 = B::load_aligned(b.a3 + r);
        const B gain = B::load_aligned(b.gain + r);
        B ic1 = B::load_aligned(b.ic1 + r);
        B ic2 = B::load_aligned(b.ic2 + r);
        float* dst = acc + r % kGroup;
        const bool first = r < kGroup;
        for (std::size_t i = 0; i < n; ++i, dst += kGroup) {
            const B v3 = B(x[i]) - ic2;
            const B v1 = a1 * ic1 + a2 * v3;
            const B v2 = (ic2 + a2 * ic1) + a3 * v3;
            ic1 = flushDenormal(two * v1 - ic1);
            ic2 = flushDenormal(two * v2 - ic2);
            const B o = gain * v1;
            if (first) o.store_unaligned(dst);
            else (B::load_unaligned(dst) + o).store_unaligned(dst);
        }
        ic1.store_aligned(b.ic1 + r);
        ic2.store_aligned(b.ic2 + r);
    }
}

} // namespace km::dsp::simd::impl
