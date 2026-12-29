// P3-DSP-026B: two runs of shapers in one chain, split by an effect or by a group that only passes its gain on.
// A run leaves content between 0.4167 fs and half the rate. The next run would mix it down into the audible band, so
// every run band-limits its input, as the first one of a route does (D-355).
#include "PresetCorpus.h"
#include "TestUtils.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr std::size_t kFrame = 16384, kSettle = 32768;
constexpr int kHard = 0, kTanh = 1;
enum class Split { Ring, Flanger, GainOnly };
constexpr const char* name(Split s) { return s == Split::Ring ? "ring" : s == Split::Flanger ? "flanger" : "gain-only group"; }

void group(ParamValues& v, std::uint32_t g, Route route, int type, float drive, int position) {
    v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(route));
    v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(position));
    v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(g, pid::ShaperSlot::Drive), drive);
}

void splitAt(ParamValues& v, Split split, Route route, int position) {
    if (split == Split::GainOnly) {
        group(v, 3, route, kHard, 0.0f, position);
        v.set(pid::shaper(3, pid::ShaperSlot::Mix), 0.0f);
        return;
    }
    const auto fx = split == Split::Ring ? pid::Fx::RingMod : pid::Fx::Flanger;
    v.set(pid::fx(fx, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(fx, pid::kFxRoute), static_cast<float>(route));
    v.set(pid::fx(fx, pid::kFxPosition), static_cast<float>(position));
    v.set(pid::fx(fx, split == Split::Ring ? 3 : 7), 0.0f); // mix
}

std::vector<float> through(const ParamValues& v, Route route, RenderQuality quality, double sr, std::size_t bin, double amp) {
    const auto g = std::make_unique<LayerGraph>();
    g->prepare(sr, 32, quality);
    const ParamValues q = v.quantised();
    const CurveSet curves;
    g->configure(q, curves, describeGraph(q, curves), 41);
    std::vector<float> x(kSettle + kFrame), y(x.size());
    for (std::size_t n = 0; n < x.size(); ++n)
        x[n] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(n % kFrame) /
                                                 static_cast<double>(kFrame)));
    g->processChain(route, x.data(), y.data(), x.size());
    return y;
}

/// Energy from 0.4167 of the rate up to half of it, in dBFS.
double aboveBand(const std::vector<float>& y) {
    const auto p = km::test::coherentPowerDbfsLinear(y.data() + kSettle, kFrame);
    double e = 0.0;
    for (auto i = static_cast<std::size_t>(0.4167 * kFrame) + 1; i < p.size(); ++i) e += p[i];
    return 10.0 * std::log10(std::max(e, 1e-30));
}

double worstTone(const ParamValues& v, RenderQuality quality, const std::vector<std::size_t>& bins) {
    double worst = -400.0;
    for (const auto bin : bins) {
        const auto y = through(v, Route::Tok, quality, 48000.0, bin, 1.0);
        worst = std::max(worst, km::test::aliasedEnergyDbfs(y.data() + kSettle, kFrame, bin, 48000.0));
    }
    return worst;
}

std::vector<std::size_t> kickBandBins() {
    std::vector<std::size_t> bins;
    for (int i = 2; i < 48; i += 3) {
        auto bin = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) * static_cast<double>(kFrame) / 48000.0);
        bins.push_back(bin % 2 == 0 ? bin - 1 : bin);
    }
    return bins;
}

} // namespace

