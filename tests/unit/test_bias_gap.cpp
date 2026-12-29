// P4-ENG-003, D-645, D-646: where a Bias or a Character goes over the aliasing limits (docs/BLOCKERS.md, "Bias and
// Character over the aliasing limits"). The limits are -60 dBFS live and -80 Reference and stay so. The first case
// holds the readings of the known gap, so that it cannot grow unseen; the second keeps it out of the bundled presets.
// The second judges only presets that use a Bias or a Character, and today none does. So it does not say that the
// bundled presets are inside the limits: zaag_02 and zaag_03 are not (test_split_chain_bandlimit.cpp).
//
// Method as in test_layer_graph_round1.cpp: 16 coherent tones from 25 Hz to 4.56 kHz at the level of the layer,
// 48 kHz, energy that is not harmonic up to 20 kHz.
#include "PresetCorpus.h"
#include "TestUtils.h"
#include "engine/LayerGraph.h"
#include "engine/LevelLanes.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384, kSettle = 32768;
constexpr double kLiveGate = -60.0, kReferenceGate = -80.0;
constexpr int kSinefold = 3, kOverdrive = 4, kDiode = 5, kWaveshaper = 6, kInflator = 7, kWavefolder = 9;

struct Reading {
    double live = -400.0, reference = -400.0;
};

/// Worst reading over the tones, through the layer's chain and then the bus chain.
Reading aliasing(const ParamValues& v, Route layer) {
    static const auto live = [] {
        auto g = std::make_unique<LayerGraph>();
        g->prepare(kSr, 32, RenderQuality::Live);
        return g;
    }();
    static const auto reference = [] {
        auto g = std::make_unique<LayerGraph>();
        g->prepare(kSr, 32, RenderQuality::Reference);
        return g;
    }();
    const ParamValues q = v.quantised();
    const CurveSet curves;
    const GraphDesc desc = describeGraph(q, curves);
    const double amp = std::pow(10.0, highestLevelDb(q, pid::layer(static_cast<pid::Layer>(layer), pid::LayerSlot::Level)) / 20.0);
    std::vector<float> x(kSettle + kFrame), y(x.size()), z(x.size());
    Reading r;
    for (int i = 2; i < 48; i += 3) {
        auto bin = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) * static_cast<double>(kFrame) / kSr);
        if (bin % 2 == 0) --bin;
        for (std::size_t n = 0; n < x.size(); ++n)
            x[n] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(n % kFrame) /
                                                     static_cast<double>(kFrame)));
        for (const bool stored : {false, true}) {
            LayerGraph& g = stored ? *reference : *live;
            g.configure(q, curves, desc, 41);
            g.processChain(layer, x.data(), y.data(), x.size());
            g.processChain(Route::Bus, y.data(), z.data(), y.size());
            double& worst = stored ? r.reference : r.live;
            worst = std::max(worst, km::test::aliasedEnergyDbfs(z.data() + kSettle, kFrame, bin, kSr));
        }
    }
    return r;
}

void group(ParamValues& v, std::uint32_t g, int type, float drive, float bias, int position) {
    v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(Route::Tok));
    v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(position));
    v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(g, pid::ShaperSlot::Drive), drive);
    v.set(pid::shaper(g, pid::ShaperSlot::Bias), bias);
}

ParamValues tokAt(float levelDb) {
    ParamValues v;
    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Level), levelDb);
    return v;
}

constexpr float kPlainCharacter = 0.5f; // the default, at which a shape is the one it was before D-645

/// A Bias, or a Character away from its default on a type that reads it, on a group that is on.
bool usesEither(const ParamValues& v) {
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) {
        if (!v.getBool(pid::shaper(g, pid::ShaperSlot::Enabled))) continue;
        const int type = v.getInt(pid::shaper(g, pid::ShaperSlot::Type));
        if (v.get(pid::shaper(g, pid::ShaperSlot::Bias)) != 0.0f) return true;
        const bool reads = type == kDiode || type == kWaveshaper || type == kInflator || type == kWavefolder;
        if (reads && v.get(pid::shaper(g, pid::ShaperSlot::Shape)) != kPlainCharacter) return true;
    }
    return false;
}

