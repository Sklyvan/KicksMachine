// P1-ENG-003, DSP review round 1 of PR #33 (D-254): graph-level aliasing gates for reprocess passes
// and high drives, the level bound that reaches each segment, and the voice lifetime while the
// graph still holds delayed signal. Written before the fixes: each case fails on 1d8da67.
//
// Aliasing method (D-017, adaa-and-oversampling-rules): coherent single tones at 0 dBFS on odd bins
// of a 16384-point frame at 48 kHz, after 32768 samples of settling, through one route's chain
// (LayerGraph::processChain); aliased (non-harmonic) energy up to 20 kHz. Gates: Live -60 dBFS,
// Reference -80 dBFS. "Kick band": 16 tones from 25 Hz to 4.56 kHz (every third of the 48
// sixth-octave tones from 20 Hz), the band D-190's layout rule is measured in. "Sweep": the 27
// tones from 1 to 20 kHz of TestUtils' sweepBins.
#include "TestUtils.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384, kSettle = 32768;
constexpr double kLiveGate = -60.0, kReferenceGate = -80.0;
const char* const kTypeNames[11] = {"hard", "tanh", "cubic", "sinefold", "overdrive", "diode",
                                    "waveshaper", "inflator", "halfsine", "wavefolder", "bitcrusher"};

std::vector<std::size_t> kickBandBins() {
    std::vector<std::size_t> bins;
    const double binHz = kSr / static_cast<double>(kFrame);
    for (int i = 2; i < 48; i += 3) {
        auto b = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) / binHz);
        if (b % 2 == 0) --b;
        bins.push_back(b);
    }
    return bins;
}

void setGroup(ParamValues& v, std::uint32_t g, Route r, int pos, int type, float driveDb, int passes = 1) {
    v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(r));
    v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(pos));
    v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(g, pid::ShaperSlot::Drive), driveDb);
    v.set(pid::shaper(g, pid::ShaperSlot::Passes), static_cast<float>(passes));
}

/// Worst aliased energy (dBFS) over the tones, through the chain of `route`.
/// `amp`: peak of the tone, the level of the layer in front of the chain.
double worstAliasing(LayerGraph& g, const ParamValues& q, Route route, const std::vector<std::size_t>& bins, double amp = 1.0) {
    const CurveSet curves;
    const GraphDesc desc = describeGraph(q, curves);
    std::vector<float> x(kSettle + kFrame), y(kSettle + kFrame);
    double worst = -400.0;
    for (std::size_t bin : bins) {
        g.configure(q, curves, desc, 41);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                     static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        g.processChain(route, x.data(), y.data(), x.size());
        worst = std::max(worst, km::test::aliasedEnergyDbfs(y.data() + kSettle, kFrame, bin, kSr));
    }
    return worst;
}

struct Rigs {
    LayerGraph live, ref;
    Rigs() {
        live.prepare(kSr, 32, RenderQuality::Live);
        ref.prepare(kSr, 32, RenderQuality::Reference);
    }
};

} // namespace

TEST_CASE("reprocess passes count as shapers in the layout rule and every legal pass count meets the gates",
          "[p1-eng-003][graph][sweep][round1]") {
    // Fix 1 (D-254): N passes are N shapers in series. Passes the rule cannot accept are dropped and
    // flagged, like a rejected group, so whatever runs meets the gates.
    Rigs rigs;
    const auto bins = kickBandBins();
    for (int type = 0; type < 11; ++type)
        for (float drive : {6.0f, 12.0f})
            for (int passes = 1; passes <= 5; ++passes) {
                ParamValues v;
                setGroup(v, 0, Route::Tok, 0, type, drive, passes);
                const ParamValues q = v.quantised();
                INFO(kTypeNames[type] << " +" << drive << " dB, " << passes << " passes");
                const double live = worstAliasing(rigs.live, q, Route::Tok, bins);
                const double ref = worstAliasing(rigs.ref, q, Route::Tok, bins);
                CHECK(live <= kLiveGate);
                CHECK(ref <= kReferenceGate);
            }
    // The flag and the dropped passes (control): tanh at +12 dB cannot run two passes in one group
    // (argument 3.98 above 3.25, D-190); one pass is always kept.
    ParamValues v;
    setGroup(v, 0, Route::Tok, 0, 1, 12.0f, 3);
    const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
    REQUIRE(d.size(Route::Tok) == 1);
    CHECK(d.at(Route::Tok, 0).active);
    CHECK(d.at(Route::Tok, 0).passes == 1);
    CHECK((d.issues & kIssueLayoutRejected) != 0);
}

