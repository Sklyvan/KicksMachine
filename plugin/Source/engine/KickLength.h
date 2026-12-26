#pragma once
// How long the kick of a state is, known without starting a note (P4-CCH-010): voice.length, extended by
// layers held in beats and by punch retriggers. It is KickVoice::lengthSamples() of every note with these
// values, for the length does not depend on the pitch (D-080). test_prewarm.cpp holds the two together.

#include "engine/KickVoice.h"
#include "engine/ParamIds.h"
#include "engine/ParamValues.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace km::engine {

/// v: on its display steps, as the voice reads it.
inline std::int64_t kickLengthSamples(const ParamValues& v, double hostBpm, double sampleRate) noexcept {
    const double bpm = quantiseBpm(hostBpm);
    const auto on = [&v](pid::Layer l) { return v.getBool(pid::layer(l, pid::LayerSlot::Enabled)); };
    const auto end = [&v, bpm](pid::Layer l) {
        return 0.001 * (v.get(pid::layer(l, pid::LayerSlot::AmpAttack)) + v.get(pid::layer(l, pid::LayerSlot::AmpDecay))) +
               layerHoldSeconds(v, l, bpm);
    };
    double seconds = v.get(pid::kVoiceLengthSec);
    const auto extend = [&](pid::Layer l) {
        if (on(l) && layerInBeats(v, l)) seconds = std::max(seconds, end(l));
    };
    for (std::uint32_t i = 0; i < pid::kNumOscLayers; ++i) extend(static_cast<pid::Layer>(i));
    extend(pid::Layer::Noise);
    if (on(pid::Layer::Punch) && v.getBool(pid::retrig(pid::RetrigSlot::Enabled))) {
        const int hits = std::clamp(v.getInt(pid::retrig(pid::RetrigSlot::Count)), 1, KickVoice::kMaxRetriggers);
        const double step = beatsToSeconds(v.get(pid::retrig(pid::RetrigSlot::OffsetBeats)), bpm);
        const auto last = std::llround(static_cast<double>(hits) * step * sampleRate);
        seconds = std::max(seconds, static_cast<double>(last) / sampleRate + end(pid::Layer::Punch));
    }
    return std::llround(seconds * sampleRate);
}

} // namespace km::engine