bool movesEither(const Macro& m) {
    for (std::uint8_t k = 0; k < m.targetCount; ++k)
        for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g)
            if (m.targets[k].param == pid::shaper(g, pid::ShaperSlot::Bias) || m.targets[k].param == pid::shaper(g, pid::ShaperSlot::Shape))
                return true;
    return false;
}

/// The settings of a preset with a Bias or a Character that break a limit, at the levels of the preset: as saved,
/// every macro at five positions alone, all of them at 0 and at 1, and the macros that move a Bias or a Character
/// in every combination of 0, 0.5 and 1. Effects that make tones or tails of their own play dry; they still split the chain.
std::vector<std::string> limitBreaks(const Preset& p) {
    std::vector<std::pair<std::string, ParamValues>> settings{{"as saved", p.values}};
    ParamValues low = p.values, high = p.values;
    for (std::uint32_t m = 0; m < p.macros.count; ++m) {
        low.set(pid::macro(m), 0.0f);
        high.set(pid::macro(m), 1.0f);
        for (const float at : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
            ParamValues v = p.values;
            v.set(pid::macro(m), at);
            settings.emplace_back("macro " + std::to_string(m + 1) + " at " + std::to_string(at), v);
        }
    }
    settings.emplace_back("every macro at 0", low);
    settings.emplace_back("every macro at 1", high);
    std::vector<std::uint32_t> movers;
    for (std::uint32_t m = 0; m < p.macros.count; ++m)
        if (movesEither(p.macros.macros[m])) movers.push_back(m);
    REQUIRE(movers.size() <= 5); // 243 combinations; more needs another way to cover them
    std::size_t combinations = 1;
    for (std::size_t k = 0; k < movers.size(); ++k) combinations *= 3;
    for (std::size_t c = 0; movers.size() > 1 && c < combinations; ++c) {
        ParamValues v = p.values;
        std::string name = "macros";
        for (std::size_t k = 0, rest = c; k < movers.size(); ++k, rest /= 3) {
            v.set(pid::macro(movers[k]), 0.5f * static_cast<float>(rest % 3));
            name += " " + std::to_string(movers[k] + 1) + " at " + std::to_string(rest % 3) + "/2";
        }
        settings.emplace_back(name, v);
    }
    std::vector<std::string> broken;
    for (const auto& [name, base] : settings) {
        ParamValues v;
        applyMacros(p.macros, base, v);
        if (!usesEither(v)) continue;
        const auto& reg = ParamRegistry::instance();
        std::size_t dry = 0;
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const std::string_view key = reg[i].key, unit = reg[i].group;
            if (!key.ends_with(".mix") || !unit.starts_with("fx.") || unit == "fx.disperser") continue;
            v.setAt(i, 0.0f);
            ++dry;
        }
        REQUIRE(dry >= 6);
        for (std::size_t l = 0; l < static_cast<std::size_t>(Route::Bus); ++l) {
            if (!v.getBool(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled))) continue;
            const Reading r = aliasing(v, static_cast<Route>(l));
            if (r.live > kLiveGate || r.reference > kReferenceGate)
                broken.push_back(name + ", layer " + std::to_string(l) + ": live " + std::to_string(r.live) + ", Reference " +
                                 std::to_string(r.reference));
        }
    }
    return broken;
}

} // namespace

