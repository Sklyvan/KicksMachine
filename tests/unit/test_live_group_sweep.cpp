// The 1 to 20 kHz sweep through every live shaper group as the engine runs it (P3-ENG-AA01):
// 27 coherent tones at 0 dBFS, 48 kHz, +12 dB drive, through a LayerGraph prepared for Live, on the
// tok route and on the bus route, and through the voice bus clipper. Aliased energy below
// -60 dBFS, each block in the CI job summary. A policy that left a driven group at 4x fails here
// (the control case shows the harness sees it).
//
// Tagged [sweep]: ctest label "aliasing".
#include "KickBandTone.h"
#include "TestUtils.h"
#include "VoiceProbe.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384, kSettle = 32768;
constexpr double kLiveGate = -60.0;
const char* const kTypeNames[11] = {"hard",       "tanh",     "cubic",    "sinefold",   "overdrive", "diode",
                                    "waveshaper", "inflator", "halfsine", "wavefolder", "bitcrusher"};

std::vector<float> tone(std::size_t bin) {
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                           static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
    return x;
}

double worstThroughGraph(LayerGraph& g, int type, Route route) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), l == 0 ? 1.0f : 0.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Route), static_cast<float>(route));
    v.set(pid::shaper(0, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(0, pid::ShaperSlot::Drive), 12.0f);
    const ParamValues q = v.quantised();
    const CurveSet curves;
    const GraphDesc desc = describeGraph(q, curves);
    double worst = -400.0;
    for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        g.configure(q, curves, desc, 41);
        const auto x = tone(bin);
        std::vector<float> y(x.size());
        g.processChain(route, x.data(), y.data(), x.size());
        worst = std::max(worst, km::test::aliasedEnergyDbfs(y.data() + kSettle, kFrame, bin, kSr));
    }
    return worst;
}

void gateRoute(Route route, const char* routeName) {
    LayerGraph g;
    g.prepare(kSr, 32, RenderQuality::Live);
    for (int type = 0; type < 11; ++type) {
        const double worst = worstThroughGraph(g, type, route);
        const std::string block = std::string("live graph group ") + kTypeNames[type] + ", " + routeName + " route";
        km::test::reportAliasing(block, "Live", 12.0, worst, kLiveGate);
        INFO(block << ": " << worst << " dBFS");
        CHECK(worst < kLiveGate);
    }
}

} // namespace

TEST_CASE("live sweep at +12 dB stays under the gate through every shaper group on the tok route",
          "[p3-eng-aa01][sweep]") {
    gateRoute(Route::Tok, "tok");
}

TEST_CASE("live sweep at +12 dB stays under the gate through every shaper group on the bus route",
          "[p3-eng-aa01][sweep]") {
    gateRoute(Route::Bus, "bus");
}

TEST_CASE("live sweep at +12 dB stays under the gate through the voice bus clipper", "[p3-eng-aa01][sweep]") {
    using namespace km::test::probe;
    const auto window = kaiser(kFrame);
    double worst = -400.0;
    for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        ParamValues v = silentPatch();
        setClip(v, true, 12.0f);
        setHeld(v, Layer::Tail, static_cast<double>(bin) * kSr / static_cast<double>(kFrame), 0, 0.0f);
        const auto x = render(v, kSr, RenderQuality::Live, 2 * kFrame);
        worst = std::max(worst, nonHarmonic(x.data() + kFrame, window, probeHz(v, Layer::Tail), kSr).energyDbfs);
    }
    km::test::reportAliasing("live voice bus clipper", "Live", 12.0, worst, kLiveGate);
    CHECK(worst < kLiveGate);
}

TEST_CASE("live sweep harness control: a driven cubic left at 4x reads above the gate", "[p3-eng-aa01][sweep]") {
    using namespace km::dsp;
    NonlinearStage<ShaperStage<shape::Cubic>> stage;
    stage.stage<0>().setDrive(static_cast<float>(std::pow(10.0, 12.0 / 20.0)));
    stage.prepare(kSr, 4096, RenderQuality::Live); // 4x, whatever the policy says
    double worst = -400.0;
    std::vector<float> x;
    for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        km::test::renderTone(stage, bin, kFrame, kSettle, 4096, x);
        worst = std::max(worst, km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr));
    }
    INFO(worst << " dBFS");
    CHECK(worst > kLiveGate);
}