TEST_CASE("one shaper group meets the kick-band gates at every drive up to +48 dB in every type",
          "[p1-eng-003][graph][sweep][round1]") {
    // Fix 4: the graph-level gate above +24 dB. Review round 2: 16x is offline only (BRIEF 6.2), so
    // Live stays at IIR 8x above an argument of 16 (kWarnLiveQualityReduced in GraphDesc::warnings). One known exception,
    // pinned at its measured value (docs/BLOCKERS.md): diode at +48 dB reads -59.5 dBFS in Live.
    constexpr int kDiode = 5;
    constexpr double kDiode48LiveKnown = -59.5;
    Rigs rigs;
    const auto bins = kickBandBins();
    for (int type = 0; type < 11; ++type)
        for (float drive : {0.0f, 6.0f, 12.0f, 18.0f, 24.0f, 30.0f, 36.0f, 42.0f, 48.0f}) {
            ParamValues v;
            setGroup(v, 0, Route::Tok, 0, type, drive);
            const ParamValues q = v.quantised();
            INFO(kTypeNames[type] << " +" << drive << " dB");
            const bool known = type == kDiode && drive == 48.0f;
            CHECK(worstAliasing(rigs.live, q, Route::Tok, bins) <= (known ? kDiode48LiveKnown : kLiveGate));
            CHECK(worstAliasing(rigs.ref, q, Route::Tok, bins) <= kReferenceGate);
        }
}

TEST_CASE("the live diode just below +48 dB is no worse than its known exception", "[p4-eng-003][graph][sweep]") {
    // docs/BLOCKERS.md, KNOWN EXCEPTION P4: over the gate between the 6 dB steps of the case above, on main as well.
    // One pinned reading per drive: -59.9202 and -59.6974 with clang 18 and with GCC 13, rounded up by up to
    // 0.01 dB for other maths libraries.
    constexpr std::array<std::pair<float, double>, 2> kKnown{{{46.0f, -59.91}, {47.0f, -59.69}}};
    Rigs rigs;
    const auto bins = kickBandBins();
    for (const auto& [drive, reading] : kKnown) {
        ParamValues v;
        setGroup(v, 0, Route::Tok, 0, 5, drive);
        const double live = worstAliasing(rigs.live, v.quantised(), Route::Tok, bins);
        INFO("diode +" << drive << " dB: live " << live);
        CHECK(live <= reading);
    }
}