TEST_CASE("every run of a split chain band-limits its input, not only the first", "[p3-dsp-026b][bandlimit][graph]") {
    // The first run clips hard and is turned down 24 dB, so the next runs stay linear and add nothing of their own.
    // What is above the band after them came through them. Then a second clipper as the second run, and a third run
    // behind it, so the rule can not stop at the second.
    for (const Route route : {Route::Tok, Route::Tail, Route::Bus})
        for (const Split split : {Split::Ring, Split::Flanger, Split::GainOnly})
            for (const RenderQuality quality : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference})
                for (const double sr : {48000.0, 96000.0}) {
                    ParamValues v;
                    group(v, 0, route, kHard, 24.0f, 0);
                    v.set(pid::shaper(0, pid::ShaperSlot::OutGain), -24.0f);
                    const auto one = through(v, route, quality, sr, 275, 1.0);
                    splitAt(v, split, route, 1);
                    group(v, 1, route, kTanh, 0.0f, 2);
                    const auto two = through(v, route, quality, sr, 275, 1.0);
                    INFO(name(split) << " on route " << static_cast<int>(route) << ", quality " << static_cast<int>(quality) << ", rate " << sr);
                    CAPTURE(aboveBand(one), aboveBand(two));
                    REQUIRE(aboveBand(one) > -70.0); // the first run does leave something there
                    CHECK(aboveBand(two) < aboveBand(one) - 40.0);
                    group(v, 1, route, kHard, 48.0f, 2); // over the 24 dB, so this run clips again
                    v.set(pid::shaper(1, pid::ShaperSlot::OutGain), -24.0f);
                    const auto clippedAgain = through(v, route, quality, sr, 275, 1.0);
                    splitAt(v, split == Split::Ring ? Split::Flanger : Split::Ring, route, 3);
                    group(v, 2, route, kTanh, 0.0f, 4);
                    const auto three = through(v, route, quality, sr, 275, 1.0);
                    CAPTURE(aboveBand(clippedAgain), aboveBand(three));
                    REQUIRE(aboveBand(clippedAgain) > -70.0);
                    CHECK(aboveBand(three) < aboveBand(clippedAgain) - 40.0);
                }
}

TEST_CASE("split chains hold the aliasing limits on tones in the band of a kick", "[p3-dsp-026b][aliasing][graph]") {
    struct Pair {
        int first;
        float firstDrive, secondDrive;
    };
    for (const Pair p : {Pair{kTanh, 6.0f, 0.0f}, Pair{kTanh, 12.0f, 0.0f}, Pair{kHard, 12.0f, 6.0f}})
        for (const Split split : {Split::Ring, Split::GainOnly}) {
            ParamValues v;
            group(v, 0, Route::Tok, p.first, p.firstDrive, 0);
            splitAt(v, split, Route::Tok, 1);
            group(v, 1, Route::Tok, kHard, p.secondDrive, 2);
            const double live = worstTone(v, RenderQuality::Live, kickBandBins());
            const double reference = worstTone(v, RenderQuality::Reference, kickBandBins());
            INFO(name(split) << ", type " << p.first << " +" << p.firstDrive << " dB into a hard clip +" << p.secondDrive << " dB");
            CAPTURE(live, reference);
            CHECK(live < -60.0);
            CHECK(reference < -80.0);
        }
}

TEST_CASE("split chains into a hard clip at +0 dB in Eco: readings that must not grow", "[p3-dsp-026b][aliasing][graph]") {
    // Over the live limit (docs/BLOCKERS.md): the second clip is judged as one that never clips and stays at 2x, but
    // the peaks that reach it stand up to 4.4 dB over the first clip's level. Before D-670 the first read -44.
    struct Row {
        int type;
        float drive;
        double eco;
    };
    for (const Row row : {Row{kHard, 12.0f, -56.76}, Row{kTanh, 12.0f, -57.74}, Row{kHard, 24.0f, -56.16}}) {
        ParamValues v;
        group(v, 0, Route::Tok, row.type, row.drive, 0);
        splitAt(v, Split::Ring, Route::Tok, 1);
        group(v, 1, Route::Tok, kHard, 0.0f, 2);
        const double eco = worstTone(v, RenderQuality::Eco, kickBandBins());
        INFO("type " << row.type << " +" << row.drive << " dB: " << eco);
        CHECK(eco < row.eco + 0.5);
    }
}

TEST_CASE("chainLatency tells the truth for one to three runs", "[p3-dsp-026b][latency][graph]") {
    for (const RenderQuality quality : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference})
        for (const double sr : {44100.0, 48000.0, 96000.0})
            for (int runs = 1; runs <= 3; ++runs) {
                ParamValues v;
                group(v, 0, Route::Tok, kTanh, 0.0f, 0);
                if (runs > 1) {
                    splitAt(v, Split::GainOnly, Route::Tok, 1);
                    group(v, 1, Route::Tok, kTanh, 0.0f, 2);
                }
                if (runs > 2) {
                    splitAt(v, Split::Ring, Route::Tok, 3);
                    group(v, 2, Route::Tok, kTanh, 0.0f, 4);
                }
                const auto g = std::make_unique<LayerGraph>();
                g->prepare(sr, 256, quality);
                const ParamValues q = v.quantised();
                const CurveSet curves;
                g->configure(q, curves, describeGraph(q, curves), 41);
                std::vector<float> x(16384, 0.0f), y(x.size());
                x[64] = 1e-3f; // small, so that the shapers are linear
                for (std::size_t i = 0; i < x.size(); i += 256) g->processChain(Route::Tok, x.data() + i, y.data() + i, 256);
                // The delay at the lowest frequencies is the centroid of the impulse response.
                double sum = 0.0, moment = 0.0;
                for (std::size_t i = 0; i < y.size(); ++i) {
                    sum += y[i];
                    moment += static_cast<double>(y[i]) * (static_cast<double>(i) - 64.0);
                }
                INFO(runs << " runs, quality " << static_cast<int>(quality) << ", rate " << sr << ": " << moment / sum << " against " << g->chainLatency(Route::Tok));
                CHECK(std::abs(moment / sum - g->chainLatency(Route::Tok)) < 0.05);
            }
}

