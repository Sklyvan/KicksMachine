#pragma once
// SIMD kernels shared by the parallel blocks, one entry point per path. DECISIONS D-050, D-052.
// Used by: AllpassDisperser (biquad cascade), ResonatorBank (TPT band-pass bank).
// The structures are plain SoA data; any path can process them and the paths can be switched
// between blocks without a glitch, because the state means the same thing on every path.

#include "dsp/Simd.h"

#include <cstddef>

namespace km::dsp::simd {

/// Logical width of every SoA structure. Counts are padded to multiples of 8 so the scalar
/// reference, the 4-lane baseline and the 8-lane AVX2 path perform identical operations.
inline constexpr std::size_t kGroup = 8;

/// Samples per pass of the allpass cascade: they are held as doubles on the stack in between.
inline constexpr std::size_t kCascadeChunk = 128;

inline constexpr std::size_t padToGroup(std::size_t n) noexcept { return (n + kGroup - 1) / kGroup * kGroup; }

/// Cascade of TPT state-variable allpass sections, run in series (well conditioned at low
/// frequencies and high sample rates, unlike direct-form biquads in float, D-052):
///   v3 = x - ic2;  v1 = a1 ic1 + a2 v3;  v2 = (ic2 + a2 ic1) + a3 v3;
///   ic1 = 2 v1 - ic1;  ic2 = 2 v2 - ic2   (both flushed, D-051);  y = x - k2 v1
/// with a1 = 1 / (1 + g (g + k)), a2 = g a1, a3 = g a2 and k2 a2 = 1 - det (exactly allpass,
/// D-159). Coefficients, states and arithmetic are double; only the samples between the cascade
/// and the caller are float. In float, each integrator adds an increment about g times its state
/// (g 3e-4 at 20 Hz and 192 kHz), so its rounding acted like a coefficient error and 128 sections
/// lost up to 0.5 dB of flatness (D-159). Sections from `active` up to `padded` must be identity:
/// all coefficients 0.
/// Plain C arrays (not std::array) so the AVX2 translation unit instantiates no std:: inline
/// (an AVX2-compiled COMDAT copy could be picked for baseline callers, D-050, D-058).
struct alignas(32) AllpassCascade {
    static constexpr std::size_t kMaxSections = 128;
    double a1[kMaxSections]{}, a2[kMaxSections]{}, a3[kMaxSections]{}, k2[kMaxSections]{};
    double ic1[kMaxSections]{}, ic2[kMaxSections]{};
    std::size_t active = 0; // sections that do something
    std::size_t padded = 0; // padToGroup(active)
};

/// In place, any n. Baseline and AVX2 run the sections of a group as a wavefront (lane k works
/// on sample t - k) with fill and drain steps masked, so there is no added latency (D-052). The
/// lanes are doubles: 2 per vector on SSE2 and NEON, 4 on AVX2.
void processCascade(Path path, AllpassCascade& c, float* x, std::size_t n) noexcept;

/// Bank of TPT (Zavalishin/Simper) state-variable band-passes in parallel, all fed by x:
///   v3 = x - ic2;  v1 = a1 ic1 + a2 v3;  v2 = (ic2 + a2 ic1) + a3 v3;
///   ic1 = 2 v1 - ic1;  ic2 = 2 v2 - ic2   (both flushed, D-051);  out += gain * v1
/// Unused resonators up to `padded` must have gain 0 and finite coefficients.
struct alignas(32) SvfBank {
    static constexpr std::size_t kMax = 32;
    float a1[kMax]{}, a2[kMax]{}, a3[kMax]{}, gain[kMax]{}, ic1[kMax]{}, ic2[kMax]{};
    std::size_t padded = 0; // multiple of kGroup
};

/// Writes acc[i * kGroup + j] = sum over groups g (in order) of gain * v1 of resonator g * kGroup + j,
/// for i < n. acc holds n * kGroup floats. The caller reduces the 8 partial sums in a fixed order.
void processSvfBank(Path path, SvfBank& b, const float* x, std::size_t n, float* acc) noexcept;

/// Fixed-order sum of the 8 partial sums of one sample (same on every path).
inline float reduceGroup(const float* p) noexcept {
    return ((p[0] + p[4]) + (p[2] + p[6])) + ((p[1] + p[5]) + (p[3] + p[7]));
}

namespace detail {
void cascadeScalar(AllpassCascade& c, float* x, std::size_t n) noexcept;
void cascadeBaseline(AllpassCascade& c, float* x, std::size_t n) noexcept;
void cascadeAvx2(AllpassCascade& c, float* x, std::size_t n) noexcept;
void svfBankScalar(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept;
void svfBankBaseline(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept;
void svfBankAvx2(SvfBank& b, const float* x, std::size_t n, float* acc) noexcept;
} // namespace detail

} // namespace km::dsp::simd
