#include "ui/KickPicture.h"

#include "dsp/Envelope.h"
#include "engine/KeyTracking.h"
#include "engine/KickVoice.h"
#include "engine/Macros.h"
#include "engine/ReferenceRenderer.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace km::ui {
namespace {

using engine::ParamValues;
using engine::pid::Layer;
using engine::pid::LayerSlot;
using engine::pid::RetrigSlot;

constexpr double kSampleRate = 48000.0;
constexpr double kLongestClickMs = 30.0; ///< a tok layer that lasts longer is part of the body (kicklab's limit)
constexpr int kPointsPerLine = 240;

double get(const ParamValues& v, Layer l, LayerSlot s) { return v.get(engine::pid::layer(l, s)); }
bool isOn(const ParamValues& v, Layer l) { return v.getBool(engine::pid::layer(l, LayerSlot::Enabled)); }

double endMs(const ParamValues& v, Layer l, double bpm) {
    return get(v, l, LayerSlot::AmpAttack) + 1000.0 * engine::layerHoldSeconds(v, l, bpm) + get(v, l, LayerSlot::AmpDecay);
}

/// When the last hit of the punch starts.
double lastHitMs(const ParamValues& v, double bpm) {
    if (!v.getBool(engine::pid::retrig(RetrigSlot::Enabled))) return 0.0;
    const int hits = std::clamp(v.getInt(engine::pid::retrig(RetrigSlot::Count)), 1, engine::KickVoice::kMaxRetriggers);
    return 1000.0 * hits * engine::beatsToSeconds(v.get(engine::pid::retrig(RetrigSlot::OffsetBeats)), bpm);
}

/// The pitch of one layer as the voice plays it, from the start of the kick to `toMs`.
PitchLine lineOf(const ParamValues& v, Layer l, int note, double toMs) {
    PitchLine out;
    out.noteHz = engine::layerHz(v, l, note);
    out.sweepSemitones = get(v, l, LayerSlot::PitchStart);
    out.sweepMs = get(v, l, LayerSlot::PitchTime);
    const auto tension = static_cast<float>(get(v, l, LayerSlot::PitchTension));
    for (int i = 0; i <= kPointsPerLine; ++i) {
        const double part = static_cast<double>(i) / kPointsPerLine;
        const double ms = toMs * part * part; // most points where the sweep is steep
        const double semitones = out.sweepSemitones * (1.0 - dsp::Envelope::shape(std::min(ms / out.sweepMs, 1.0), tension));
        out.points.push_back({ms, out.noteHz * std::exp2(semitones / 12.0)});
    }
    return out;
}

/// Whether two lines over the same times are ever more than a tenth of a semitone apart.
bool differ(const PitchLine& a, const PitchLine& b) {
    for (std::size_t i = 0; i < a.points.size(); ++i)
        if (std::abs(12.0 * std::log2(a.points[i].hz / b.points[i].hz)) > 0.1) return true;
    return false;
}

} // namespace

KickPicture pictureOf(const ParamValues& v, int note, double bpm, std::size_t columns, const float* samples, std::size_t frames,
                      double sampleRate) {
    KickPicture out;
    if (frames == 0) return out;
    out.note = note;
    out.lengthMs = 1000.0 * static_cast<double>(frames) / sampleRate;

    columns = std::max<std::size_t>(columns, 1);
    out.low.resize(columns);
    out.high.resize(columns);
    for (std::size_t c = 0; c < columns; ++c) {
        const std::size_t from = std::min(c * frames / columns, frames - 1);
        const std::size_t to = std::max((c + 1) * frames / columns, from + 1);
        const auto [low, high] = std::minmax_element(samples + from, samples + to);
        out.low[c] = *low;
        out.high[c] = *high;
    }

    for (const Layer l : {Layer::Tok, Layer::Tick, Layer::Noise})
        if (const double end = endMs(v, l, bpm); isOn(v, l) && end <= kLongestClickMs)
            out.tokEndMs = std::max(out.tokEndMs, end);
    out.tokEndMs = std::min(out.tokEndMs, out.lengthMs);
    out.punchEndMs = out.tokEndMs;
    double hitEndMs = out.tokEndMs; // of the first hit of the punch, over which its pitch line runs
    if (isOn(v, Layer::Punch)) {
        const double end = endMs(v, Layer::Punch, bpm);
        hitEndMs = std::clamp(end, out.tokEndMs, out.lengthMs);
        out.punchEndMs = std::clamp(end + lastHitMs(v, bpm), out.tokEndMs, out.lengthMs);
    }

    for (const Layer l : {Layer::Tail, Layer::Punch, Layer::Rumble}) {
        if (!isOn(v, l)) continue;
        out.pitch.push_back(lineOf(v, l, note, out.lengthMs));
        if (l == Layer::Tail && isOn(v, Layer::Punch) && hitEndMs > 0.0)
            if (auto punch = lineOf(v, Layer::Punch, note, hitEndMs); differ(punch, lineOf(v, l, note, hitEndMs)))
                out.pitch.push_back(std::move(punch));
        break;
    }
    return out;
}

KickPicture pictureOf(const ParamValues& effective, int note, double bpm, std::size_t columns) {
    std::vector<float> samples;
    engine::ReferenceRenderer renderer;
    engine::RenderRequest request;
    request.note = note;
    request.bpm = bpm;
    request.sampleRate = kSampleRate;
    if (!renderer.render(effective, request, samples)) return {};
    return pictureOf(effective, note, bpm, columns, samples.data(), samples.size(), kSampleRate);
}

KickPicture pictureOf(const engine::Preset& preset, int note, double bpm, std::size_t columns) {
    ParamValues v;
    engine::applyMacros(preset.macros, preset.values, v);
    return pictureOf(v, note, bpm, columns);
}

} // namespace km::ui
