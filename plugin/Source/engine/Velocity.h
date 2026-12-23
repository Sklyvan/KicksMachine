#pragma once
// Velocity mapping (BRIEF 8, feature P3-ENG-001):
// - gain at playback: g = (vel / 127)^(2 * gainDepth), applied after the (cacheable) render;
// - timbre: velocity quantised into vel.buckets (2..4) buckets; each bucket renders with a drive
//   offset of kTimbreDriveRangeDb * timbreDepth * (q - 1), q = (bucket + 1) / buckets.
// Velocities inside one bucket therefore share one rendered timbre buffer, which keeps the render
// cache small (the cache key holds the bucket only when the quantised timbreDepth > 0).
// All functions are real-time safe.

#include "dsp/Realtime.h"
#include "engine/ParamRegistry.h"
#include "engine/ParamValues.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

inline constexpr float kTimbreDriveRangeDb = 18.0f;

/// Bucket 0..buckets-1 for a MIDI velocity (values outside 1..127 are clamped).
inline int velocityBucket(int velocity, int buckets) noexcept KM_REALTIME {
    buckets = std::clamp(buckets, 1, 16);
    const int v = std::clamp(velocity, 1, 127);
    return std::min(buckets - 1, ((v - 1) * buckets) / 127);
}

/// Playback gain for a velocity.
inline float velocityGain(int velocity, float gainDepth) noexcept KM_REALTIME {
    const double v = static_cast<double>(std::clamp(velocity, 1, 127)) / 127.0;
    return static_cast<float>(std::pow(v, 2.0 * static_cast<double>(std::clamp(gainDepth, 0.0f, 1.0f))));
}

/// Drive offset in dB for a timbre bucket (0 at the top bucket, negative below).
inline float timbreDriveOffsetDb(int bucket, int buckets, float timbreDepth) noexcept KM_REALTIME {
    if (timbreDepth <= 0.0f || buckets < 1) return 0.0f;
    const float q = static_cast<float>(std::clamp(bucket, 0, buckets - 1) + 1) / static_cast<float>(buckets);
    const float off = kTimbreDriveRangeDb * timbreDepth * (q - 1.0f);
    return off == 0.0f ? 0.0f : off;
}

/// Decided on the depth the voice renders, i.e. quantised to its display step (D-069): a depth that
/// rounds to 0 changes no sample, so it puts no bucket in the key.
inline bool velocityAffectsTimbre(const ParamValues& v) noexcept KM_REALTIME {
    const ParamSpec* spec = ParamRegistry::instance().find(pid::kVelTimbreDepth);
    return spec != nullptr && quantise(*spec, v.get(pid::kVelTimbreDepth)) > 0.0f;
}

} // namespace km::engine
