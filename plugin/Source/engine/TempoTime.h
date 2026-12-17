#pragma once
// Tempo-relative lengths (BRIEF 4 downtempo row, feature P3-DSP-024). Layer holds, lanes and the
// punch retrigger can be given in beats; they resolve against the host tempo at note-on. The render
// cache key carries the tempo only when usesTempo() is true. Real-time safe.

#include "dsp/Realtime.h"
#include "engine/ParamValues.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace km::engine {

inline constexpr double kMinBpm = 20.0;
inline constexpr double kMaxBpm = 999.0;

inline double clampBpm(double bpm) noexcept KM_REALTIME { return std::clamp(bpm == bpm ? bpm : 120.0, kMinBpm, kMaxBpm); }

/// Tempo resolution of the render cache key: 1/1000 BPM. The voice renders with exactly this value
/// (KickVoice::setTempo) and the key hashes exactly this value (makeRenderKey), so two tempi that
/// share a key always render bit-identically (review finding 1, D-066 update).
inline constexpr double kBpmResolution = 1000.0;

inline double quantiseBpm(double bpm) noexcept KM_REALTIME {
    return static_cast<double>(std::llround(clampBpm(bpm) * kBpmResolution)) / kBpmResolution;
}

/// Integer key word for a tempo (mBPM).
inline std::int64_t bpmKeyWord(double bpm) noexcept KM_REALTIME { return std::llround(clampBpm(bpm) * kBpmResolution); }

inline double beatsToSeconds(double beats, double bpm) noexcept KM_REALTIME { return beats * 60.0 / clampBpm(bpm); }

/// True when a layer's hold is given in beats.
inline bool layerInBeats(const ParamValues& v, pid::Layer l) noexcept KM_REALTIME {
    return v.getInt(pid::layer(l, pid::LayerSlot::LengthMode)) == 1;
}

/// Hold time of a layer in seconds (ms or beats per its length mode).
inline double layerHoldSeconds(const ParamValues& v, pid::Layer l, double bpm) noexcept KM_REALTIME {
    using S = pid::LayerSlot;
    if (layerInBeats(v, l)) return beatsToSeconds(v.get(pid::layer(l, S::AmpHoldBeats)), bpm);
    return 0.001 * static_cast<double>(v.get(pid::layer(l, S::AmpHold)));
}

inline bool laneInBeats(const ParamValues& v, std::uint32_t lane) noexcept KM_REALTIME {
    return v.getInt(pid::lane(lane, pid::LaneSlot::SyncMode)) == 1;
}

/// Lane length in seconds (0 to 2 s, or 0 to 4 beats).
inline double laneLengthSeconds(const ParamValues& v, std::uint32_t lane, double bpm) noexcept KM_REALTIME {
    if (laneInBeats(v, lane)) return beatsToSeconds(v.get(pid::lane(lane, pid::LaneSlot::LengthBeats)), bpm);
    return 0.001 * static_cast<double>(v.get(pid::lane(lane, pid::LaneSlot::LengthMs)));
}

/// True when the rendered kick depends on the tempo: an enabled lane synced to beats, an enabled
/// layer whose hold is in beats, or the punch retrigger (its offset is always in beats).
inline bool usesTempo(const ParamValues& v) noexcept KM_REALTIME {
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
        if (v.getBool(pid::lane(i, pid::LaneSlot::Enabled)) && laneInBeats(v, i)) return true;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) {
        const auto layer = static_cast<pid::Layer>(l);
        if (v.getBool(pid::layer(layer, pid::LayerSlot::Enabled)) && layerInBeats(v, layer)) return true;
    }
    return v.getBool(pid::retrig(pid::RetrigSlot::Enabled));
}

} // namespace km::engine
