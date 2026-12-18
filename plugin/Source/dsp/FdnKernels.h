#pragma once
// FDN kernel: the 8 delay lines of FdnCore processed as one logical 8-wide vector, on the scalar,
// baseline (SSE2 / NEON, 2 x 4 lanes) or AVX2 (1 x 8 lanes) path. BRIEF 6.3, DECISIONS D-050,
// D-070. Used by: FdnCore (FdnReverb, DistortedReverb).
//
// Per sample, for lines i = 0..7 (every step is an 8-wide vector operation except the gather):
//   d_i   = delay_i + depth_i * lfoSin_i                (quadrature LFO, rotated every sample)
//   r_i   = first-order Thiran allpass read of line i at d_i (fraction in [0.5, 1.5): unity
//           magnitude, so the modulation adds no loss and the RT60 stays exact, D-070)
//   y     = sum_i outGain_i r_i                         (fixed reduction order)
//   u_i   = b0_i r_i + z_i;  z_i = flush(b1_i r_i + a1_i u_i)
//                                                       (per-line decay gain and damping shelf)
//   s_i   = FeedbackShaper<shape>(u_i, drive)           (Linear unless DistortedReverb)
//   w     = flush(M s + inGain x)                       (M: Hadamard / sqrt 8 or Householder)
// The delay memory is interleaved (frame t holds the 8 lines' samples for time t), so the write is
// one aligned 8-float store. Every path runs the same float operations in the same order, so the
// paths agree bit for bit.
//
// Parameter ramp (D-087): while rampLeft > 0 a second instantiation also moves b0, b1, a1, depth
// and drive linearly to their targets every sample (invDrive = 1 / drive exactly, so the shaper
// stays passive), and crossfades the loop shaper from prevShape to shape: s = f_new + w (f_old -
// f_new), w from 1 to 0, a convex blend of two passive shapes, so still passive. Linear
// interpolation keeps every damping shelf's DC and Nyquist gains (its extremes) between their end
// values, so the loop gain never exceeds the larger of the two settings during the ramp.

#include "dsp/FeedbackShaper.h"
#include "dsp/Realtime.h"
#include "dsp/Simd.h"

#include <cstddef>
#include <cstdint>

namespace km::dsp::simd {

enum class FdnMatrix : std::uint8_t { Hadamard = 0, Householder = 1 };

struct alignas(32) FdnFrame {
    float v[8];
};

struct alignas(32) FdnState {
    static constexpr std::size_t kLines = 8;
    alignas(32) float delay[kLines]{};   // mean read delay in samples (>= 3 + depth)
    alignas(32) float depth[kLines]{};   // modulation depth in samples
    alignas(32) float lfoCos[kLines]{};  // LFO phasor
    alignas(32) float lfoSin[kLines]{};
    alignas(32) float rotCos[kLines]{};  // per-sample rotation
    alignas(32) float rotSin[kLines]{};
    alignas(32) float b0[kLines]{};      // damping shelf (ReverbDamping.h), decay gain included
    alignas(32) float b1[kLines]{};
    alignas(32) float a1[kLines]{};
    alignas(32) float z[kLines]{};       // damping state (transposed direct form II)
    alignas(32) float ap[kLines]{};      // Thiran interpolator state (previous read)
    alignas(32) float inGain[kLines]{};
    alignas(32) float outGain[kLines]{};
    // Parameter ramp (D-087): targets of b0, b1, a1, depth and drive, and per-sample increments
    // that reach them after rampLeft more samples (the owner sets both). At the end of the ramp the
    // kernel snaps every value to its target and ends the loop-shape crossfade.
    alignas(32) float b0Target[kLines]{};
    alignas(32) float b1Target[kLines]{};
    alignas(32) float a1Target[kLines]{};
    alignas(32) float depthTarget[kLines]{};
    alignas(32) float b0Step[kLines]{};
    alignas(32) float b1Step[kLines]{};
    alignas(32) float a1Step[kLines]{};
    alignas(32) float depthStep[kLines]{};
    // No pointer to the delay memory: the owner passes it on every call, so copying the owner
    // (state and memory together) gives an independent network.
    std::size_t mask = 0;     // ring frames - 1 (a power of two minus one)
    std::size_t pos = 0;      // next frame to write
    std::uint32_t tick = 0;   // sample counter: LFO renormalisation on a fixed grid
    std::uint32_t rampLeft = 0; // samples left in the parameter ramp (0: values are at their targets)
    FdnMatrix matrix = FdnMatrix::Hadamard;
    LoopShape shape = LoopShape::Linear;
    LoopShape prevShape = LoopShape::Linear; // crossfaded out while prevWeight > 0
    float drive = 1.0f;
    float invDrive = 1.0f;
    float driveTarget = 1.0f;
    float driveStep = 0.0f;
    float prevWeight = 0.0f;     // weight of prevShape in the loop shaper, ramps to 0
    float prevWeightStep = 0.0f;
};

/// out[i] = FDN output for in[i]; out may alias in. `ring` holds s.mask + 1 frames. Any n.
void processFdn(Path path, FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME;

namespace detail {
void fdnScalar(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME;
void fdnBaseline(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME;
void fdnAvx2(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept KM_REALTIME;
} // namespace detail

} // namespace km::dsp::simd