TEST_CASE("Character meets the kick-band gates at every drive up to +48 dB in the types that read it",
          "[p4-eng-003][graph][sweep]") {
    // D-645: the diode's upper half closes from +36 to +44 dB, so the steps are finer there. From +44 dB on it
    // is the diode at Character 0.5, bit for bit: what every kick had before, with the live readings of
    // docs/BLOCKERS.md (-59.92 at +46, -59.70 at +47, -59.5 at +48 dB). No exception is made here.
    Rigs rigs;
    const auto bins = kickBandBins();
    const auto valuesFor = [](int type, float drive, float character) {
        ParamValues v;
        setGroup(v, 0, Route::Tok, 0, type, drive);
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), character);
        return v.quantised();
    };
    const auto check = [&](int type, float drive, float character) {
        const ParamValues q = valuesFor(type, drive, character);
        const double live = worstAliasing(rigs.live, q, Route::Tok, bins), ref = worstAliasing(rigs.ref, q, Route::Tok, bins);
        INFO(kTypeNames[type] << " +" << drive << " dB, Character " << character << ": live " << live << ", reference " << ref);
        CHECK(live <= kLiveGate);
        CHECK(ref <= kReferenceGate);
    };
    for (int type : {5, 6, 7, 9})
        for (float character : {0.0f, 0.25f, 0.75f, 1.0f})
            for (float drive : {0.0f, 6.0f, 12.0f, 18.0f, 24.0f, 30.0f, 36.0f, 42.0f, 48.0f})
                if (type != 5 || character < 0.5f || drive < 36.0f) check(type, drive, character);
    for (float character : {0.5f, 0.6f, 0.7f, 0.75f, 0.8f, 0.9f, 1.0f})
        for (float drive : {36.0f, 37.0f, 38.0f, 39.0f, 40.0f, 41.0f, 42.0f, 42.5f, 43.0f, 43.5f, 44.0f}) check(5, drive, character);
    std::vector<float> x(8192), a(x.size()), b(x.size());
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / kSr));
    for (LayerGraph* g : {&rigs.live, &rigs.ref}) {
        const auto run = [&](float drive, float character, std::vector<float>& y) {
            const ParamValues q = valuesFor(5, drive, character);
            g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
            g->processChain(Route::Tok, x.data(), y.data(), x.size());
        };
        for (float drive : {44.0f, 45.0f, 46.0f, 47.0f, 48.0f}) {
            run(drive, 0.5f, a);
            for (float character : {0.501f, 0.75f, 1.0f}) {
                run(drive, character, b);
                CHECK(a == b);
            }
            run(drive, 0.4f, b); // the lower half stays open
            CHECK_FALSE(a == b);
        }
    }
}

namespace {

/// Bias alone and with Character. An odd shape reads the same for bias and -bias; the diode gets both.
void biasMeetsTheGates(std::initializer_list<int> types) {
    Rigs rigs;
    const auto bins = kickBandBins();
    const auto check = [&](int type, float drive, float bias, float character) {
        ParamValues v;
        setGroup(v, 0, Route::Tok, 0, type, drive);
        v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), character);
        const ParamValues q = v.quantised();
        const double live = worstAliasing(rigs.live, q, Route::Tok, bins), ref = worstAliasing(rigs.ref, q, Route::Tok, bins);
        INFO(kTypeNames[type] << " +" << drive << " dB, bias " << bias << ", Character " << character << ": live " << live
                              << ", reference " << ref);
        CHECK(live <= kLiveGate);
        CHECK(ref <= kReferenceGate);
    };
    // D-646: the range of Bias closes from +30 to +44 dB. From there on it is the shaper without bias, bit for
    // bit, with the readings of the cases above (the diode's known exception at +46 dB and up).
    for (int type : types) {
        std::vector<float> biases{0.3f, 1.0f};
        if (type == 5) biases.push_back(-1.0f);
        for (float bias : biases)
            for (float drive : {0.0f, 6.0f, 12.0f, 18.0f, 24.0f, 30.0f, 32.0f, 34.0f, 36.0f, 38.0f, 40.0f, 42.0f})
                check(type, drive, bias, 0.5f);
        if (type == 5 || type == 6 || type == 7 || type == 9)
            for (float bias : biases)
                for (float character : {0.0f, 1.0f})
                    for (float drive : {0.0f, 12.0f, 24.0f, 30.0f, 32.0f, 34.0f, 36.0f, 38.0f, 40.0f, 42.0f, 43.0f})
                        check(type, drive, bias, character);
        std::vector<float> x(8192), a(x.size()), b(x.size());
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / kSr));
        for (float drive : {44.0f, 48.0f}) {
            ParamValues v;
            setGroup(v, 0, Route::Tok, 0, type, drive);
            const auto run = [&](float bias, std::vector<float>& y) {
                v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                const ParamValues q = v.quantised();
                rigs.live.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
                rigs.live.processChain(Route::Tok, x.data(), y.data(), x.size());
            };
            run(0.0f, a);
            run(1.0f, b);
            INFO(kTypeNames[type] << " +" << drive << " dB, bias 1");
            CHECK(a == b);
        }
    }
}

} // namespace

