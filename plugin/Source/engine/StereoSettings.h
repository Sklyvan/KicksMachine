#pragma once
// The settings of the width stage in a parameter state (docs/contracts/stereo-width.md), and the stage over a
// finished mono kick, for files. The engine and render_cli read the same function.

#include "dsp/StereoWidth.h"
#include "engine/ParamIds.h"
#include "engine/ParamRegistry.h"
#include "engine/ParamValues.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// Values at their display step. The side starts above the higher of the widener's own edge and mono below.
inline dsp::StereoWidth::Settings stereoSettings(const ParamValues& effective) noexcept KM_REALTIME {
    const auto step = [&](pid::Fx fx, std::uint32_t slot) noexcept KM_REALTIME {
        const ParamId id = pid::fx(fx, slot);
        const ParamSpec* spec = ParamRegistry::instance().find(id);
        return spec != nullptr ? quantise(*spec, effective.get(id)) : 0.0f;
    };
    dsp::StereoWidth::Settings s;
    s.width = step(pid::Fx::Widener, pid::kFxEnabled) >= 0.5f ? step(pid::Fx::Widener, pid::kWidenerWidth) : 1.0f;
    s.freqHz = step(pid::Fx::Widener, pid::kWidenerFreq);
    s.bypassHz = step(pid::Fx::Widener, pid::kWidenerLowBypass);
    if (step(pid::Fx::MonoBelow, pid::kFxEnabled) >= 0.5f)
        s.bypassHz = std::max(s.bypassHz, step(pid::Fx::MonoBelow, pid::kMonoBelowFreq));
    return s;
}

/// Left and right, interleaved, as many frames as the mono kick has. ceiling: linear. Not for the audio thread.
inline std::vector<float> widened(const std::vector<float>& mono, const ParamValues& effective, double sampleRate,
                                  int lookahead, float ceiling) {
    const dsp::ScopedNoDenormals noDenormals; // as in the engine
    dsp::StereoWidth stage;
    stage.prepare(sampleRate, lookahead, ceiling);
    stage.begin(stereoSettings(effective));
    const auto ahead = static_cast<std::size_t>(lookahead);
    // What runs ahead of the first sample: the stage hears it against zeros.
    std::vector<float> early(mono);
    early.resize(mono.size() + ahead, 0.0f);
    std::vector<float> mid(ahead, 0.0f), out(2 * mono.size());
    mid.insert(mid.end(), mono.begin(), mono.end());
    std::vector<float> left(mid.size()), right(mid.size());
    stage.process(early.data(), mid.data(), left.data(), right.data(), mid.size());
    for (std::size_t i = 0; i < mono.size(); ++i) {
        out[2 * i] = left[ahead + i];
        out[2 * i + 1] = right[ahead + i];
    }
    return out;
}

} // namespace km::engine
