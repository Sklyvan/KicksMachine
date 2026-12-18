// Review finding 2: the KickVoice bus clipper must run oversampled (NonlinearStage) like every other
// nonlinear block (BRIEF 6.2), with the live renderer switching to 8x above +3 dB drive (D-018).
// A sustained 2637 Hz sine (tick layer, fixed note 100) is driven into the clipper; aliased tones
// (odd harmonics folded back below Nyquist) are measured with a Hann-windowed single-bin DFT.
// Tagged [sweep]: runs in the ctest label "aliasing".
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;

std::vector<float> renderTone(float driveDb, km::dsp::RenderQuality q) {
    ParamValues v;
    for (auto l : {Layer::Tok, Layer::Punch, Layer::Tail, Layer::Rumble}) v.set(pid::layer(l, LayerSlot::Enabled), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(Layer::Tick, LayerSlot::FixedNote), 100.0f);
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

/// Worst aliased tone in dBFS: odd harmonics above Nyquist, folded back.
double worstAliasDb(const std::vector<float>& x) {
    const double f0 = 440.0 * std::exp2((100.0 - 69.0) / 12.0);
    double worst = -300.0;
    for (int h = 11; h <= 61; h += 2) {
        double f = std::fmod(h * f0, kSr);
        if (f > kSr / 2) f = kSr - f;
        if (h * f0 < kSr / 2) continue; // a real harmonic, not an alias
        worst = std::max(worst, toneDb(x, 24000, 48000, f));
    }
    return worst;
}
} // namespace

TEST_CASE("voice bus clipper aliasing stays below the live and reference gates", "[voice][sweep]") {
    using km::dsp::RenderQuality;
    for (float drive : {6.0f, 18.0f, 36.0f}) {
        INFO("drive +" << drive << " dB");
        const auto liveTone = renderTone(drive, RenderQuality::Live);
        const auto refTone = renderTone(drive, RenderQuality::Reference);
        const double f0 = 440.0 * std::exp2((100.0 - 69.0) / 12.0);
        // Harness sanity: the clipped tone sounds through the whole analysis window.
        CHECK(toneDb(liveTone, 24000, 48000, f0) > -6.0);
        CHECK(toneDb(refTone, 24000, 48000, f0) > -6.0);
        const double live = worstAliasDb(liveTone);
        const double ref = worstAliasDb(refTone);
        INFO("live " << live << " dBFS, reference " << ref << " dBFS");
        CHECK(live < -60.0);
        CHECK(ref < -80.0);
    }
}

TEST_CASE("live quality switches the bus clipper to 8x above +3 dB drive", "[voice]") {
    using km::dsp::RenderQuality;
    ParamValues v;
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, RenderQuality::Live);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 3.0f);
    voice->setParams(v);
    voice->noteOn(41, 127);
    CHECK(voice->clipOversampling() == 4);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 3.5f);
    voice->setParams(v);
    voice->noteOn(41, 127);
    CHECK(voice->clipOversampling() == 8);

    auto ref = std::make_unique<KickVoice>();
    ref->prepare(kSr, 512, RenderQuality::Reference);
    ref->setParams(v);
    ref->noteOn(41, 127);
    CHECK(ref->clipOversampling() == 8);
}