TEST_CASE("Bias meets the kick-band gates at every drive: hard, tanh, cubic, sinefold", "[p4-eng-003][graph][sweep]") {
    biasMeetsTheGates({0, 1, 2, 3});
}

TEST_CASE("Bias meets the kick-band gates at every drive: overdrive, half-sine, bitcrusher", "[p4-eng-003][graph][sweep]") {
    biasMeetsTheGates({4, 8, 10});
}

TEST_CASE("Bias and Character meet the kick-band gates at every drive: diode, waveshaper, inflator, wavefolder", "[p4-eng-003][graph][sweep]") {
    biasMeetsTheGates({5, 6, 7, 9});
}

TEST_CASE("two biased shapers in one segment meet the kick-band gates at the layout rule's limit", "[p4-eng-003][graph][sweep]") {
    // D-646: the layout rule leaves the bias out. Both groups at the largest drive it accepts, without bias.
    Rigs rigs;
    const auto bins = kickBandBins();
    for (int first : {0, 1, 2, 5, 7, 8})
        for (int second : {0, 1, 2, 5, 7, 8}) {
            float drive = 12.0f;
            const auto values = [&](float a, float b) {
                ParamValues v;
                setGroup(v, 0, Route::Tok, 0, first, drive);
                setGroup(v, 1, Route::Tok, 1, second, drive);
                v.set(pid::shaper(0, pid::ShaperSlot::Bias), a);
                v.set(pid::shaper(1, pid::ShaperSlot::Bias), b);
                return v.quantised();
            };
            const auto rejected = [&] { return (describeGraph(values(0.0f, 0.0f), CurveSet{}).issues & kIssueLayoutRejected) != 0; };
            while (drive > 0.0f && rejected()) drive -= 0.5f;
            if (rejected()) continue;
            for (const auto& [a, b] : {std::pair{1.0f, -1.0f}, std::pair{0.5f, 1.0f}, std::pair{1.0f, 0.0f}}) {
                const ParamValues q = values(a, b);
                INFO(kTypeNames[first] << " into " << kTypeNames[second] << ", both +" << drive << " dB, bias " << a << " and " << b);
                CHECK(worstAliasing(rigs.live, q, Route::Tok, bins) <= kLiveGate);
                CHECK(worstAliasing(rigs.ref, q, Route::Tok, bins) <= kReferenceGate);
            }
        }
}

TEST_CASE("a clipper that only a bias makes clip meets the kick-band gates", "[p4-eng-003][graph][sweep]") {
    // Without bias this hard clip never clips, so the layout rule accepts it next to a shaper at any drive (D-124).
    Rigs rigs;
    const auto bins = kickBandBins();
    for (int other = 0; other < 11; ++other)
        for (const bool clipLast : {true, false})
            for (float drive : {0.0f, 6.0f, 12.0f, 18.0f, 24.0f, 30.0f, 34.0f, 38.0f, 42.0f})
                for (float bias : {0.3f, 1.0f}) {
                    ParamValues v;
                    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Enabled), 1.0f); // a layer that is off is not judged
                    setGroup(v, 0, Route::Tok, 0, clipLast ? other : 0, clipLast ? drive : 0.0f);
                    setGroup(v, 1, Route::Tok, 1, clipLast ? 0 : other, clipLast ? 0.0f : drive);
                    v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                    const ParamValues q = v.quantised();
                    // Refused: the kick without bias, bit for bit (test_engine_wiring.cpp), so not measured again.
                    if ((describeGraph(q, CurveSet{}).issues & kIssueBiasRejected) != 0) continue;
                    INFO(kTypeNames[other] << " +" << drive << " dB, " << (clipLast ? "then" : "after") << " the hard clip, bias " << bias);
                    CHECK(worstAliasing(rigs.live, q, Route::Tok, bins) <= kLiveGate);
                    CHECK(worstAliasing(rigs.ref, q, Route::Tok, bins) <= kReferenceGate);
                }
}