TEST_CASE("aliasing sweep: two clippers in one run and in two runs", "[p3-dsp-026b][aliasing][sweep]") {
    // The acceptance test of the feature. In one run the layout rule may take a group out; split it may not.
    const auto bins = km::test::sweepBins(48000.0, kFrame);
    for (const bool split : {false, true}) {
        ParamValues v;
        group(v, 0, Route::Tok, kHard, 12.0f, 0);
        if (split) splitAt(v, Split::Ring, Route::Tok, 1);
        group(v, 1, Route::Tok, kHard, 6.0f, 2);
        // In one run the rule refuses the second clipper, so that half measures one clipper (docs/BLOCKERS.md).
        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
        CHECK(((d.issues & kIssueLayoutRejected) != 0u) == !split);
        CHECK(d.activeCount(Route::Tok) == (split ? 3 : 1));
        for (const RenderQuality quality : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            INFO((split ? "two runs" : "one run") << ", quality " << static_cast<int>(quality));
            CHECK(worstTone(v, quality, bins) < (quality == RenderQuality::Reference ? -80.0 : -60.0));
        }
    }
}

TEST_CASE("aliasing sweep: two shapers that both sound in one run", "[p3-dsp-026b][aliasing][sweep]") {
    struct Pair {
        int first, second;
    };
    const auto bins = km::test::sweepBins(48000.0, kFrame);
    for (const Pair p : {Pair{kHard, kTanh}, Pair{kTanh, kTanh}}) {
        ParamValues v;
        group(v, 0, Route::Tok, p.first, 6.0f, 0);
        group(v, 1, Route::Tok, p.second, 6.0f, 1);
        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
        REQUIRE(d.issues == kIssueNone);
        REQUIRE(d.activeCount(Route::Tok) == 2);
        for (const RenderQuality quality : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            const double worst = worstTone(v, quality, bins);
            INFO("types " << p.first << " into " << p.second << ", quality " << static_cast<int>(quality) << ": " << worst);
            CHECK(worst < (quality == RenderQuality::Reference ? -80.0 : -60.0));
        }
    }
}

TEST_CASE("the tail clippers of zaag_02 and zaag_03: tone readings that must not grow", "[p3-dsp-026b][aliasing][graph]") {
    // Over the limits also with every run band-limited (docs/BLOCKERS.md). Tones at the level of the layer, effects at
    // mix 0. Before: -11.3 / -12.2 and -16.9 / -22.8. A kick held on its note is far lower than these tones.
    struct Row {
        std::string_view preset;
        double live, reference;
    };
    int found = 0;
    for (const Row row : {Row{"zaag_02", -46.60, -69.04}, Row{"zaag_03", -43.87, -75.79}})
        for (const auto& entry : km::test::corpus()) {
            if (entry.name != row.preset) continue;
            ++found;
            ParamValues v = entry.effective;
            v.set(pid::fx(pid::Fx::Flanger, 7), 0.0f);
            const double amp = std::pow(10.0, v.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)) / 20.0);
            for (const bool stored : {false, true}) {
                double worst = -400.0;
                for (const auto bin : kickBandBins()) {
                    const auto y = through(v, Route::Tail, stored ? RenderQuality::Reference : RenderQuality::Live, 48000.0, bin, amp);
                    worst = std::max(worst, km::test::aliasedEnergyDbfs(y.data() + kSettle, kFrame, bin, 48000.0));
                }
                INFO(row.preset << (stored ? ", stored" : ", live"));
                CHECK(worst < (stored ? row.reference : row.live) + 0.5);
            }
        }
    CHECK(found == 2);
}
