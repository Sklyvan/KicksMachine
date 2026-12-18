// The live 4x / 8x choice of the bus clipper must follow the level the clipper really sees (PR #5
// DSP review round 1, finding 2). Oscillator layers reach +12 dB each and add, so the bus peak can
// be 20 dB or more above full scale, while the voice used to judge the clipper on its drive alone
// (full-scale input). Measured at drive +3.00 dB (4x then): 3 layers at +12 dB read -54.7 dBFS of
// aliased energy below 20 kHz, 5 layers at +6 dB -54.4, 2 layers at +12 dB -58.2, against the
// -60 dBFS live gate (8x: -78 to -95).
// The sweep (sine layers only, see the second test for the other waveforms): 1 to 5 sine layers (all on one fixed note, started at the peak so they add coherently,
// the worst case of the bus peak bound) at levels from -12 to +12 dB, five notes whose harmonics
// fold back into the audible band, bus drive 0, 1.5 and 3 dB; aliased tones below 20 kHz, measured
// like test_voice_aliasing.cpp. Every point, whatever factor the voice picked, must stay under the
// gate. Tagged [sweep]: runs in the ctest label "aliasing".
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;
using km::dsp::RenderQuality;

namespace {
constexpr double kSr = 48000.0;
constexpr double kLiveGateDb = -60.0;
constexpr double kBandHz = 20000.0;

constexpr Layer kOscLayers[] = {Layer::Tick, Layer::Tok, Layer::Punch, Layer::Tail, Layer::Rumble};

struct Rendered {
    std::vector<float> x;
    int factor = 0;
};

Rendered render(int layers, float levelDb, float driveDb, int note, int waveform = 0) {
    ParamValues v;
    for (int i = 0; i < 5; ++i) {
        const Layer l = kOscLayers[i];
        const bool on = i < layers;
        v.set(pid::layer(l, LayerSlot::Enabled), on ? 1.0f : 0.0f);
        v.set(pid::layer(l, LayerSlot::Waveform), static_cast<float>(waveform));
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.25f);
        v.set(pid::layer(l, LayerSlot::FixedNote), static_cast<float>(note));
        v.set(pid::layer(l, LayerSlot::KeyTrack), 0.0f);
        v.set(pid::layer(l, LayerSlot::Octave), 0.0f);
        v.set(pid::layer(l, LayerSlot::PitchStart), 0.0f);
        v.set(pid::layer(l, LayerSlot::Level), levelDb);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpHold), 4000.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), 0.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, RenderQuality::Live);
    voice->setParams(v);
    voice->noteOn(60, 127);
    Rendered r;
    r.factor = voice->clipOversampling();
    r.x.resize(72000);
    voice->processTimbre(r.x.data(), r.x.size());
    return r;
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

/// Worst aliased tone below 20 kHz: odd harmonics above Nyquist, folded back.
double worstAliasDb(const std::vector<float>& x, double f0) {
    double worst = -300.0;
    for (int h = 3; h <= 99; h += 2) {
        if (h * f0 < kSr / 2) continue; // a real harmonic, not an alias
        double f = std::fmod(h * f0, kSr);
        if (f > kSr / 2) f = kSr - f;
        if (f > kBandHz) continue; // above the audible band (the decimator's transition band)
        worst = std::max(worst, toneDb(x, 24000, 48000, f));
    }
    return worst;
}

/// Worst aliased tone below 20 kHz for a layer with all harmonics (saw, square, triangle): every
/// harmonic above Nyquist folded back, skipping folds that land within 30 Hz of a real harmonic.
double worstAliasAllDb(const std::vector<float>& x, double f0) {
    double worst = -300.0;
    for (int h = 2; h * f0 <= 6.0 * kSr; ++h) {
        if (h * f0 < kSr / 2) continue;
        double f = std::fmod(h * f0, kSr);
        if (f > kSr / 2) f = kSr - f;
        if (f > kBandHz || f < 40.0) continue;
        const double nearest = std::round(f / f0) * f0;
        if (std::abs(f - nearest) < 30.0 && nearest < kSr / 2) continue;
        worst = std::max(worst, toneDb(x, 24000, 48000, f));
    }
    return worst;
}
} // namespace