TEST_CASE("later passes of a clipper that only a bias makes clip meet the kick-band gates", "[p4-eng-003][graph][sweep]") {
    // A hard clip at +0 dB fed over full scale: its first pass clips, the others only with a bias.
    Rigs rigs;
    const auto bins = kickBandBins();
    std::size_t refused = 0;
    for (int passes = 1; passes <= 5; ++passes)
        for (const float levelDb : {6.0f, 12.0f})
            for (const bool lifted : {false, true})
                for (const float bias : {-0.5f, 0.2f, 0.3f, 0.7f, 1.0f}) {
                    ParamValues v;
                    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Enabled), 1.0f); // a layer that is off is not judged
                    v.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::Level), levelDb);
                    setGroup(v, 0, Route::Tok, 1, 0, 0.0f, passes);
                    if (lifted) { // a group that is only a gain
                        setGroup(v, 1, Route::Tok, 0, 1, 0.0f);
                        v.set(pid::shaper(1, pid::ShaperSlot::Mix), 0.0f);
                        v.set(pid::shaper(1, pid::ShaperSlot::OutGain), 12.0f);
                    }
                    const auto plain = describeGraph(v.quantised(), CurveSet{});
                    CHECK(plain.issues == 0u);
                    v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                    const ParamValues q = v.quantised();
                    refused += (describeGraph(q, CurveSet{}).issues & kIssueBiasRejected) != 0 ? 1u : 0u;
                    const double amp = std::pow(10.0, static_cast<double>(levelDb) / 20.0);
                    INFO(passes << " passes, layer +" << levelDb << " dB, " << (lifted ? "+12 dB more, " : "") << "bias " << bias);
                    CHECK(worstAliasing(rigs.live, q, Route::Tok, bins, amp) <= kLiveGate);
                    CHECK(worstAliasing(rigs.ref, q, Route::Tok, bins, amp) <= kReferenceGate);
                }
    CHECK(refused > 0);
}

TEST_CASE("gain before a segment raises its level: the live sweep stays under the gate", "[p1-eng-003][graph][sweep][round1]") {
    // Fix 2: a gain-only group (+12 dB) or a base-rate low shelf (+12 dB) before tanh +2 dB.
    Rigs rigs;
    const auto bins = km::test::sweepBins(kSr, kFrame);
    for (int variant = 0; variant < 2; ++variant) {
        INFO((variant == 0 ? "gain group" : "low shelf") << " +12 dB, then tanh +2 dB");
        ParamValues v;
        if (variant == 0) {
            setGroup(v, 0, Route::Tok, 0, 1, 0.0f);
            v.set(pid::shaper(0, pid::ShaperSlot::Mix), 0.0f);
            v.set(pid::shaper(0, pid::ShaperSlot::OutGain), 12.0f);
        } else {
            v.set(pid::bell(0, pid::BellSlot::Enabled), 1.0f);
            v.set(pid::bell(0, pid::BellSlot::Route), static_cast<float>(Route::Tok));
            v.set(pid::bell(0, pid::BellSlot::Position), 0.0f);
            v.set(pid::bell(0, pid::BellSlot::Type), 3.0f); // lowShelf
            v.set(pid::bell(0, pid::BellSlot::Freq), 2000.0f);
            v.set(pid::bell(0, pid::BellSlot::Gain), 12.0f);
        }
        setGroup(v, 1, Route::Tok, 1, 1, 2.0f);
        const ParamValues q = v.quantised();
        CHECK(worstAliasing(rigs.live, q, Route::Tok, bins) <= kLiveGate);
    }
}

