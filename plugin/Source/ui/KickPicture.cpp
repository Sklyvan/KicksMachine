#include "ui/KickPicture.h"

#include "dsp/Envelope.h"
#include "engine/KeyTracking.h"
#include "engine/Macros.h"
#include "engine/ReferenceRenderer.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace km::ui {
namespace {

using engine::ParamValues;
using engine::pid::Layer;
using engine::pid::LayerSlot;

constexpr double kSampleRate = 48000.0;
constexpr double kLongestClickMs = 30.0; ///< a tok layer that lasts longer is part of the body (kicklab's limit)
constexpr int kPointsPerLine = 240;

double get(const ParamValues& v, Layer l, LayerSlot s) { return v.get(engine::pid::layer(l, s)); }
bool isOn(const ParamValues& v, Layer l) { return v.getBool(engine::pid::layer(l, LayerSlot::Enabled)); }

double endMs(const ParamValues& v, Layer l, double bpm) {
    return get(v, l, LayerSlot::AmpAttack) + 1000.0 * engine::layerHoldSeconds(v, l, bpm) + get(v, l, LayerSlot::AmpDecay);
}

/// The pitch of one layer as the voice plays it, from one time to another.
void addLine(std::vector<PitchPoint>& out, const ParamValues& v, Layer l, int note, double fromMs, double toMs) {
    if (toMs <= fromMs) return;
    const double hz = engine::layerHz(v, l, note);
    const double start = get(v, l, LayerSlot::PitchStart);
    const double time = get(v, l, LayerSlot::PitchTime);
    const auto tension = static_cast<float>(get(v, l, LayerSlot::PitchTension));
    for (int i = 0; i <= kPointsPerLine; ++i) {
        const double part = static_cast<double>(i) / kPointsPerLine;
        const double ms = fromMs + (toMs - fromMs) * part * part; // most points where the sweep is steep
        const double semitones = start * (1.0 - dsp::Envelope::shape(std::min(ms / time, 1.0), tension));
        out.push_back({ms, hz * std::exp2(semitones / 12.0), i == 0});
    }
}

} // namespace

KickPicture pictureOf(const engine::Preset& preset, int note, double bpm, std::size_t columns) {
    ParamValues v;
    engine::applyMacros(preset.macros, preset.values, v);

    KickPicture out;
    std::vector<float> samples;
    engine::ReferenceRenderer renderer;
    engine::RenderRequest request;
    request.note = note;
    request.bpm = bpm;
    request.sampleRate = kSampleRate;
    if (!renderer.render(v, request, samples) || samples.empty()) return out;
    out.lengthMs = 1000.0 * static_cast<double>(samples.size()) / kSampleRate;

    columns = std::max<std::size_t>(columns, 1);
    out.low.resize(columns);
    out.high.resize(columns);
    for (std::size_t c = 0; c < columns; ++c) {
        const std::size_t from = std::min(c * samples.size() / columns, samples.size() - 1);
        const std::size_t to = std::max((c + 1) * samples.size() / columns, from + 1);
        const auto [low, high] = std::minmax_element(samples.begin() + static_cast<std::ptrdiff_t>(from),
                                                     samples.begin() + static_cast<std::ptrdiff_t>(to));
        out.low[c] = *low;
        out.high[c] = *high;
    }

    for (const Layer l : {Layer::Tok, Layer::Tick, Layer::Noise})
        if (const double end = endMs(v, l, bpm); isOn(v, l) && end <= kLongestClickMs)
            out.tokEndMs = std::max(out.tokEndMs, end);
    out.tokEndMs = std::min(out.tokEndMs, out.lengthMs);
    out.punchEndMs = out.tokEndMs;
    if (isOn(v, Layer::Punch)) out.punchEndMs = std::clamp(endMs(v, Layer::Punch, bpm), out.tokEndMs, out.lengthMs);

    std::optional<Layer> after;
    for (const Layer l : {Layer::Rumble, Layer::Tail})
        if (isOn(v, l)) after = l;
    const bool punch = isOn(v, Layer::Punch);
    const double change = !punch ? 0.0 : after ? out.punchEndMs : out.lengthMs;
    if (punch) addLine(out.pitch, v, Layer::Punch, note, 0.0, change);
    if (after) addLine(out.pitch, v, *after, note, change, out.lengthMs);
    if (punch || after) {
        const Layer first = punch ? Layer::Punch : *after;
        out.sweepSemitones = get(v, first, LayerSlot::PitchStart);
        out.sweepMs = get(v, first, LayerSlot::PitchTime);
        out.noteHz = engine::layerHz(v, first, note);
    }
    return out;
}

} // namespace km::ui
