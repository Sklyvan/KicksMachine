// P1-ENG-003, DSP review round 2 of PR #33 (D-254 round 2): no 16x tier in Live, a level walk that
// is a peak bound for any input, the bus clipper judged from the graph output bound, and the voice
// hold restarted by audible graph output. Written before the fixes: each case fails on f05e48e
// (the bound, hold-floor, warning and first-arrival cases do not compile there).
#include "TestUtils.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <string>
#include <tuple>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;
using pid::Fx;
using pid::fx;

namespace {

void setGroup(ParamValues& v, std::uint32_t g, Route r, int pos, int type, float driveDb) {
    v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(r));
    v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(pos));
    v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(g, pid::ShaperSlot::Drive), driveDb);
}

void gainGroup(ParamValues& v, std::uint32_t g, Route r, int pos, float gainDb) {
    setGroup(v, g, r, pos, 1, 0.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Mix), 0.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::OutGain), gainDb);
}

void fxOn(ParamValues& v, Fx f, Route r = Route::Tok, int pos = 0) {
    v.set(fx(f, pid::kFxEnabled), 1.0f);
    v.set(fx(f, pid::kFxRoute), static_cast<float>(r));
    v.set(fx(f, pid::kFxPosition), static_cast<float>(pos));
}

void bellOn(ParamValues& v, int type, float hz, float gainDb, float q) {
    v.set(pid::bell(0, pid::BellSlot::Enabled), 1.0f);
    v.set(pid::bell(0, pid::BellSlot::Route), static_cast<float>(Route::Tok));
    v.set(pid::bell(0, pid::BellSlot::Position), 0.0f);
    v.set(pid::bell(0, pid::BellSlot::Type), static_cast<float>(type));
    v.set(pid::bell(0, pid::BellSlot::Freq), hz);
    v.set(pid::bell(0, pid::BellSlot::Gain), gainDb);
    v.set(pid::bell(0, pid::BellSlot::Q), q);
}

void onlyLayer(ParamValues& v, pid::Layer on) {
    for (std::uint32_t l = 0; l < 6; ++l)
        v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), static_cast<pid::Layer>(l) == on ? 1.0f : 0.0f);
}

int factor(const ParamValues& v, Route r, RenderQuality quality = RenderQuality::Live, double sr = 48000.0) {
    LayerGraph g;
    g.prepare(sr, 32, quality);
    const ParamValues q = v.quantised();
    g.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
    return g.segmentFactor(r);
}

/// Largest |output| through the tok chain for one input, from a zero state.
double peakThrough(LayerGraph& g, const ParamValues& q, const GraphDesc& d, const std::vector<float>& x) {
    g.configure(q, CurveSet{}, d, 41);
    std::vector<float> y(x.size());
    g.processChain(Route::Tok, x.data(), y.data(), x.size());
    double pk = 0.0;
    for (float s : y) pk = std::max(pk, static_cast<double>(std::abs(s)));
    return pk;
}

} // namespace

TEST_CASE("Live never runs 16x: above an argument of 16 it stays at IIR 8x and says so", "[p1-eng-003][fast][graph][round2]") {
    for (double sr : {48000.0, 192000.0}) {
        INFO(sr << " Hz");
        ParamValues v;
        setGroup(v, 0, Route::Tok, 0, 5, 30.0f); // diode +30 dB: argument 31.6
        CHECK(factor(v, Route::Tok, RenderQuality::Live, sr) == 8);
        CHECK(factor(v, Route::Tok, RenderQuality::Reference, sr) == 8);
        CHECK((describeGraph(v.quantised(), CurveSet{}).warnings & kWarnLiveQualityReduced) != 0);
        ParamValues c; // control: +24 dB is an argument of 15.85, under 16
        setGroup(c, 0, Route::Tok, 0, 5, 24.0f);
        CHECK(factor(c, Route::Tok, RenderQuality::Live, sr) == 8);
        CHECK((describeGraph(c.quantised(), CurveSet{}).warnings & kWarnLiveQualityReduced) == 0);
    }
}

