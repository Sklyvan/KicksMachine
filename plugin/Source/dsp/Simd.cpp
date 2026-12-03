// SIMD layer: path detection and dispatch, scalar reference kernels and the baseline (SSE2 / NEON)
// instantiation. Compiled with the project's baseline flags only. DECISIONS D-050.
#include "dsp/Simd.h"
#include "dsp/SimdKernels.h"
#include "dsp/SimdKernelsImpl.h"

#include <cstddef>

#ifndef KM_SIMD_AVX2_DISPATCH
#define KM_SIMD_AVX2_DISPATCH 0
#endif

#if XSIMD_WITH_NEON64
#define KM_SIMD_HAS_BASELINE 1
using KmBaselineArch = xsimd::neon64;
#elif XSIMD_WITH_SSE2
#define KM_SIMD_HAS_BASELINE 1
using KmBaselineArch = xsimd::sse2;
#else
#define KM_SIMD_HAS_BASELINE 0
#endif

namespace km::dsp::simd {

namespace detail {
bool avx2TranslationUnitHasAvx2() noexcept; // SimdAvx2.cpp

void cascadeScalar(AllpassCascade& c, float* x, std::size_t n) noexcept {
    for (std::size_t s = 0; s < c.active; ++s) {
        const float a1 = c.a1[s], a2 = c.a2[s], a3 = c.a3[s], k2 = c.k2[s];
        float ic1 = c.ic1[s], ic2 = c.ic2[s];
        for (std::size_t i = 0; i < n; ++i) {
            const float in = x[i];
            const float v3 = in - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = (ic2 + a2 * ic1) + a3 * v3;
            ic1 = flushDenormal(2.0f * v1 - ic1);
            ic2 = flushDenormal(2.0f * v2 - ic2);
            x[i] = in - k2 * v1;
        }
        c.ic1[s] = ic1;
        c.ic2[s] = ic2;
    }
}

void svfBankScalar(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept {
    for (std::size_t r = 0; r < b.padded; ++r) {
        const float a1 = b.a1[r], a2 = b.a2[r], a3 = b.a3[r], gain = b.gain[r];
        float ic1 = b.ic1[r], ic2 = b.ic2[r];
        float* dst = acc + r % kGroup;
        const bool first = r < kGroup;
        for (std::size_t i = 0; i < n; ++i, dst += kGroup) {
            const float v3 = x[i] - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = (ic2 + a2 * ic1) + a3 * v3;
            ic1 = flushDenormal(2.0f * v1 - ic1);
            ic2 = flushDenormal(2.0f * v2 - ic2);
            const float o = gain * v1;
            *dst = first ? o : *dst + o;
        }
        b.ic1[r] = ic1;
        b.ic2[r] = ic2;
    }
}

void vocoderScalar(VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    for (std::size_t r = 0; r < b.padded; ++r) {
        const float a1 = b.a1[r], a2 = b.a2[r], a3 = b.a3[r], k = b.k[r], kk = b.kk[r], gk = b.gk[r];
        const float att = b.att[r], rel = b.rel[r];
        float am1 = b.am1[r], am2 = b.am2[r], ac1 = b.ac1[r], ac2 = b.ac2[r], env = b.env[r];
        float* dst = acc + r % kGroup;
        const bool first = r < kGroup;
        for (std::size_t i = 0; i < n; ++i, dst += kGroup) {
            const float m = mod[i];
            const float v3 = m - am2;
            const float v1 = a1 * am1 + a2 * v3;
            const float v2 = (am2 + a2 * am1) + a3 * v3;
            am1 = flushDenormal(2.0f * v1 - am1);
            am2 = flushDenormal(2.0f * v2 - am2);
            const float hp = (m - k * v1) - v2;
            const float p = kk * (v1 * v1 - v2 * hp);
            const float e = std::sqrt(p > 0.0f ? p : 0.0f);
            const float c = e > env ? att : rel;
            env = flushDenormal(env + c * (e - env));
            const float w3 = car[i] - ac2;
            const float w1 = a1 * ac1 + a2 * w3;
            const float w2 = (ac2 + a2 * ac1) + a3 * w3;
            ac1 = flushDenormal(2.0f * w1 - ac1);
            ac2 = flushDenormal(2.0f * w2 - ac2);
            const float o = (gk * env) * w1;
            *dst = first ? o : *dst + o;
        }
        b.am1[r] = am1;
        b.am2[r] = am2;
        b.ac1[r] = ac1;
        b.ac2[r] = ac2;
        b.env[r] = env;
    }
}

#if KM_SIMD_HAS_BASELINE
void vocoderBaseline(VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    impl::vocoder<KmBaselineArch>(b, mod, car, n, acc);
}
void cascadeBaseline(AllpassCascade& c, float* x, std::size_t n) noexcept { impl::cascade<KmBaselineArch>(c, x, n); }
void svfBankBaseline(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept {
    impl::svfBank<KmBaselineArch>(b, x, n, acc);
}
#else
void cascadeBaseline(AllpassCascade& c, float* x, std::size_t n) noexcept { cascadeScalar(c, x, n); }
void svfBankBaseline(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept { svfBankScalar(b, x, n, acc); }
void vocoderBaseline(VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    vocoderScalar(b, mod, car, n, acc);
}
#endif

#if !KM_SIMD_AVX2_DISPATCH
// Never selected (isAvailable(Avx2) is false); defined so the dispatch table links.
void cascadeAvx2(AllpassCascade& c, float* x, std::size_t n) noexcept { cascadeScalar(c, x, n); }
void svfBankAvx2(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept { svfBankScalar(b, x, n, acc); }
void vocoderAvx2(VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    vocoderScalar(b, mod, car, n, acc);
}
bool avx2TranslationUnitHasAvx2() noexcept { return false; }
#endif
} // namespace detail

namespace {
bool cpuHasAvx2() noexcept {
#if KM_SIMD_AVX2_DISPATCH
    static const bool has = xsimd::available_architectures().avx2; // cpuid + OS AVX state, once
    return has;
#else
    return false;
#endif
}
} // namespace

bool isAvailable(Path p) noexcept {
    switch (p) {
    case Path::Scalar: return true;
    case Path::Baseline: return KM_SIMD_HAS_BASELINE != 0;
    case Path::Avx2: return cpuHasAvx2();
    }
    return false;
}

Path best() noexcept {
    if (isAvailable(Path::Avx2)) return Path::Avx2;
    if (isAvailable(Path::Baseline)) return Path::Baseline;
    return Path::Scalar;
}

Path resolve(Path requested) noexcept { return isAvailable(requested) ? requested : best(); }

const char* name(Path p) noexcept {
    switch (p) {
    case Path::Scalar: return "scalar";
#if XSIMD_WITH_NEON64
    case Path::Baseline: return "neon64";
#else
    case Path::Baseline: return "sse2";
#endif
    case Path::Avx2: return "avx2";
    }
    return "unknown";
}

int lanes(Path p) noexcept {
    switch (p) {
    case Path::Scalar: return 1;
    case Path::Baseline: return KM_SIMD_HAS_BASELINE ? 4 : 1;
    case Path::Avx2: return 8;
    }
    return 1;
}

bool baselineBuiltWithAvx2() noexcept {
#if defined(__AVX2__)
    return true;
#else
    return false;
#endif
}

bool avx2KernelsCompiled() noexcept { return KM_SIMD_AVX2_DISPATCH != 0; }

bool avx2KernelsBuiltWithAvx2() noexcept { return detail::avx2TranslationUnitHasAvx2(); }

void processCascade(Path path, AllpassCascade& c, float* x, std::size_t n) noexcept {
    switch (path) {
    case Path::Avx2:
        if (cpuHasAvx2()) return detail::cascadeAvx2(c, x, n);
        [[fallthrough]];
    case Path::Baseline: return detail::cascadeBaseline(c, x, n);
    case Path::Scalar: return detail::cascadeScalar(c, x, n);
    }
}

void processSvfBank(Path path, SvfBank& b, const float* x, std::size_t n, float* acc) noexcept {
    switch (path) {
    case Path::Avx2:
        if (cpuHasAvx2()) return detail::svfBankAvx2(b, x, n, acc);
        [[fallthrough]];
    case Path::Baseline: return detail::svfBankBaseline(b, x, n, acc);
    case Path::Scalar: return detail::svfBankScalar(b, x, n, acc);
    }
}

void processVocoder(Path path, VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    switch (path) {
    case Path::Avx2:
        if (cpuHasAvx2()) return detail::vocoderAvx2(b, mod, car, n, acc);
        [[fallthrough]];
    case Path::Baseline: return detail::vocoderBaseline(b, mod, car, n, acc);
    case Path::Scalar: return detail::vocoderScalar(b, mod, car, n, acc);
    }
}

} // namespace km::dsp::simd