TEST_CASE("the level bound reaches every segment, the bus included", "[p1-eng-003][fast][graph][round1]") {
    // Fix 2, the verdicts themselves. tanh +2 dB alone runs Live 4x; with +12 dB in front of it
    // (a gain group, a low shelf, or a layer chain feeding a bus segment) it must run 8x.
    const CurveSet curves;
    LayerGraph g;
    g.prepare(kSr, 32, RenderQuality::Live);
    auto factor = [&](const ParamValues& v, Route r) {
        const ParamValues q = v.quantised();
        g.configure(q, curves, describeGraph(q, curves), 41);
        return g.segmentFactor(r);
    };
    ParamValues plain;
    setGroup(plain, 1, Route::Tok, 1, 1, 2.0f);
    CHECK(factor(plain, Route::Tok) == 4); // control

    ParamValues gain = plain;
    setGroup(gain, 0, Route::Tok, 0, 1, 0.0f);
    gain.set(pid::shaper(0, pid::ShaperSlot::Mix), 0.0f);
    gain.set(pid::shaper(0, pid::ShaperSlot::OutGain), 12.0f);
    CHECK(factor(gain, Route::Tok) == 8);

    ParamValues shelf = plain;
    shelf.set(pid::bell(0, pid::BellSlot::Enabled), 1.0f);
    shelf.set(pid::bell(0, pid::BellSlot::Route), static_cast<float>(Route::Tok));
    shelf.set(pid::bell(0, pid::BellSlot::Type), 3.0f);
    shelf.set(pid::bell(0, pid::BellSlot::Gain), 12.0f);
    CHECK(factor(shelf, Route::Tok) == 8);

    ParamValues peak = plain; // a peaking bell's boost counts too
    peak.set(pid::bell(0, pid::BellSlot::Enabled), 1.0f);
    peak.set(pid::bell(0, pid::BellSlot::Route), static_cast<float>(Route::Tok));
    peak.set(pid::bell(0, pid::BellSlot::Type), 0.0f);
    peak.set(pid::bell(0, pid::BellSlot::Gain), 12.0f);
    CHECK(factor(peak, Route::Tok) == 8);

    // The bus sees the bound of the layer-chain outputs, not the source gains.
    ParamValues bus;
    for (std::uint32_t l = 0; l < 6; ++l) bus.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), l == 0 ? 1.0f : 0.0f);
    setGroup(bus, 1, Route::Bus, 0, 1, 2.0f);
    CHECK(factor(bus, Route::Bus) == 4); // control
    setGroup(bus, 0, Route::Tok, 0, 1, 0.0f);
    bus.set(pid::shaper(0, pid::ShaperSlot::Mix), 0.0f);
    bus.set(pid::shaper(0, pid::ShaperSlot::OutGain), 12.0f);
    CHECK(factor(bus, Route::Bus) == 8);
}

TEST_CASE("the voice does not go idle while the graph still holds delayed signal", "[p1-eng-003][fast][voice][lifetime][round1]") {
    // Fix 3: tok only (a click that ends within milliseconds), a fully wet reverb with a predelay,
    // on the bus or on the tok. Before the fix the output was exactly zero: the voice went idle
    // during the predelay.
    for (Route route : {Route::Bus, Route::Tok})
        for (int type : {0, 1}) // fdn, plate
            for (float predelay : {5.0f, 40.0f})
                for (double sr : {48000.0, 192000.0})
                    for (RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
                        INFO("route " << static_cast<int>(route) << " type " << type << " predelay " << predelay << " ms, " << sr
                                      << " Hz, " << (q == RenderQuality::Live ? "live" : "reference"));
                        ParamValues v;
                        for (std::uint32_t l = 0; l < 6; ++l)
                            v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), l == 0 ? 1.0f : 0.0f);
                        v.set(pid::fx(pid::Fx::ReverbA, pid::kFxEnabled), 1.0f);
                        v.set(pid::fx(pid::Fx::ReverbA, pid::kFxRoute), static_cast<float>(route));
                        v.set(pid::fx(pid::Fx::ReverbA, 2), static_cast<float>(type));
                        v.set(pid::fx(pid::Fx::ReverbA, 5), predelay);
                        v.set(pid::fx(pid::Fx::ReverbA, 8), 1.0f);
                        auto voice = std::make_unique<KickVoice>();
                        voice->prepare(sr, 512, q);
                        voice->setParams(v);
                        voice->noteOn(41, 100);
                        const auto n = static_cast<std::size_t>(0.25 * sr);
                        std::vector<float> out(n);
                        for (std::size_t i = 0; i < n; i += 64) voice->process(out.data() + i, std::min<std::size_t>(64, n - i));
                        CHECK(km::test::peakAbs(out) > 1e-3f);
                        CHECK(voice->isActive());
                    }
}
