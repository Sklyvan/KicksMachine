#pragma once
// SimdArch: the xsimd architecture of the baseline SIMD code (BRIEF 6.3), pinned per target instead
// of taken from the including file's compile flags (xsimd::default_arch). Inline code and class
// layouts that use these batches (Repitcher's accumulator alignment, the block fast math) are then
// the same in every translation unit, also once AVX2 dispatch files are built with -mavx2 (ODR).
// AVX2 kernels name their own architecture explicitly and never use these aliases. Pinning fixes
// layout and semantics, not which encoding the linker keeps for an inline function, so AVX2
// dispatch files must not include Repitch.h or FastMathBlock.h (or any header with baseline inline
// SIMD code); they get their inputs through plain pointers.

#include <xsimd/xsimd.hpp>

#include <cstdint>

namespace km::dsp {

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
using SimdArch = xsimd::sse2; ///< x86 baseline (the build sets -msse2; x86-64 always has it)
#elif defined(__aarch64__) || defined(_M_ARM64)
using SimdArch = xsimd::neon64;
#else
#error "km::dsp::SimdArch: add the baseline xsimd architecture for this target"
#endif

using FloatBatch = xsimd::batch<float, SimdArch>;
using Int32Batch = xsimd::batch<std::int32_t, SimdArch>;

} // namespace km::dsp