TEST_CASE("the live clipper stays under the aliasing gate for every layer count and level", "[voice][sweep][stacked]") {
    double worst = -300.0;
    std::string worstAt;
    int at4x = 0, at8x = 0;
    for (int note : {100, 112, 117, 118, 119}) {
        const double f0 = 440.0 * std::exp2((note - 69.0) / 12.0);
        for (int layers : {1, 2, 3, 5}) {
            for (float level : {-12.0f, -6.0f, 0.0f, 6.0f, 12.0f}) {
                for (float drive : {0.0f, 1.5f, 3.0f}) {
                    const Rendered r = render(layers, level, drive, note);
                    const double a = worstAliasDb(r.x, f0);
                    (r.factor == 4 ? at4x : at8x)++;
                    const std::string where = "note " + std::to_string(note) + " layers " + std::to_string(layers) +
                                              " level " + std::to_string(level) + " dB drive " + std::to_string(drive) +
                                              " dB: " + std::to_string(r.factor) + "x, " + std::to_string(a) + " dBFS";
                    INFO(where);
                    CHECK(a < kLiveGateDb);
                    if (a > worst) {
                        worst = a;
                        worstAt = where;
                    }
                }
            }
        }
    }
    INFO("worst " << worstAt);
    CHECK(worst < kLiveGateDb);
    CHECK(at4x > 0); // both regimes are exercised
    CHECK(at8x > 0);
}

TEST_CASE("the 4x / 8x choice counts the bus peak, calibrated so the default kick still switches at +3 dB",
          "[voice][stacked]") {
    auto factorOf = [](int layers, float levelDb, float driveDb, RenderQuality* verdict = nullptr) {
        ParamValues v;
        for (int i = 0; i < 5; ++i) {
            v.set(pid::layer(kOscLayers[i], LayerSlot::Enabled), i < layers ? 1.0f : 0.0f);
            v.set(pid::layer(kOscLayers[i], LayerSlot::Level), levelDb);
        }
        v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, RenderQuality::Live);
        voice->setParams(v);
        voice->noteOn(60, 127);
        if (verdict) *verdict = voice->clipLiveQuality();
        return voice->clipOversampling();
    };
    RenderQuality verdict{};
    // One layer at 0 dB and two at -6 dB (peak 1.0 and 1.0): the old rule, 4x up to +3 dB.
    CHECK(factorOf(1, 0.0f, 3.0f, &verdict) == 4);
    CHECK(verdict == RenderQuality::Live);
    CHECK(factorOf(1, 0.0f, 3.01f, &verdict) == 8);
    CHECK(verdict == RenderQuality::LiveHq);
    // A peak above the allowance (2.0: +6 dB) counts in units of it: two layers at 0 dB sum to 2.0
    // (4x up to +3 dB), three at 0 dB (3.0, level 1.5 > +3 dB) switch even at 0 dB of drive.
    CHECK(factorOf(2, 0.0f, 3.0f) == 4);
    CHECK(factorOf(3, 0.0f, 0.0f) == 8);
    CHECK(factorOf(3, 0.0f, 3.0f, &verdict) == 8);
    CHECK(verdict == RenderQuality::LiveHq);
    CHECK(factorOf(2, 12.0f, 0.0f, &verdict) == 8); // peak 7.96
    CHECK(verdict == RenderQuality::LiveHq);
    CHECK(factorOf(5, 12.0f, 0.0f) == 8);
    CHECK(factorOf(5, -12.0f, 3.0f) == 4); // peak 1.25
}

TEST_CASE("saw, square and triangle layers up to 2 kHz stay under the live aliasing gate",
          "[voice][sweep][stacked]") {
    // Rich layers are gated up to 2 kHz only. Above it their content between 20 and 24 kHz images
    // through the oversampler's half-band transition band into the clipper (square +6 dB from 3.2
    // kHz reads -41.5 dBFS, 4x and 8x alike): BLOCKERS "rich layers at high notes", not the 4x / 8x
    // rule. Measured worst up to 2 kHz at drive +3 dB: -68.9 dBFS (square at +6 dB, 500 Hz to 2 kHz).
    double worst = -300.0;
    std::string worstAt;
    for (int waveform : {1, 2, 3}) { // triangle, saw, square
        for (int note : {60, 72, 84, 90, 95}) {
            const double f0 = 440.0 * std::exp2((note - 69.0) / 12.0);
            for (float level : {0.0f, 6.0f}) {
                const Rendered r = render(1, level, 3.0f, note, waveform);
                const double a = worstAliasAllDb(r.x, f0);
                const std::string where = "waveform " + std::to_string(waveform) + " note " + std::to_string(note) +
                                          " level " + std::to_string(level) + " dB: " + std::to_string(r.factor) + "x, " +
                                          std::to_string(a) + " dBFS";
                INFO(where);
                CHECK(a < kLiveGateDb);
                if (a > worst) {
                    worst = a;
                    worstAt = where;
                }
            }
        }
    }
    INFO("worst " << worstAt);
    CHECK(worst < kLiveGateDb);
}
