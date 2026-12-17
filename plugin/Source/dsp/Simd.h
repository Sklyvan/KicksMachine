#pragma once
// SIMD layer: a thin wrapper over xsimd for parallel structures (allpass sections, resonators).
// BRIEF 6.3, DECISIONS D-050. Used by: AllpassDisperser, ResonatorBank.
//
// Paths:
//  - Scalar: plain C++ reference, always available. Every SIMD kernel matches it.
//  - Baseline: the compile-time vector unit, 4 floats (SSE2 on x64, NEON on arm64).
//  - Avx2: 8 floats, x64 only, compiled in one translation unit with AVX2 flags and selected at
//    runtime when the CPU and OS support it. Never part of the compile baseline.
// The allpass cascade runs on doubles (D-175), so it has half those lanes: 2 on the baseline and
// 4 on AVX2 (cascadeLanes). The resonator bank runs on floats (lanes).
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

/// Floats per vector on the path: 1, 4 or 8 (the float kernels: resonator bank).
int lanes(Path p) noexcept;

/// Doubles per vector on the path, the sections the allpass cascade runs at once: 1, 2 or 4
/// (D-175).
int cascadeLanes(Path p) noexcept;

/// Compile-time probes. The baseline translation unit must not see AVX2 flags (feature P3-DSP-023);
/// the AVX2 translation unit must, when the dispatch path is part of the build.
bool baselineBuiltWithAvx2() noexcept;
bool avx2KernelsCompiled() noexcept;
bool avx2KernelsBuiltWithAvx2() noexcept;

/// Denormal guard for recursive state (DECISIONS D-051): for float, (x + 1e-20) - 1e-20 is
/// exactly x for |x| above about 2e-13, flushes anything below about 1e-27 to exactly 0 and adds
/// no DC. Works on float and on xsimd batches. Independent of the FTZ/DAZ state, so tails never go
/// denormal even if a caller forgets ScopedNoDenormals.
/// Those thresholds hold only for float. For double (the allpass cascade, D-175) the same
/// constant is exact only above about 1e-4, rounds values near 1e-20 and below to multiples of
/// about 1.5e-36 and flushes only below about 7.5e-37: a double state can rest near 1e-36, nine decades under
/// the float floor, so the cascade flushes its output once more in float (D-175).
template <class T>
inline T flushDenormal(T x) noexcept {
    const T c(kAntiDenormal);
    return (x + c) - c;
}

} // namespace km::dsp::simd