TEST_CASE("the known gap of Bias and Character behind loud layers and in split chains does not grow", "[p4-eng-003][graph][sweep]") {
    // Readings of D-645 and D-646, not a limit: every row is over -60 live or -80 Reference. Per type and layer level
    // the worst points of a sweep in 1 dB steps of drive and the first ones over a limit. The margin is for other
    // compilers and maths libraries.
    constexpr double kMargin = 0.05;
    struct Row {
        const char* what;
        int type;
        float layerDb, drive, bias, character;
        double live, reference;
    };
    // clang-format off
    const std::vector<Row> rows{
        {"sinefold", kSinefold, 9.0f, 29.0f, 0.5f, 0.5f, -59.94, -95.37},
        {"sinefold", kSinefold, 9.0f, 34.0f, 1.0f, 0.5f, -59.47, -95.00},
        {"sinefold", kSinefold, 9.0f, 37.0f, 0.5f, 0.5f, -59.65, -94.40},
        {"sinefold", kSinefold, 9.0f, 40.0f, 0.5f, 0.5f, -59.96, -94.59},
        {"sinefold", kSinefold, 12.0f, 21.0f, 0.5f, 0.5f, -59.98, -95.53},
        {"sinefold", kSinefold, 12.0f, 22.0f, 1.0f, 0.5f, -59.50, -94.89},
        {"sinefold", kSinefold, 12.0f, 34.0f, 0.5f, 0.5f, -58.90, -91.20},
        {"sinefold", kSinefold, 12.0f, 41.0f, 0.5f, 0.5f, -59.33, -90.59},
        {"overdrive", kOverdrive, 3.0f, 31.0f, 1.0f, 0.5f, -59.93, -87.45},
        {"overdrive", kOverdrive, 3.0f, 32.0f, 1.0f, 0.5f, -59.84, -87.49},
        {"overdrive", kOverdrive, 6.0f, 28.0f, 1.0f, 0.5f, -59.94, -87.47},
        {"overdrive", kOverdrive, 6.0f, 30.0f, 1.0f, 0.5f, -59.56, -87.18},
        {"overdrive", kOverdrive, 6.0f, 32.0f, 1.0f, 0.5f, -59.99, -88.10},
        {"overdrive", kOverdrive, 9.0f, 25.0f, 1.0f, 0.5f, -59.94, -87.47},
        {"overdrive", kOverdrive, 9.0f, 27.0f, 1.0f, 0.5f, -59.56, -87.18},
        {"overdrive", kOverdrive, 12.0f, 22.0f, 1.0f, 0.5f, -59.94, -87.47},
        {"overdrive", kOverdrive, 12.0f, 24.0f, 1.0f, 0.5f, -59.56, -87.18},
        {"overdrive", kOverdrive, 12.0f, 26.0f, 1.0f, 0.5f, -59.64, -87.53},
        {"overdrive", kOverdrive, 12.0f, 28.0f, 1.0f, 0.5f, -59.93, -88.18},
        {"diode", kDiode, 3.0f, 43.0f, 0.5f, 0.5f, -59.87, -89.79},
        {"diode", kDiode, 3.0f, 48.0f, 0.5f, 0.5f, -59.13, -89.34},
        {"diode", kDiode, 6.0f, 39.0f, 0.5f, 0.5f, -59.85, -89.30},
        {"diode", kDiode, 6.0f, 40.0f, 1.0f, 0.5f, -59.71, -89.37},
        {"diode", kDiode, 6.0f, 42.0f, 1.0f, 0.5f, -59.45, -89.43},
        {"diode", kDiode, 6.0f, 48.0f, 0.5f, 0.5f, -58.93, -89.17},
        {"diode", kDiode, 9.0f, 34.0f, 1.0f, 0.5f, -59.82, -88.37},
        {"diode", kDiode, 9.0f, 36.0f, 1.0f, 0.5f, -59.59, -88.72},
        {"diode", kDiode, 9.0f, 48.0f, 0.5f, 0.5f, -58.81, -88.97},
        {"diode", kDiode, 12.0f, 30.0f, 1.0f, 0.5f, -59.62, -87.62},
        {"diode", kDiode, 12.0f, 32.0f, 1.0f, 0.5f, -59.36, -87.90},
        {"diode", kDiode, 12.0f, 33.0f, 1.0f, 0.5f, -59.31, -88.13},
        {"diode", kDiode, 12.0f, 34.0f, 1.0f, 0.5f, -59.27, -88.37},
        {"diode", kDiode, 12.0f, 36.0f, 1.0f, 0.5f, -59.19, -88.77},
        {"diode", kDiode, 12.0f, 38.0f, 1.0f, 0.5f, -59.09, -89.01},
        {"diode", kDiode, 12.0f, 40.0f, 1.0f, 0.5f, -59.00, -89.13},
        {"diode", kDiode, 12.0f, 42.0f, 1.0f, 0.5f, -58.91, -89.16},
        {"diode", kDiode, 12.0f, 48.0f, 0.5f, 0.5f, -58.75, -88.85},
        {"diode", kDiode, 3.0f, 39.0f, 0.0f, 1.0f, -59.96, -88.67},
        {"diode", kDiode, 3.0f, 40.0f, 0.0f, 0.75f, -59.51, -88.55},
        {"diode", kDiode, 3.0f, 41.0f, 0.0f, 0.75f, -59.37, -88.75},
        {"diode", kDiode, 3.0f, 48.0f, 0.0f, 0.75f, -59.13, -89.34},
        {"diode", kDiode, 6.0f, 36.0f, 0.0f, 1.0f, -59.99, -88.23},
        {"diode", kDiode, 6.0f, 38.0f, 0.0f, 1.0f, -57.97, -86.57},
        {"diode", kDiode, 6.0f, 39.0f, 0.0f, 1.0f, -57.88, -86.87},
        {"diode", kDiode, 9.0f, 33.0f, 0.0f, 1.0f, -59.99, -88.23},
        {"diode", kDiode, 9.0f, 36.0f, 0.0f, 1.0f, -56.40, -84.52},
        {"diode", kDiode, 9.0f, 37.0f, 0.0f, 1.0f, -56.07, -84.56},
        {"diode", kDiode, 12.0f, 30.0f, 0.0f, 1.0f, -59.99, -88.23},
        {"diode", kDiode, 12.0f, 33.0f, 0.0f, 1.0f, -56.40, -84.52},
        {"diode", kDiode, 12.0f, 36.0f, 0.0f, 1.0f, -54.11, -82.47},
        {"diode", kDiode, 3.0f, 39.0f, 1.0f, 1.0f, -59.28, -87.43},
        {"diode", kDiode, 3.0f, 40.0f, 1.0f, 0.75f, -59.01, -87.57},
        {"diode", kDiode, 6.0f, 35.0f, 1.0f, 0.75f, -59.80, -87.67},
        {"diode", kDiode, 6.0f, 38.0f, 1.0f, 1.0f, -57.34, -85.42},
        {"diode", kDiode, 9.0f, 32.0f, 1.0f, 0.75f, -59.50, -87.18},
        {"diode", kDiode, 9.0f, 36.0f, 1.0f, 1.0f, -55.80, -83.55},
        {"diode", kDiode, 9.0f, 37.0f, 1.0f, 1.0f, -55.49, -83.54},
        {"diode", kDiode, 12.0f, 29.0f, 1.0f, 0.75f, -59.34, -86.94},
        {"diode", kDiode, 12.0f, 33.0f, 1.0f, 1.0f, -55.64, -83.30},
        {"diode", kDiode, 12.0f, 36.0f, 1.0f, 1.0f, -53.60, -81.59},
        {"inflator", kInflator, 6.0f, 30.0f, 1.0f, 1.0f, -59.98, -87.56},
        {"inflator", kInflator, 9.0f, 27.0f, 1.0f, 1.0f, -59.98, -87.56},
        {"inflator", kInflator, 9.0f, 28.0f, 1.0f, 1.0f, -59.89, -87.60},
        {"inflator", kInflator, 12.0f, 24.0f, 1.0f, 1.0f, -59.98, -87.56},
        {"inflator", kInflator, 12.0f, 25.0f, 1.0f, 1.0f, -59.89, -87.60},
        {"wavefolder", kWavefolder, 12.0f, 25.0f, 1.0f, 0.5f, -58.14, -87.56},
        {"wavefolder", kWavefolder, 12.0f, 26.0f, 1.0f, 0.5f, -48.09, -76.42},
        {"wavefolder", kWavefolder, 12.0f, 28.0f, 1.0f, 0.5f, -38.19, -65.10},
        {"wavefolder", kWavefolder, 12.0f, 29.0f, 1.0f, 0.5f, -37.33, -63.92},
        {"wavefolder", kWavefolder, 12.0f, 30.0f, 1.0f, 0.5f, -38.73, -65.18},
        {"wavefolder", kWavefolder, 12.0f, 32.0f, 1.0f, 0.5f, -39.07, -68.01},
        {"wavefolder", kWavefolder, 12.0f, 34.0f, 1.0f, 0.5f, -37.86, -65.54},
        {"wavefolder", kWavefolder, 12.0f, 36.0f, 1.0f, 0.5f, -41.19, -68.69},
        {"wavefolder", kWavefolder, 12.0f, 38.0f, 1.0f, 0.5f, -45.79, -73.86},
        {"wavefolder", kWavefolder, 12.0f, 40.0f, 1.0f, 0.5f, -46.25, -75.21},
        {"wavefolder", kWavefolder, 12.0f, 42.0f, 1.0f, 0.5f, -44.80, -74.22},
        {"wavefolder", kWavefolder, 6.0f, 20.0f, 0.0f, 1.0f, -59.67, -89.24},
        {"wavefolder", kWavefolder, 6.0f, 29.0f, 0.0f, 1.0f, -57.30, -86.16},
        {"wavefolder", kWavefolder, 9.0f, 17.0f, 0.0f, 1.0f, -59.91, -90.88},
        {"wavefolder", kWavefolder, 9.0f, 21.0f, 0.0f, 1.0f, -57.83, -86.62},
        {"wavefolder", kWavefolder, 9.0f, 40.0f, 0.0f, 1.0f, -59.04, -84.10},
        {"wavefolder", kWavefolder, 12.0f, 13.0f, 0.0f, 1.0f, -59.67, -89.25},
        {"wavefolder", kWavefolder, 12.0f, 26.0f, 0.0f, 1.0f, -53.24, -78.53},
        {"wavefolder", kWavefolder, 12.0f, 29.0f, 0.0f, 1.0f, -39.45, -68.84},
        {"wavefolder", kWavefolder, 12.0f, 30.0f, 0.0f, 1.0f, -39.59, -67.92},
        {"wavefolder", kWavefolder, 3.0f, 26.0f, 1.0f, 1.0f, -58.95, -86.46},
        {"wavefolder", kWavefolder, 3.0f, 27.0f, 1.0f, 1.0f, -56.69, -83.34},
        {"wavefolder", kWavefolder, 6.0f, 20.0f, 1.0f, 1.0f, -57.86, -85.51},
        {"wavefolder", kWavefolder, 9.0f, 16.0f, 1.0f, 1.0f, -59.08, -86.52},
        {"wavefolder", kWavefolder, 9.0f, 26.0f, 1.0f, 1.0f, -57.18, -84.09},
        {"wavefolder", kWavefolder, 12.0f, 13.0f, 1.0f, 1.0f, -57.81, -85.46},
        {"wavefolder", kWavefolder, 12.0f, 26.0f, 1.0f, 0.75f, -47.56, -76.28},
        {"wavefolder", kWavefolder, 12.0f, 26.0f, 1.0f, 1.0f, -47.20, -76.51},
        {"wavefolder", kWavefolder, 12.0f, 29.0f, 1.0f, 1.0f, -36.58, -62.89},
    };
    // clang-format on
    for (const Row& row : rows) {
        ParamValues v = tokAt(row.layerDb);
        group(v, 0, row.type, row.drive, row.bias, 0);
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), row.character);
        const Reading r = aliasing(v, Route::Tok);
        INFO(row.what << ", layer +" << row.layerDb << " dB, drive +" << row.drive << " dB, Bias " << row.bias << ", Character "
                      << row.character << ": live " << r.live << ", Reference " << r.reference);
        CHECK(r.live <= row.live + kMargin);
        CHECK(r.reference <= row.reference + kMargin);
        CHECK((row.live > kLiveGate || row.reference > kReferenceGate)); // a row inside the limits does not belong here
    }
    // Two runs of shapers: the ring modulator at mix 0 splits the chain, and the layout rule judges each run alone.
    ParamValues v = tokAt(0.0f);
    group(v, 0, 1, 6.0f, 0.2f, 0);
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxRoute), static_cast<float>(Route::Tok));
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxPosition), 1.0f);
    v.set(pid::fx(pid::Fx::RingMod, 3), 0.0f);
    group(v, 1, 0, 0.0f, 0.2f, 2);
    const Reading r = aliasing(v, Route::Tok);
    INFO("split chain: live " << r.live << ", Reference " << r.reference);
    CHECK(r.live < kLiveGate); // -59.98 and -61.77 before every run was band-limited (P3-DSP-026B)
    CHECK(r.reference < kReferenceGate);
}

