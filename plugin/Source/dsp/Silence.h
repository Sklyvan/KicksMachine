#pragma once
// Silence detection for voice end and idle skipping. DECISIONS D-051 (correction): the float
// denormal flush leaves feedback tails on a tiny limit cycle (about 5e-27 to 3e-26), not on exact
// zero, so "silent" must be a threshold test, never `== 0`. Inside the disperser's double cascade
// the states rest lower, near 1e-36 to 5e-35, but its output is flushed again in float and reads
// exact zero once the tail is down there (D-175).

#include <cmath>
#include <cstddef>

namespace km::dsp {

/// -160 dBFS: below the 24-bit LSB (6e-8) and far above the limit cycle of feedback tails.
inline constexpr float kSilenceThreshold = 1.0e-8f;

/// True when every sample of x has magnitude below threshold (NaN counts as not silent).
inline bool isSilent(const float* x, std::size_t n, float threshold = kSilenceThreshold) noexcept {
    for (std::size_t i = 0; i < n; ++i)
        if (!(std::abs(x[i]) < threshold)) return false;
    return true;
}

} // namespace km::dsp
