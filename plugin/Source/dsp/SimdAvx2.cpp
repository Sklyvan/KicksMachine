// AVX2 kernels, selected at runtime only (BRIEF 6.3, DECISIONS D-050). This is the one translation
// unit built with AVX2 flags (-mavx2 or /arch:AVX2, set in plugin/Source/dsp/CMakeLists.txt).
// Keep it minimal: only instantiate templates on xsimd::avx2 here. Any non-template inline
// function used in this file would be emitted with AVX2 code, and the linker could pick that copy
// for baseline callers on a CPU without AVX2.
#include "dsp/SimdKernelsImpl.h"

#if !defined(__AVX2__)
#error "SimdAvx2.cpp must be compiled with AVX2 enabled (see plugin/Source/dsp/CMakeLists.txt)"
#endif

namespace km::dsp::simd::detail {

void cascadeAvx2(AllpassCascade& c, float* x, std::size_t n) noexcept { impl::cascade<xsimd::avx2>(c, x, n); }

void svfBankAvx2(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept {
    impl::svfBank<xsimd::avx2>(b, x, n, acc);
}

void vocoderAvx2(VocoderBank& b, const float* mod, const float* car, std::size_t n, float* acc) noexcept {
    impl::vocoder<xsimd::avx2>(b, mod, car, n, acc);
}

bool avx2TranslationUnitHasAvx2() noexcept { return true; }

} // namespace km::dsp::simd::detail
