// Voice aliasing against the existing limits across the whole bus drive range (PR #5 review):
// the limits are those of test_voice_aliasing.cpp and of the D-017 sweep: aliased energy below
// -60 dBFS for the live renderer and below -80 dBFS for the reference renderer. The drive goes
// from 0 to the registry maximum in +3 dB steps (so every normal drive of 6 dB gets its +3 dB
// neighbour: 9 dB), and the points around the +3 dB switch of the live 4x / 8x clipper are added.
// A sustained 2637 Hz sine (tick layer, fixed note 100) is driven into the clipper; aliased tones
// (odd harmonics folded back below Nyquist) are measured with a Hann-windowed single-bin DFT.
// Tagged [sweep]: runs in the ctest label "aliasing". The limits are never relaxed here: a point
// over a limit is a finding about the voice, reported with its numbers.
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;
using km::dsp::RenderQuality;

namespace {
constexpr double kSr = 48000.0;
constexpr double kLiveLimitDb = -60.0;
constexpr double kReferenceLimitDb = -80.0;
constexpr int kTickNote = 100;

std::vector<float> renderTone(float driveDb, RenderQuality q) {
    ParamValues v;
    for (auto l : {Layer::Tok, Layer::Punch, Layer::Tail, Layer::Rumble}) v.set(pid::layer(l, LayerSlot::Enabled), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::FixedNote), static_cast<float>(kTickNote));
    v.set(pid::layer(Layer::Tick, LayerSlot::KeyTrack), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::Level), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::AmpHold), 4000.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), 0.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    voice->setParams(v);
    voice->noteOn(60, 127);
    std::vector<float> x(72000);
    voice->processTimbre(x.data(), x.size());
    return x;
}

double toneDb(const std::vector<float>& x, std::size_t off, std::size_t n, double f) {
    double re = 0.0, im = 0.0, ws = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
        const double ph = 2.0 * std::numbers::pi * f * static_cast<double>(i) / kSr;
        re += w * x[off + i] * std::cos(ph);
        im += w * x[off + i] * std::sin(ph);
        ws += w;
    }
    return 20.0 * std::log10(2.0 * std::sqrt(re * re + im * im) / ws + 1e-30);
}

double fundamentalHz() { return 440.0 * std::exp2((static_cast<double>(kTickNote) - 69.0) / 12.0); }

/// Worst aliased tone in dBFS: odd harmonics above Nyquist, folded back.
double worstAliasDb(const std::vector<float>& x) {
    const double f0 = fundamentalHz();
    double worst = -300.0;
    for (int h = 11; h <= 61; h += 2) {
        if (h * f0 < kSr / 2) continue; // a real harmonic, not an alias
        double f = std::fmod(h * f0, kSr);
        if (f > kSr / 2) f = kSr - f;
        worst = std::max(worst, toneDb(x, 24000, 48000, f));
    }
    return worst;
}
} // namespace

TEST_CASE("voice bus clipper aliasing over the drive range in +3 dB steps stays inside the limits",
          "[voice][sweep][aliasing]") {
    std::vector<float> drives;
    for (float d = 0.0f; d <= 36.0f; d += 3.0f) drives.push_back(d); // includes the default 6 dB + 3 = 9 dB
    for (float d : {2.99f, 3.0f, 3.01f}) drives.push_back(d);        // the live 4x / 8x switch
    std::sort(drives.begin(), drives.end());

    for (float drive : drives) {
        INFO("drive +" << drive << " dB");
        const auto liveTone = renderTone(drive, RenderQuality::Live);
        const auto refTone = renderTone(drive, RenderQuality::Reference);
        // Harness sanity: the clipped tone sounds through the whole analysis window.
        CHECK(toneDb(liveTone, 24000, 48000, fundamentalHz()) > -6.0);
        CHECK(toneDb(refTone, 24000, 48000, fundamentalHz()) > -6.0);
        const double live = worstAliasDb(liveTone);
        const double ref = worstAliasDb(refTone);
        INFO("live " << live << " dBFS (limit " << kLiveLimitDb << "), reference " << ref << " dBFS (limit "
                     << kReferenceLimitDb << ")");
        CHECK(live < kLiveLimitDb);
        CHECK(ref < kReferenceLimitDb);
    }
}