TEST_CASE("every block's bound holds for any input: impulse response L1, swept sines and squares", "[p1-eng-003][slow][graph][round2]") {
    // The L1 norm of a linear block's impulse response is the largest output peak over all inputs
    // bounded by 1 (the input sign(h[-n]) reaches it); sines and squares are reported alongside.
    struct Case {
        std::string name;
        std::function<void(ParamValues&)> set;
        double seconds;
    };
    std::vector<Case> cases;
    const char* bellNames[7] = {"peak", "low cut", "high cut", "low shelf", "high shelf", "notch", "band-pass"};
    for (int type = 0; type < 7; ++type)
        for (float hz : {20.0f, 1000.0f, 18000.0f})
            for (float q : {0.1f, 0.707f, 4.0f, 40.0f})
                for (float gain : {-30.0f, 12.0f, 30.0f}) {
                    if ((type == 1 || type == 2 || type >= 5) && gain != 12.0f) continue; // these have no gain
                    cases.push_back({std::string("bell ") + bellNames[type] + " " + std::to_string(hz) + " Hz Q " + std::to_string(q) +
                                         " gain " + std::to_string(gain),
                                     [=](ParamValues& v) { bellOn(v, type, hz, gain, q); }, hz < 100.0f && q > 1.0f ? 3.0 : 0.5});
                }
    for (int pol = 0; pol < 2; ++pol)
        for (float fb : {0.0f, 0.5f, 0.95f})
            for (float mix : {0.5f, 1.0f})
                for (int kt = 0; kt < 2; ++kt)
                    cases.push_back({"flanger pol " + std::to_string(pol) + " fb " + std::to_string(fb) + " mix " + std::to_string(mix) +
                                         " keyTrack " + std::to_string(kt),
                                     [=](ParamValues& v) {
                                         fxOn(v, Fx::Flanger);
                                         v.set(fx(Fx::Flanger, 2), static_cast<float>(kt));
                                         v.set(fx(Fx::Flanger, 3), 0.37f);
                                         v.set(fx(Fx::Flanger, 4), 0.05f);
                                         v.set(fx(Fx::Flanger, 5), fb);
                                         v.set(fx(Fx::Flanger, 6), static_cast<float>(pol));
                                         v.set(fx(Fx::Flanger, 7), mix);
                                     },
                                     fb > 0.9f ? 2.0 : 0.5});
    for (float r : {0.0f, 0.7f, 0.99f})
        for (float mix : {0.25f, 0.75f, 1.0f})
            for (int st : {2, 16})
                cases.push_back({"phaser r " + std::to_string(r) + " mix " + std::to_string(mix) + " stages " + std::to_string(st),
                                 [=](ParamValues& v) {
                                     fxOn(v, Fx::Phaser);
                                     v.set(fx(Fx::Phaser, 2), 100.0f);
                                     v.set(fx(Fx::Phaser, 3), r);
                                     v.set(fx(Fx::Phaser, 4), static_cast<float>(st));
                                     v.set(fx(Fx::Phaser, 6), mix);
                                 },
                                 r > 0.9f ? 2.0 : 0.5});
    for (float r : {0.0f, 0.99f})
        for (float spread : {0.0f, 0.75f, 1.0f})
            cases.push_back({"phaser spread " + std::to_string(spread) + " r " + std::to_string(r),
                             [=](ParamValues& v) {
                                 fxOn(v, Fx::Phaser);
                                 v.set(fx(Fx::Phaser, 2), 73.0f);
                                 v.set(fx(Fx::Phaser, 3), r);
                                 v.set(fx(Fx::Phaser, 4), 16.0f);
                                 v.set(fx(Fx::Phaser, 5), spread);
                                 v.set(fx(Fx::Phaser, 6), 1.0f);
                             },
                             2.0});
    for (int st : {1, 16, 128})
        for (float sp : {0.1f, 1.0f, 10.0f})
            for (float mix : {0.5f, 1.0f})
                cases.push_back({"disperser stages " + std::to_string(st) + " spread " + std::to_string(sp) + " mix " + std::to_string(mix),
                                 [=](ParamValues& v) {
                                     fxOn(v, Fx::Disperser);
                                     v.set(fx(Fx::Disperser, 2), 1000.0f);
                                     v.set(fx(Fx::Disperser, 3), sp);
                                     v.set(fx(Fx::Disperser, 4), static_cast<float>(st));
                                     v.set(fx(Fx::Disperser, 5), mix);
                                 },
                                 1.0});
    cases.push_back({"ring mix 1", [](ParamValues& v) { fxOn(v, Fx::RingMod); v.set(fx(Fx::RingMod, 3), 1.0f); }, 0.5});
    for (int type = 0; type < 2; ++type)
        cases.push_back({"reverb A type " + std::to_string(type) + " wet, decay 10 s",
                         [=](ParamValues& v) {
                             fxOn(v, Fx::ReverbA);
                             v.set(fx(Fx::ReverbA, 2), static_cast<float>(type));
                             v.set(fx(Fx::ReverbA, 3), 10.0f);
                             v.set(fx(Fx::ReverbA, 8), 1.0f);
                         },
                         4.0});
    cases.push_back({"resonator wet, bright 1", [](ParamValues& v) {
                         fxOn(v, Fx::Resonator);
                         v.set(fx(Fx::Resonator, 6), 1.0f);
                         v.set(fx(Fx::Resonator, 7), 1.0f);
                     },
                     1.0});

    for (double sr : {48000.0, 192000.0}) {
        LayerGraph g;
        g.prepare(sr, 32, RenderQuality::Live);
        for (const Case& c : cases) {
            ParamValues v;
            c.set(v);
            const ParamValues q = v.quantised();
            const GraphDesc d = describeGraph(q, CurveSet{});
            REQUIRE(d.size(Route::Tok) == 1);
            const double bound = static_cast<double>(d.at(Route::Tok, 0).bound);
            const auto n = static_cast<std::size_t>(c.seconds * sr);
            std::vector<float> x(n, 0.0f);
            x[0] = 1.0f;
            g.configure(q, CurveSet{}, d, 41);
            std::vector<float> y(n);
            g.processChain(Route::Tok, x.data(), y.data(), n);
            double l1 = 0.0;
            for (float s : y) l1 += std::abs(static_cast<double>(s));
            double sine = 0.0, square = 0.0;
            const auto m = static_cast<std::size_t>(std::min(c.seconds, 0.5) * sr);
            std::vector<float> t(m);
            for (int k = 0; k <= 24; ++k) {
                const double hz = 20.0 * std::pow(1000.0, k / 24.0);
                for (std::size_t i = 0; i < m; ++i) t[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
                sine = std::max(sine, peakThrough(g, q, d, t));
                if (k % 4 == 0) {
                    for (float& s : t) s = s >= 0.0f ? 1.0f : -1.0f;
                    square = std::max(square, peakThrough(g, q, d, t));
                }
            }
            INFO(c.name << " at " << sr << " Hz: bound " << bound << ", impulse L1 " << l1 << ", sine " << sine << ", square " << square);
            CHECK(l1 <= bound * 1.0001);
            CHECK(sine <= bound * 1.0001);
            CHECK(square <= bound * 1.0001);
        }
    }
    // No finite bound is claimed for the resonator and the reverbs: the walk carries kUnboundedLevel.
    ParamValues r;
    fxOn(r, Fx::ReverbB, Route::Bus);
    r.set(fx(Fx::ReverbB, 8), 0.3f);
    CHECK(static_cast<double>(describeGraph(r.quantised(), CurveSet{}).at(Route::Bus, 0).bound) >= kUnboundedLevel);
}

TEST_CASE("effects raise the level a segment is judged at", "[p1-eng-003][fast][graph][round2]") {
    // tanh +2 dB alone runs 4x in Live (control). After an effect whose bound exceeds +3 dB it runs
    // 8x; after a reverb the level is unbounded, so two saturators cannot pair (D-190).
    ParamValues c;
    setGroup(c, 1, Route::Tok, 1, 1, 2.0f);
    CHECK(factor(c, Route::Tok) == 4);
    for (Fx f : {Fx::Disperser, Fx::Flanger, Fx::Phaser, Fx::ReverbA, Fx::Resonator}) {
        INFO("effect " << static_cast<int>(f));
        ParamValues v = c;
        fxOn(v, f, Route::Tok, 0);
        if (f == Fx::ReverbA) v.set(fx(Fx::ReverbA, 8), 1.0f);
        CHECK(factor(v, Route::Tok) == 8);
    }
    ParamValues pair;
    setGroup(pair, 1, Route::Tok, 1, 1, 2.0f);
    setGroup(pair, 2, Route::Tok, 2, 1, 2.0f);
    const GraphDesc ok = describeGraph(pair.quantised(), CurveSet{});
    CHECK((ok.issues & kIssueLayoutRejected) == 0); // control: argument 1.26, the pair is legal
    fxOn(pair, Fx::ReverbA, Route::Tok, 0);
    pair.set(fx(Fx::ReverbA, 8), 1.0f);
    const GraphDesc d = describeGraph(pair.quantised(), CurveSet{});
    CHECK((d.issues & kIssueLayoutRejected) != 0);
    REQUIRE(d.size(Route::Tok) == 3);
    CHECK(d.at(Route::Tok, 1).active);
    CHECK_FALSE(d.at(Route::Tok, 2).active);
}

TEST_CASE("the bus clipper is judged from the graph output bound", "[p1-eng-003][fast][voice][round2]") {
    // Tail only, bus clipper drive +2 dB: Live 4x without gain; a gain-only +12 dB group on the tail
    // chain or on the bus puts +12 dB in front of the clipper, as +14 dB of drive would.
    auto clipFactor = [](const std::function<void(ParamValues&)>& extra) {
        ParamValues v;
        onlyLayer(v, pid::Layer::Tail);
        v.set(pid::fx(Fx::BusClip, pid::kBusClipDrive), 2.0f);
        extra(v);
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(48000.0, 512, RenderQuality::Live);
        voice->setParams(v);
        voice->noteOn(41, 100);
        std::vector<float> out(4800);
        voice->process(out.data(), out.size());
        return voice->clipOversampling();
    };
    CHECK(clipFactor([](ParamValues&) {}) == 4);
    CHECK(clipFactor([](ParamValues& v) { v.set(pid::fx(Fx::BusClip, pid::kBusClipDrive), 14.0f); }) == 8);
    CHECK(clipFactor([](ParamValues& v) { gainGroup(v, 0, Route::Tail, 0, 12.0f); }) == 8);
    CHECK(clipFactor([](ParamValues& v) { gainGroup(v, 0, Route::Bus, 0, 12.0f); }) == 8);
}

TEST_CASE("late flanger echoes and reverb tails keep the voice alive", "[p1-eng-003][fast][voice][lifetime][round2]") {
    // Tok only (a click). A fully wet, key-tracked flanger at k 16 on note 24 (delay 0.25 s, the
    // longest) and feedback 0.95 echoes for seconds, with near-silent gaps longer than the old hold
    // (delay + 10 ms after the last source): on f05e48e the voice went idle at 0.56 s. A fully wet
    // 3 s reverb rings as long (a guard). The hold restarts on every sub-block above kGraphHoldFloor.
    for (int variant = 0; variant < 2; ++variant)
        for (double sr : {48000.0, 192000.0}) {
            INFO((variant == 0 ? "flanger" : "reverb") << " at " << sr << " Hz");
            ParamValues v;
            onlyLayer(v, pid::Layer::Tok);
            if (variant == 0) {
                fxOn(v, Fx::Flanger);
                v.set(fx(Fx::Flanger, 2), 1.0f);
                v.set(fx(Fx::Flanger, 3), 16.0f);
                v.set(fx(Fx::Flanger, 5), 0.95f);
                v.set(fx(Fx::Flanger, 7), 1.0f);
            } else {
                fxOn(v, Fx::ReverbA);
                v.set(fx(Fx::ReverbA, 3), 3.0f);
                v.set(fx(Fx::ReverbA, 8), 1.0f);
            }
            auto voice = std::make_unique<KickVoice>();
            voice->prepare(sr, 512, RenderQuality::Live);
            voice->setParams(v);
            voice->noteOn(variant == 0 ? 24 : 41, 100);
            const auto n = static_cast<std::size_t>(1.3 * sr), from = static_cast<std::size_t>(0.8 * sr);
            std::vector<float> out(n);
            for (std::size_t i = 0; i < n; i += 64) voice->process(out.data() + i, std::min<std::size_t>(64, n - i));
            double late = 0.0;
            for (std::size_t i = from; i < n; ++i) late = std::max(late, static_cast<double>(std::abs(out[i])));
            CHECK(late > 1e-5);
            CHECK(voice->isActive());
        }
}

TEST_CASE("reverb first arrivals stay under kReverbFirstArrivalSeconds", "[p1-eng-003][fast][graph][round2]") {
    // Pins the hold allowance: from an impulse at predelay 0, the first output above kGraphHoldFloor.
    for (int type = 0; type < 2; ++type)
        for (const auto& [damping, mod, size] : {std::tuple{500.0f, 0.2f, 0.5f}, {20000.0f, 0.2f, 0.5f}, {500.0f, 1.0f, 0.5f}, {20000.0f, 1.0f, 0.5f},
                                                 {500.0f, 1.0f, 1.0f}, {20000.0f, 0.2f, 1.0f}, {500.0f, 1.0f, 0.0f}})
            for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
                INFO("type " << type << " damping " << damping << " modulation " << mod << " size " << size << " at " << sr << " Hz");
                ParamValues v;
                fxOn(v, Fx::ReverbA);
                v.set(fx(Fx::ReverbA, 2), static_cast<float>(type));
                v.set(fx(Fx::ReverbA, 4), damping);
                v.set(fx(Fx::ReverbA, 6), size);
                v.set(fx(Fx::ReverbA, 7), mod);
                v.set(fx(Fx::ReverbA, 8), 1.0f);
                const ParamValues q = v.quantised();
                LayerGraph g;
                g.prepare(sr, 32, RenderQuality::Live);
                g.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
                const auto n = static_cast<std::size_t>(kReverbFirstArrivalSeconds * sr);
                std::vector<float> x(n, 0.0f), y(n);
                x[0] = 1.0f;
                g.processChain(Route::Tok, x.data(), y.data(), n);
                std::size_t first = n;
                for (std::size_t i = 0; i < n; ++i)
                    if (std::abs(y[i]) > kGraphHoldFloor) {
                        first = i;
                        break;
                    }
                CHECK(first < n);
            }
}

TEST_CASE("a disabled layer's chain does not hold the voice", "[p1-eng-003][fast][graph][round2]") {
    for (bool enabled : {false, true}) {
        ParamValues v;
        onlyLayer(v, enabled ? pid::Layer::Tick : pid::Layer::Tok);
        fxOn(v, Fx::Flanger, Route::Tick);
        v.set(fx(Fx::Flanger, 2), 0.0f);
        v.set(fx(Fx::Flanger, 4), 25.0f);
        const ParamValues q = v.quantised();
        LayerGraph g;
        g.prepare(48000.0, 32, RenderQuality::Live);
        g.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        INFO("tick " << (enabled ? "on" : "off") << ": hold " << g.holdSamples());
        if (enabled) CHECK(g.holdSamples() >= 0.025 * 48000.0);
        else CHECK(g.holdSamples() == static_cast<double>(LayerGraph::kChunk));
    }
}