TEST_CASE("no bundled preset or macro uses a Bias or a Character that breaks an aliasing limit", "[p4-eng-003][graph][sweep]") {
    std::size_t presets = 0;
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        ++presets;
        for (const auto& s : limitBreaks(e.preset)) FAIL_CHECK(e.name << ": " << s);
    }
    CHECK(presets >= 8);

    // The guard itself: it finds a break as saved, one that only a macro reaches, and the split chain; it lets a
    // harmless Bias pass, and does not judge a kick without Bias.
    Preset loud;
    loud.values = tokAt(12.0f);
    group(loud.values, 0, 9, 26.0f, 1.0f, 0);
    CHECK_FALSE(limitBreaks(loud).empty());
    Preset byMacro = loud;
    byMacro.values.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.0f);
    CHECK(limitBreaks(byMacro).empty());
    Macro m{"bias"};
    REQUIRE(m.addTarget(MacroTarget{pid::shaper(0, pid::ShaperSlot::Bias), 0.0f, 1.0f, 0.0f}));
    REQUIRE(byMacro.macros.add(m));
    CHECK_FALSE(limitBreaks(byMacro).empty());
    Preset split; // the second run is over by its level: two clips hold the limits now that every run is band-limited (P3-DSP-026B)
    split.values = tokAt(0.0f);
    group(split.values, 0, 1, 6.0f, 0.2f, 0);
    split.values.set(pid::shaper(0, pid::ShaperSlot::OutGain), 12.0f);
    split.values.set(pid::fx(pid::Fx::RingMod, pid::kFxEnabled), 1.0f);
    split.values.set(pid::fx(pid::Fx::RingMod, pid::kFxRoute), static_cast<float>(Route::Tok));
    split.values.set(pid::fx(pid::Fx::RingMod, pid::kFxPosition), 1.0f);
    group(split.values, 1, 9, 26.0f, 1.0f, 2);
    CHECK_FALSE(limitBreaks(split).empty());
    Preset fine;
    fine.values = tokAt(0.0f);
    group(fine.values, 0, 1, 12.0f, 0.4f, 0);
    CHECK(limitBreaks(fine).empty());

    // Character as saved.
    Preset character = loud;
    character.values.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.0f);
    CHECK(limitBreaks(character).empty());
    character.values.set(pid::shaper(0, pid::ShaperSlot::Shape), 1.0f);
    CHECK_FALSE(limitBreaks(character).empty());
    // One macro takes the Bias away, the other brings the Character: no macro alone breaks a limit,
    // the two together do.
    Preset both;
    both.values = tokAt(3.0f);
    group(both.values, 0, kWavefolder, 27.0f, 1.0f, 0);
    Macro less{"less bias"}, more{"more character"};
    REQUIRE(less.addTarget(MacroTarget{pid::shaper(0, pid::ShaperSlot::Bias), 1.0f, 0.0f, 0.0f}));
    REQUIRE(more.addTarget(MacroTarget{pid::shaper(0, pid::ShaperSlot::Shape), 0.5f, 1.0f, 0.0f}));
    REQUIRE(both.macros.add(less));
    REQUIRE(both.macros.add(more));
    both.values.set(pid::macro(0), 1.0f);
    both.values.set(pid::macro(1), 0.0f);
    const auto found = limitBreaks(both);
    CHECK_FALSE(found.empty());
    for (const auto& s : found) {
        INFO(s);
        CHECK(s.starts_with("macros ")); // a combination, no macro alone
    }
}
