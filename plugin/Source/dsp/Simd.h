#pragma once
// SIMD layer: a thin wrapper over xsimd for parallel structures (allpass sections, resonators).
// BRIEF 6.3, DECISIONS D-050. Used by: AllpassDisperser, ResonatorBank.
//
// Paths:
//  - Scalar: plain C++ reference, always available. Every SIMD kernel matches it.
//  - Baseline: the compile-time vector unit, 4 floats (SSE2 on x64, NEON on arm64).
//  - Avx2: 8 floats, x64 only, compiled in one translation unit with AVX2 flags and selected at
//    runtime when the CPU and OS support it. Never part of the compile baseline.
// Data is laid out in groups of 8 (simd::kGroup) so every path does the same float operations in
// the same order: the paths agree bit for bit on x64 (and within 1e-6 everywhere, tested).

#include "dsp/Denormals.h"

#include <cstdint>

namespace km::dsp::simd {

enum class Path : std::uint8_t { Scalar = 0, Baseline = 1, Avx2 = 2 };

inline constexpr Path kAllPaths[] = {Path::Scalar, Path::Baseline, Path::Avx2};

/// True when the path is compiled in and the running CPU supports it.
bool isAvailable(Path p) noexcept;

/// Fastest available path (CPU detection runs once).
Path best() noexcept;

/// `requested` when available, otherwise best().
Path resolve(Path requested) noexcept;

const char* name(Path p) noexcept;

/// Floats per vector on the path: 1, 4 or 8.
int lanes(Path p) noexcept;

/// Compile-time probes. The baseline translation unit must not see AVX2 flags (feature P3-DSP-023);
/// the AVX2 translation unit must, when the dispatch path is part of the build.
bool baselineBuiltWithAvx2() noexcept;
bool avx2KernelsCompiled() noexcept;
bool avx2KernelsBuiltWithAvx2() noexcept;

/// Denormal guard for recursive state (DECISIONS D-051): (x + 1e-20) - 1e-20 is exactly x for
/// |x| above about 2e-13, flushes anything below about 1e-27 to exactly 0 and adds no DC.
/// Works on float and on xsimd batches. Independent of the FTZ/DAZ state, so tails never go
/// denormal even if a caller forgets ScopedNoDenormals.
template <class T>
inline T flushDenormal(T x) noexcept {
    const T c(kAntiDenormal);
    return (x + c) - c;
}

} // namespace km::dsp::simd
