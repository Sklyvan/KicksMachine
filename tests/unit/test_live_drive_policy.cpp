// Live drive policy at every boundary (P3-ENG-AA01, contract section 1, D-018, D-089, D-236,
// D-312). A group's argument is its drive times its slope at the origin times the peak that reaches
// it (here one 0 dBFS source). Up to and including the shape's switch point the live renderer runs
// it at 4x (Eco at 2x), above it at 8x (LiveHq), never at 16x; LiveHq is always 8x. The choice is a
// function of the parameters only.
//
// Switch points at a 0 dBFS source: +3 dB for slope 1 shapes (tanh, sine fold, diode, the
// waveshaper's default tanh curve, wavefolder), 0 dB for the hard clip and the bitcrusher (switch
// level 1.0, D-089), none inside the 0 to +48 dB range for cubic (slope 1.5), overdrive (4),
// inflator (2, switch level 1.0) and half-sine (1.57): those always run at 8x.
#include "AllocCounter.h"
#include "dsp/DrawnCurve.h"
#include "dsp/GatedReverb.h"
#include "dsp/NonlinearStage.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr int kTypes = 11;
const char* const kTypeNames[kTypes] = {"hard",       "tanh",     "cubic",    "sinefold",   "overdrive", "diode",
                                        "waveshaper", "inflator", "halfsine", "wavefolder", "bitcrusher"};
/// Highest drive (dB) at which a 0 dBFS source keeps the type at the low tier; negative: none.
constexpr std::array<float, kTypes> kSwitchDb{0.0f, 3.0f, -1.0f, 3.0f, -1.0f, 3.0f, 3.0f, -1.0f, -1.0f, 3.0f, 0.0f};
constexpr std::array<float, 10> kDrivesDb{0.0f, 0.01f, 2.9f, 3.0f, 3.01f, 6.0f, 12.0f, 24.0f, 36.0f, 48.0f};

const char* name(RenderQuality q) {
    return q == RenderQuality::Eco ? "Eco" : q == RenderQuality::Live ? "Live" : "LiveHq";
}

int expectedFactor(RenderQuality q, float driveDb, float switchDb) {
    if (q == RenderQuality::LiveHq || driveDb > switchDb) return 8;
    return q == RenderQuality::Eco ? 2 : 4;
}

ParamValues groupPatch(int type, Route route, float driveDb) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), l == 0 ? 1.0f : 0.0f);
    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Level), 0.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Route), static_cast<float>(route));
    v.set(pid::shaper(0, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(0, pid::ShaperSlot::Drive), driveDb);
    return v;
}

int graphFactor(LayerGraph& g, const ParamValues& v, Route r) {
    const ParamValues q = v.quantised();
    const CurveSet curves;
    g.configure(q, curves, describeGraph(q, curves), 41);
    return g.segmentFactor(r);
}

int clipFactor(RenderQuality q, float driveDb, int layers) {
    ParamValues v;
    constexpr pid::Layer kOsc[] = {pid::Layer::Tail, pid::Layer::Punch, pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Rumble};
    for (int i = 0; i < 5; ++i) {
        v.set(pid::layer(kOsc[i], pid::LayerSlot::Enabled), i < layers ? 1.0f : 0.0f);
        v.set(pid::layer(kOsc[i], pid::LayerSlot::Level), 0.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 64, q);
    voice->setParams(v);
    voice->noteOn(41, 100);
    return voice->clipOversampling();
}

} // namespace

TEST_CASE("live policy: the bus clipper switches at +3 dB in Eco and Live and is always 8x in LiveHq",
          "[p3-eng-aa01][policy][guard]") {
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        for (const float drive : kDrivesDb) { // the registry caps the bus drive at +36 dB
            INFO(name(q) << ", +" << drive << " dB, one layer");
            CHECK(clipFactor(q, drive, 1) == expectedFactor(q, drive, 3.0f));
        }
        for (const int layers : {0, 2}) { // peak up to the allowance of 2 counts as full scale (D-236)
            INFO(name(q) << ", " << layers << " layers");
            CHECK(clipFactor(q, 3.0f, layers) == expectedFactor(q, 3.0f, 3.0f));
            CHECK(clipFactor(q, 3.01f, layers) == 8);
        }
        for (const int layers : {3, 4}) {
            INFO(name(q) << ", " << layers << " layers");
            CHECK(clipFactor(q, 0.0f, layers) == 8);
        }
    }
}

TEST_CASE("live policy: every graph shaper type switches at its boundary in Eco, Live and LiveHq",
          "[p3-eng-aa01][policy]") {
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        LayerGraph g;
        g.prepare(kSr, 32, q);
        for (int type = 0; type < kTypes; ++type) {
            int previous = 0;
            for (const float drive : kDrivesDb) {
                const int factor = graphFactor(g, groupPatch(type, Route::Tok, drive), Route::Tok);
                INFO(name(q) << ", " << kTypeNames[type] << " +" << drive << " dB: " << factor << "x");
                CHECK(factor == expectedFactor(q, drive, kSwitchDb[static_cast<std::size_t>(type)]));
                CHECK(factor >= previous); // more drive never lowers the tier
                CHECK(factor <= 8);        // 16x is offline only (BRIEF 6.2)
                previous = factor;
            }
        }
    }
}

