// FDN kernel, AVX2 instantiation, selected at runtime only (BRIEF 6.3, DECISIONS D-050, D-070).
// Built with AVX2 flags like SimdAvx2.cpp (plugin/Source/dsp/CMakeLists.txt). Only templates whose
// arguments carry xsimd::avx2 are instantiated here: no shared non-template inline function may be
// used in this file, or the linker could hand its AVX2 copy to baseline callers.
#include "dsp/FdnKernelsImpl.h"

#if !defined(__AVX2__)
#error "FdnAvx2.cpp must be compiled with AVX2 enabled (see plugin/Source/dsp/CMakeLists.txt)"
#endif

namespace km::dsp::simd::detail {

void fdnAvx2(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    fdnimpl::run<fdnimpl::BatchOps<xsimd::avx2>>(s, ring, in, out, n);
}

} // namespace km::dsp::simd::detail