TEST_CASE("live policy: a bus-route group switches like a layer group, with every source counted",
          "[p3-eng-aa01][policy]") {
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live}) {
        LayerGraph g;
        g.prepare(kSr, 32, q);
        const int low = q == RenderQuality::Eco ? 2 : 4;
        CHECK(graphFactor(g, groupPatch(1, Route::Bus, 3.0f), Route::Bus) == low);
        CHECK(graphFactor(g, groupPatch(1, Route::Bus, 3.01f), Route::Bus) == 8);
        ParamValues two = groupPatch(1, Route::Bus, 0.0f);
        two.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Enabled), 1.0f);
        two.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level), 0.0f);
        CHECK(graphFactor(g, two, Route::Bus) == 8); // two 0 dBFS sources reach +6 dB
    }
}

TEST_CASE("live policy: the GatedReverb tanh runs at 8x for any drive above +3 dB in every live mode",
          "[p3-eng-aa01][policy]") {
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        for (const double db : {-6.0, 0.0, 2.9, 3.0, 3.01, 6.0, 12.0, 20.0, 48.0}) {
            const auto drive = static_cast<float>(std::pow(10.0, db / 20.0)); // clamped to kMaxDrive
            km::dsp::GatedReverb r;
            r.setDrive(drive);
            r.prepare(kSr, 128, q);
            r.setDrive(drive);
            const int factor = r.oversamplingFactor();
            INFO(name(q) << ", " << db << " dB: " << factor << "x");
            CHECK(factor <= 8);
            if (q != RenderQuality::Eco || db > 3.0) CHECK(factor == 8);
            else CHECK((factor == 2 || factor == 8));
        }
    }
}

TEST_CASE("live policy: a smooth drawn curve stays at 4x and a kinked one runs at 8x", "[p3-eng-aa01][policy][guard]") {
    using namespace km::dsp;
    static DrawnCurve smooth, kinked;
    const std::array<km::dsp::CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    const std::array<km::dsp::CurvePoint, 5> kinkedPts{{{-1.0f, -1.0f, 0.0f},
                                               {-0.4f, -0.45f, 0.0f},
                                               {0.0f, 0.0f, -0.3f},
                                               {0.3f, 0.5f, 0.0f},
                                               {1.0f, 0.8f, 0.6f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    REQUIRE(kinked.setPoints(kinkedPts));
    NonlinearStage<DrawnShaperStage> a, b;
    a.stage<0>().setSource(&smooth);
    b.stage<0>().setSource(&kinked);
    a.stage<0>().setDrive(0.4f); // the curve's slope of 2.08 keeps the argument under +3 dB
    b.stage<0>().setDrive(1.0f);
    CHECK(a.liveQuality() == RenderQuality::Live);
    CHECK(b.liveQuality() == RenderQuality::LiveHq);
}

TEST_CASE("live policy: switching tiers on the audio thread allocates nothing", "[p3-eng-aa01][policy][rt][guard]") {
    if (!km::test::allocCounterActive()) SKIP("allocation counting is compiled out under sanitizers");
    // Control: the counter counts.
    {
        const long before = km::test::audioThreadAllocations();
        const km::test::AudioThreadScope audio;
        // The pointer escapes through a volatile store so that the compiler cannot elide the pair
        // (AppleClang 17 removed it, as in test_kick_renderer.cpp and test_layer_graph.cpp).
        static int* volatile escape;
        escape = new int[4];
        escape[0] = 1;
        const long after = km::test::audioThreadAllocations();
        delete[] escape;
        REQUIRE(after > before);
    }
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        std::vector<ParamValues> patches;
        for (const float drive : {2.99f, 3.01f, 0.0f, 12.0f, 3.0f, 36.0f}) {
            ParamValues v = groupPatch(1, Route::Tok, drive);
            v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), drive);
            patches.push_back(v);
            ParamValues bus = groupPatch(5, Route::Bus, drive);
            bus.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 36.0f - drive);
            patches.push_back(bus);
        }
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 128, q);
        voice->setParams(patches.front());
        std::vector<float> out(128);
        const long before = km::test::audioThreadAllocations();
        {
            const km::test::AudioThreadScope audio;
            for (int i = 0; i < 48; ++i) {
                voice->setParams(patches[static_cast<std::size_t>(i) % patches.size()]);
                voice->noteOn(30 + i % 24, 100);
                voice->process(out.data(), out.size());
                voice->process(out.data(), out.size());
            }
        }
        INFO(name(q));
        CHECK(km::test::audioThreadAllocations() == before);
    }
}
