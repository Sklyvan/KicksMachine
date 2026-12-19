// P1-ENG-003: the layer graph (contract docs/contracts/P1-ENG-003.md, D-253). Tok, optional Tick,
// Punch, Tail, Rumble and Noise layers, each a source followed by an ordered chain of registry
// blocks (shaper groups, EQ bells, effects), summed at the Bus, which has its own chain.
//
// Written before the implementation (D-226): against the stub in plugin/Source/engine/LayerGraph.*
// the cases that need a real graph fail, on the stated assertion; the control cases pass on the stub
// on purpose (they pin the stub-independent facts and prove the checks can fail).
//
// Sections: description (sort, cap, validate), JSON loader, the graph with injected sources
// (finite output, bus sum and gain-only bus chain, time alignment, hand-over), the voice
// (JSON to sound, equivalence with today's default voice, lifetime), and a seeded fuzz.
#include "AllocCounter.h"
#include "GoldenHarness.h"
#include "TestUtils.h"
#include "engine/Json.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

// ---------------------------------------------------------------- JSON description helpers

struct KV {
    std::string key, value;
};
KV on(const std::string& key, bool v = true) { return {key, v ? "true" : "false"}; }
KV num(const std::string& key, double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.9g", v);
    return {key, buf};
}
KV str(const std::string& key, const std::string& v) { return {key, "\"" + v + "\""}; }

std::string presetJson(const std::vector<KV>& params) {
    std::string s = R"({"format":"kicksmachine.preset","schema_version":2,"params":{)";
    for (std::size_t i = 0; i < params.size(); ++i) {
        if (i) s += ",";
        s += "\"" + params[i].key + "\":" + params[i].value;
    }
    return s + "}}";
}

constexpr std::array<const char*, kNumSources> kLayerKeys{"tok", "tick", "punch", "tail", "rumble", "noise"};
constexpr std::array<const char*, kNumRoutes> kRouteNames{"tok", "tick", "punch", "tail", "rumble", "noise", "bus"};

/// Every layer's `enabled` flag as the description says (default: all six on).
std::vector<KV> layersOnly(std::initializer_list<int> which) {
    std::vector<KV> v;
    for (std::size_t i = 0; i < kNumSources; ++i) v.push_back(on(std::string(kLayerKeys[i]) + ".enabled", false));
    for (int w : which) v[static_cast<std::size_t>(w)] = on(std::string(kLayerKeys[static_cast<std::size_t>(w)]) + ".enabled");
    return v;
}
std::vector<KV> allLayers() { return layersOnly({0, 1, 2, 3, 4, 5}); }

std::vector<KV> cat(std::vector<KV> a, const std::vector<KV>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

/// A shaper group on a route: tanh by default.
std::vector<KV> shaper(const char* g, const char* route, int position, double driveDb = 6.0, const char* type = "tanh") {
    const std::string k = g;
    return {on(k + ".enabled"), str(k + ".route", route), num(k + ".position", position), str(k + ".type", type),
            num(k + ".drive", driveDb)};
}
std::vector<KV> bell(int n, const char* route, int position, const char* type = "bell", double freq = 100.0,
                     double gainDb = 6.0) {
    char k[8];
    std::snprintf(k, sizeof k, "eq%02d", n);
    const std::string key = k;
    return {on(key + ".enabled"), str(key + ".route", route), num(key + ".position", position),
            str(key + ".type", type), num(key + ".freq", freq), num(key + ".gain", gainDb)};
}
std::vector<KV> effect(const char* key, const char* route, int position) {
    const std::string k = key;
    return {on(k + ".enabled"), str(k + ".route", route), num(k + ".position", position)};
}

struct Loaded {
    Preset preset;
    GraphDesc desc;
};
Loaded loadOk(const std::string& json) {
    Loaded l;
    const auto r = loadGraphJson(json, l.preset, l.desc);
    INFO("loadGraphJson: " << r.error);
    REQUIRE(r.ok);
    return l;
}

bool sameDesc(const GraphDesc& a, const GraphDesc& b) {
    if (a.issues != b.issues || a.count != b.count) return false;
    for (std::size_t r = 0; r < kNumRoutes; ++r)
        for (std::size_t i = 0; i < a.count[r]; ++i)
            if (!(a.blocks[r][i] == b.blocks[r][i])) return false;
    return true;
}

/// Invariants of every description (contract section 3): a block appears at most once in all
/// chains together, so no cycle exists; chains are within the cap; entries are in range.
void checkDescInvariants(const GraphDesc& d) {
    std::set<std::pair<int, int>> seen;
    for (std::size_t r = 0; r < kNumRoutes; ++r) {
        REQUIRE(d.count[r] <= kMaxChainBlocks);
        for (std::size_t i = 0; i < d.count[r]; ++i) {
            const auto& b = d.blocks[r][i];
            const int kind = static_cast<int>(b.kind);
            REQUIRE(kind >= 0);
            REQUIRE(kind <= static_cast<int>(BlockKind::Transient));
            if (b.kind == BlockKind::ShaperGroup) REQUIRE(b.index < pid::kNumShaperGroups);
            else if (b.kind == BlockKind::EqBell) REQUIRE(b.index < pid::kNumEqBells);
            else REQUIRE(b.index == 0);
            REQUIRE(seen.insert({kind, b.index}).second);
        }
    }
}

// ---------------------------------------------------------------- signals and measurements

/// Decaying 55 Hz sine with a click on the first samples: loud, smooth, deterministic.
std::vector<float> testSource(double sr, std::size_t n, float amp = 0.7f, double hz = 55.0) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * hz * t) * std::exp(-6.0 * t));
    }
    return x;
}

std::vector<float> unitImpulse(std::size_t n, std::size_t at, float amp) {
    std::vector<float> x(n, 0.0f);
    x[at] = amp;
    return x;
}

struct GraphRig {
    std::unique_ptr<LayerGraph> graph = std::make_unique<LayerGraph>();
    Loaded cfg;
    double sr = 48000.0;
    explicit GraphRig(const std::string& json, double rate, RenderQuality q, int note = 41) : sr(rate) {
        cfg = loadOk(json);
        graph->prepare(rate, 512, q);
        graph->configure(cfg.preset.values.quantised(), cfg.preset.curves, cfg.desc, note);
    }
};

/// Runs the graph over `sources` in host blocks cycling through `pattern`.
std::vector<float> runGraph(LayerGraph& g, const std::array<const float*, kNumSources>& sources, std::size_t n,
                            const std::vector<std::size_t>& pattern) {
    std::vector<float> out(n, 0.0f);
    std::size_t pos = 0, k = 0;
    while (pos < n) {
        const std::size_t b = std::min(pattern[k++ % pattern.size()], n - pos);
        std::array<const float*, kNumSources> s{};
        for (std::size_t i = 0; i < kNumSources; ++i) s[i] = sources[i] ? sources[i] + pos : nullptr;
        g.process(s, out.data() + pos, b);
        pos += b;
    }
    return out;
}

using Sources = std::array<std::vector<float>, kNumSources>;
std::array<const float*, kNumSources> pointers(const Sources& s, std::initializer_list<std::size_t> which) {
    std::array<const float*, kNumSources> p{};
    for (auto w : which) p[w] = s[w].data();
    return p;
}

float maxAbsDiff(const std::vector<float>& a, const std::vector<float>& b) {
    float m = 0.0f;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) m = std::max(m, std::abs(a[i] - b[i]));
    return m;
}

/// Group delay in samples of h, from the phase slope between 100 and 400 Hz (about 250 Hz), measured
/// from sample `ref`. The slope is only unambiguous while the delay it sees is below sr / 600
/// (the 300 Hz spacing wraps at one period): 73 samples at 44.1 kHz, so a bare slope cannot see a
/// delay of 64 + 98.4 samples (that wrap is the old estimator's bug, kept as `ref = 0` in the control).
double phaseSlopeDelay(const std::vector<float>& h, double sr, std::size_t ref) {
    auto dft = [&](double f) {
        std::complex<double> acc{};
        const double w = 2.0 * std::numbers::pi * f / sr;
        for (std::size_t i = 0; i < h.size(); ++i)
            acc += static_cast<double>(h[i]) * std::polar(1.0, -w * (static_cast<double>(i) - static_cast<double>(ref)));
        return std::pair{acc, w};
    };
    const auto [h1, w1] = dft(100.0);
    const auto [h2, w2] = dft(400.0);
    return static_cast<double>(ref) - std::arg(h2 / h1) / (w2 - w1);
}

/// Delay in samples of a response h to an impulse at `at`, for any delay up to the length of h.
/// Coarse: the integer position of the largest |sample| (the peak of a delayed impulse is within a
/// sample of its delay, even through half-band and Thiran filters). Fine: the phase slope of the
/// response measured from that sample, whose residual is then far inside the sr / 600 wrap limit.
/// Exact for pure and fractional delays (control below: 0.005 samples out to 4200 samples).
double measuredDelay(const std::vector<float>& h, double sr, std::size_t at) {
    std::size_t peak = 0;
    float best = 0.0f;
    for (std::size_t i = 0; i < h.size(); ++i)
        if (std::abs(h[i]) > best) {
            best = std::abs(h[i]);
            peak = i;
        }
    return phaseSlopeDelay(h, sr, peak) - static_cast<double>(at);
}

/// A unit impulse delayed by `delay` samples as a Blackman-windowed sinc of half-width 64: unity
/// gain at DC, delay exact to better than 1e-4 samples at 100 to 400 Hz. Needs delay >= 65 to be causal.
std::vector<float> sincDelayedImpulse(std::size_t n, double delay) {
    constexpr double hw = 64.0;
    std::vector<float> h(n, 0.0f);
    const auto lo = static_cast<std::ptrdiff_t>(std::floor(delay - hw)), hi = static_cast<std::ptrdiff_t>(std::ceil(delay + hw));
    std::vector<double> t;
    double sum = 0.0;
    for (auto i = lo; i <= hi; ++i) {
        const double x = static_cast<double>(i) - delay;
        double v = 0.0;
        if (std::abs(x) < hw) {
            const double s = x == 0.0 ? 1.0 : std::sin(std::numbers::pi * x) / (std::numbers::pi * x);
            v = s * (0.42 + 0.5 * std::cos(std::numbers::pi * x / hw) + 0.08 * std::cos(2.0 * std::numbers::pi * x / hw));
        }
        t.push_back(v);
        sum += v;
    }
    for (auto i = lo; i <= hi; ++i)
        if (i >= 0 && static_cast<std::size_t>(i) < n) h[static_cast<std::size_t>(i)] = static_cast<float>(t[static_cast<std::size_t>(i - lo)] / sum);
    return h;
}

/// A unit impulse delayed by `delay` >= 0.5 samples: whole samples plus a first-order Thiran allpass
/// whose own delay d lies in [0.5, 1.5), the construction the graph aligns with (contract section 5).
/// Its group delay equals `delay` at DC and within 1e-3 samples at 100 to 400 Hz.
std::vector<float> thiranDelayedImpulse(std::size_t n, double delay) {
    const double whole = std::max(0.0, std::floor(delay - 0.5)), d = delay - whole;
    const double a = (1.0 - d) / (1.0 + d);
    std::vector<float> h(n, 0.0f);
    double v = a;
    for (std::size_t k = 0; k < 200 && static_cast<std::size_t>(whole) + k < n; ++k) {
        h[static_cast<std::size_t>(whole) + k] = static_cast<float>(v);
        v = k == 0 ? 1.0 - a * a : -a * v;
    }
    return h;
}

// ---------------------------------------------------------------- voice helpers

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, double sr, RenderQuality q) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, q);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

std::vector<float> renderVoice(const ParamValues& v, double sr, RenderQuality q, std::size_t n, std::size_t block = 64,
                               int note = 41) {
    auto voice = makeVoice(v, sr, q);
    voice->noteOn(note, 100);
    std::vector<float> out(n, 0.0f);
    for (std::size_t i = 0; i < n; i += block) voice->process(out.data() + i, std::min(block, n - i));
    return out;
}

ParamValues valuesOf(const std::string& json) {
    Preset p;
    const auto r = loadPreset(json, p);
    INFO("loadPreset: " << r.error);
    REQUIRE(r.ok);
    return p.values;
}

std::string fnv1a(const std::vector<float>& v) {
    std::uint64_t h = 1469598103934665603ull;
    for (const float f : v) {
        const auto b = std::bit_cast<std::uint32_t>(f);
        for (int i = 0; i < 4; ++i) {
            h ^= (b >> (8 * i)) & 0xFFu;
            h *= 1099511628211ull;
        }
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

constexpr std::array<double, 4> kRates{44100.0, 48000.0, 96000.0, 192000.0};
constexpr std::array<RenderQuality, 2> kQualities{RenderQuality::Live, RenderQuality::Reference};
const char* qname(RenderQuality q) { return q == RenderQuality::Live ? "live" : "reference"; }

/// One chain per route: a shaper, a flat-ish bell and a colour block, on the route `r`.
std::vector<KV> mixedChain(const char* route) {
    return cat(cat(shaper("shpA", route, 1, 12.0), bell(1, route, 0, "bell", 100.0, 6.0)), effect("disperser", route, 2));
}

} // namespace

// =============================================================== 1. the description

TEST_CASE("the default snapshot describes six empty layer chains and an empty bus chain", "[p1-eng-003][fast][description]") {
    const ParamValues v;
    const CurveSet c;
    const GraphDesc d = describeGraph(v, c);
    for (std::size_t r = 0; r < kNumRoutes; ++r) CHECK(d.count[r] == 0);
    CHECK(d.issues == kIssueNone);
    // The control behind it: the same function sees a block as soon as one is enabled, so a
    // description that is always empty cannot satisfy this suite.
    ParamValues w;
    w.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
    CHECK(describeGraph(w, c).size(Route::Tail) == 1); // shpA's default route is the tail
}

TEST_CASE("blocks land in their route's chain sorted by position, then stable ID", "[p1-eng-003][fast][description]") {
    // Tail chain: reverb A at 0 (default), then position 3 holds shaper A, bell 6 and the flanger in
    // stable-ID order (shaper groups, bells, effects), then the ring modulator at 5. The bell on the
    // punch route and the disperser on the bus must not appear in it.
    auto v = cat(cat(shaper("shpA", "tail", 3), bell(6, "tail", 3)), cat(effect("flanger", "tail", 3), effect("ring", "tail", 5)));
    v = cat(v, effect("revA", "tail", 0));
    v = cat(v, bell(2, "punch", 0));
    v = cat(v, effect("disperser", "bus", 1));
    const auto l = loadOk(presetJson(v));
    const GraphDesc& d = l.desc;
    REQUIRE(d.size(Route::Tail) == 5);
    const std::array<std::pair<BlockKind, int>, 5> want{{{BlockKind::ReverbA, 0}, {BlockKind::ShaperGroup, 0},
                                                          {BlockKind::EqBell, 5}, {BlockKind::Flanger, 0}, {BlockKind::RingMod, 0}}};
    for (std::size_t i = 0; i < 5; ++i) {
        INFO("chain slot " << i);
        CHECK(d.at(Route::Tail, i).kind == want[i].first);
        CHECK(d.at(Route::Tail, i).index == want[i].second);
    }
    REQUIRE(d.size(Route::Punch) == 1);
    CHECK(d.at(Route::Punch, 0).kind == BlockKind::EqBell);
    CHECK(d.at(Route::Punch, 0).index == 1);
    REQUIRE(d.size(Route::Bus) == 1);
    CHECK(d.at(Route::Bus, 0).kind == BlockKind::Disperser);
    CHECK(d.size(Route::Tok) + d.size(Route::Tick) + d.size(Route::Rumble) + d.size(Route::Noise) == 0);
    CHECK(d.issues == kIssueNone);
    // Same position everywhere: the sort is stable on the stable ID, so a reversed declaration order
    // gives the same chain (the JSON key order is not the chain order).
    auto rev = v;
    std::reverse(rev.begin(), rev.end());
    CHECK(sameDesc(loadOk(presetJson(rev)).desc, d));
}

TEST_CASE("a block is in exactly one chain, so no cycle can be built", "[p1-eng-003][fast][description]") {
    // All 35 routable blocks enabled and spread over the seven routes, five on each.
    std::vector<KV> v;
    int n = 0;
    for (int g = 0; g < 4; ++g) {
        const std::string k = std::string("shp") + "ABCD"[g];
        v = cat(v, shaper(k.c_str(), kRouteNames[static_cast<std::size_t>(n++ % 7)], g));
    }
    for (int b = 1; b <= 20; ++b) v = cat(v, bell(b, kRouteNames[static_cast<std::size_t>(n++ % 7)], b % 8));
    for (const char* fx : {"flanger", "ring", "disperser", "phaser", "resonator", "vocoder", "formant", "revA", "revB", "mb", "transient"})
    {
        const int position = n % 8;
        v = cat(v, effect(fx, kRouteNames[static_cast<std::size_t>(n++ % 7)], position));
    }
    const auto l = loadOk(presetJson(v));
    checkDescInvariants(l.desc);
    std::size_t total = 0;
    for (std::size_t r = 0; r < kNumRoutes; ++r) total += l.desc.count[r];
    CHECK(total == 35);
    CHECK((l.desc.issues & kIssueChainTooLong) == 0);
}

TEST_CASE("fixed bus stages and disabled blocks are not in any chain", "[p1-eng-003][fast][description]") {
    // Widener, mono-below, bus clip and the output stage have no route; a disabled block with a
    // route is off. Only the enabled flanger is in a chain.
    auto v = cat(effect("flanger", "punch", 0), {on("widener.enabled"), on("monoBelow.enabled"), on("busClip.enabled"), on("out.normalise")});
    v = cat(v, {on("phaser.enabled", false), str("phaser.route", "punch"), on("eq03.enabled", false), on("shpB.enabled", false)});
    const auto l = loadOk(presetJson(v));
    CHECK(l.desc.size(Route::Punch) == 1);
    std::size_t total = 0;
    for (std::size_t r = 0; r < kNumRoutes; ++r) total += l.desc.count[r];
    CHECK(total == 1);
    CHECK(l.desc.at(Route::Punch, 0).kind == BlockKind::Flanger);
}

TEST_CASE("a chain is capped at kMaxChainBlocks and the cut is flagged", "[p1-eng-003][fast][description]") {
    // 4 shaper groups + 12 bells = 16 blocks: exactly the cap, no flag.
    std::vector<KV> v;
    for (int g = 0; g < 4; ++g) v = cat(v, shaper((std::string("shp") + "ABCD"[g]).c_str(), "bus", g, 0.0, "tanh"));
    for (int b = 1; b <= 12; ++b) v = cat(v, bell(b, "bus", 4, "bell", 200.0 * b, 0.0));
    {
        const auto l = loadOk(presetJson(v));
        CHECK(l.desc.size(Route::Bus) == kMaxChainBlocks);
        CHECK((l.desc.issues & kIssueChainTooLong) == 0);
    }
    // One more block, which sorts last: the 17th is dropped and the flag is set.
    v = cat(v, effect("revB", "bus", 7));
    const auto l = loadOk(presetJson(v));
    CHECK(l.desc.size(Route::Bus) == kMaxChainBlocks);
    CHECK((l.desc.issues & kIssueChainTooLong) != 0);
    for (std::size_t i = 0; i < l.desc.size(Route::Bus); ++i) CHECK(l.desc.at(Route::Bus, i).kind != BlockKind::ReverbB);
    checkDescInvariants(l.desc);
    // All 35 on one route: still the first 16 in chain order, never more.
    std::vector<KV> all;
    for (int g = 0; g < 4; ++g) all = cat(all, shaper((std::string("shp") + "ABCD"[g]).c_str(), "tail", 0, 0.0));
    for (int b = 1; b <= 20; ++b) all = cat(all, bell(b, "tail", 0));
    for (const char* fx : {"flanger", "ring", "disperser", "phaser", "resonator", "vocoder", "formant", "revA", "revB", "mb", "transient"})
        all = cat(all, effect(fx, "tail", 0));
    const auto big = loadOk(presetJson(all));
    CHECK(big.desc.size(Route::Tail) == kMaxChainBlocks);
    CHECK((big.desc.issues & kIssueChainTooLong) != 0);
    for (std::size_t i = 0; i < 4; ++i) CHECK(big.desc.at(Route::Tail, i).kind == BlockKind::ShaperGroup);
    checkDescInvariants(big.desc);
}

TEST_CASE("reserved blocks stay in the chain as flagged pass-through", "[p1-eng-003][fast][description]") {
    // Vocoder, formant shifter, multiband and transient shaper have no DSP yet (contract section 2).
    for (const char* fx : {"vocoder", "formant", "mb", "transient"}) {
        INFO(fx);
        const auto l = loadOk(presetJson(effect(fx, "punch", 0)));
        REQUIRE(l.desc.size(Route::Punch) == 1);
        CHECK_FALSE(l.desc.at(Route::Punch, 0).active);
        CHECK((l.desc.issues & kIssueReservedBlock) != 0);
        CHECK(l.desc.activeCount(Route::Punch) == 0);
    }
    // The blocks with DSP are active and raise no flag (control).
    const auto l = loadOk(presetJson(cat(effect("flanger", "punch", 0), effect("revA", "punch", 1))));
    CHECK(l.desc.activeCount(Route::Punch) == 2);
    CHECK(l.desc.issues == kIssueNone);
}

TEST_CASE("a run of shaper groups the layout rule rejects loses its last groups", "[p1-eng-003][fast][description]") {
    // Four hard clippers at +48 dB in one run: three or more outside the linear range are always
    // rejected (D-190), so the run keeps at most two and the last ones are inactive.
    std::vector<KV> v;
    for (int g = 0; g < 4; ++g) v = cat(v, shaper((std::string("shp") + "ABCD"[g]).c_str(), "tail", g, 48.0, "hard"));
    const auto l = loadOk(presetJson(v));
    REQUIRE(l.desc.size(Route::Tail) == 4);
    CHECK((l.desc.issues & kIssueLayoutRejected) != 0);
    CHECK(l.desc.activeCount(Route::Tail) <= 2);
    CHECK(l.desc.activeCount(Route::Tail) >= 1);
    CHECK(l.desc.at(Route::Tail, 0).active);
    CHECK_FALSE(l.desc.at(Route::Tail, 3).active);
    // The deactivated groups are the tail of the run: once inactive, never active again.
    bool seenInactive = false;
    for (std::size_t i = 0; i < 4; ++i) {
        if (!l.desc.at(Route::Tail, i).active) seenInactive = true;
        else CHECK_FALSE(seenInactive);
    }
    // Control: one group at +48 dB is fine.
    const auto one = loadOk(presetJson(shaper("shpA", "tail", 0, 48.0, "hard")));
    CHECK(one.desc.issues == kIssueNone);
    CHECK(one.desc.activeCount(Route::Tail) == 1);
}

// =============================================================== 2. the JSON loader

TEST_CASE("loadGraphJson takes the preset format and tolerates unknown and out-of-range fields", "[p1-eng-003][fast][json]") {
    auto text = presetJson(cat(shaper("shpA", "tail", 0), {num("shpA.drive", 1e9), num("shpA.position", -5), num("tail.level", 1e300)}));
    // Unknown block keys, an unknown route name, a route index far out of range.
    text.insert(text.size() - 2, R"(,"shpE.enabled":true,"revC.route":"bus","reverbC.decay":3,"eq21.enabled":true,"flanger.route":"attic")");
    const auto l = loadOk(text);
    CHECK(l.preset.values.get(pid::shaper(0, pid::ShaperSlot::Drive)) == 48.0f);
    CHECK(l.preset.values.get(pid::shaper(0, pid::ShaperSlot::Position)) == 0.0f);
    checkDescInvariants(l.desc);
    CHECK(l.desc.size(Route::Tail) >= 1);
    // Route given as an index: 3 is the tail, 99 and 1e300 saturate into 0..6, -1 too.
    for (const char* idx : {"3", "99", "-1", "1e300", "-1e300", "2.6"}) {
        INFO("route index " << idx);
        const auto j = loadOk(std::string(R"({"format":"kicksmachine.preset","schema_version":2,"params":{"shpA.enabled":true,"shpA.route":)") + idx + "}}");
        checkDescInvariants(j.desc);
        std::size_t total = 0;
        for (std::size_t r = 0; r < kNumRoutes; ++r) total += j.desc.count[r];
        CHECK(total == 1);
    }
}

TEST_CASE("loadGraphJson rejects malformed and foreign input and leaves its targets untouched", "[p1-eng-003][fast][json]") {
    // A valid description loads (so a loader that always fails cannot pass this case) ...
    Preset p;
    GraphDesc d;
    const std::string good = presetJson(shaper("shpA", "tail", 0));
    REQUIRE(loadGraphJson(good, p, d).ok);
    const Preset keepP = p;
    const GraphDesc keepD = d;
    // ... and none of these changes it.
    std::vector<std::string> bad{"", "{", "null", "[]", "42", "\"x\"", R"({"format":"other","params":{}})", R"({"params":{}})",
                                 std::string(200, '['), good.substr(0, good.size() / 2),
                                 R"({"format":"kicksmachine.preset","schema_version":2,"params":{"shpA.route":1e999,"shpA.drive":-1e999}})",
                                 R"({"format":"kicksmachine.preset","schema_version":2,"metadata":{"name":"C:\\Users\\someone\\kick.wav"},"params":{}})",
                                 std::string(1100000, ' ') + good};
    for (std::size_t cut = 1; cut < good.size(); cut += 37) bad.push_back(good.substr(0, cut)); // truncations
    for (const auto& text : bad) {
        const auto r = loadGraphJson(text, p, d);
        if (!r.ok) {
            CHECK(p.values == keepP.values);
            CHECK(sameDesc(d, keepD));
        } else {
            checkDescInvariants(d); // a truncation that is still valid JSON may load; it must be sane
            p = keepP;
            d = keepD;
        }
    }
}

// =============================================================== 3. the graph with injected sources

TEST_CASE("every layer, built from a JSON description, renders finite sound at 44.1 to 192 kHz", "[p1-eng-003][fast][graph]") {
    const std::vector<std::size_t> patternA{1, 7, 32, 33, 64, 509}, patternB{480};
    for (std::size_t layer = 0; layer < kNumSources; ++layer) {
        const std::string json = presetJson(cat(allLayers(), mixedChain(kRouteNames[layer])));
        for (double sr : kRates)
            for (RenderQuality q : kQualities) {
                INFO("layer " << kLayerKeys[layer] << " rate " << sr << " " << qname(q));
                GraphRig rig(json, sr, q);
                REQUIRE(rig.cfg.desc.size(static_cast<Route>(layer)) == 3);
                const std::size_t n = static_cast<std::size_t>(sr * 0.2);
                Sources src;
                src[layer] = testSource(sr, n);
                const auto p = pointers(src, {layer});
                const auto a = runGraph(*rig.graph, p, n, patternA);
                CHECK(km::test::allFinite(a));
                const float peak = km::test::peakAbs(a);
                CHECK(peak > 1e-3f);
                CHECK(peak < 64.0f);
                // The chain is audible: the sum of the lone source would have been the source itself.
                CHECK(maxAbsDiff(a, src[layer]) > 1e-2f);
                // Host block size does not change a bit.
                rig.graph->reset();
                rig.graph->configure(rig.cfg.preset.values.quantised(), rig.cfg.preset.curves, rig.cfg.desc, 41);
                const auto b = runGraph(*rig.graph, p, n, patternB);
                CHECK(a == b);
            }
    }
}

TEST_CASE("the bus sums the layers in fixed order and applies its own gain-only chain", "[p1-eng-003][fast][graph][bus]") {
    // Bus chain = shaper group C with mix 0: a gain stage (output = outGain x input, no latency,
    // contract section 3). Layer chains differ in latency in the second variant.
    const std::vector<std::vector<KV>> layerChains{{}, cat(shaper("shpA", "tail", 0, 6.0), bell(1, "tok", 0, "highCut", 4000.0, 0.0))};
    for (std::size_t variant = 0; variant < layerChains.size(); ++variant)
        for (double sr : {44100.0, 48000.0, 192000.0})
            for (RenderQuality q : kQualities)
                for (double gainDb : {0.0, -4.5, 6.0, -24.0, 12.0}) {
                    INFO("variant " << variant << " rate " << sr << " " << qname(q) << " bus gain " << gainDb << " dB");
                    const auto layers = layersOnly({0, 2, 3, 5});
                    const std::string withBus = presetJson(cat(cat(layers, layerChains[variant]),
                                                               {on("shpC.enabled"), str("shpC.route", "bus"), num("shpC.mix", 0.0), num("shpC.outGain", gainDb)}));
                    const std::string noBus = presetJson(cat(layers, layerChains[variant]));
                    const std::size_t n = 4096;
                    Sources src;
                    src[0] = testSource(sr, n, 0.5f, 200.0);
                    src[2] = testSource(sr, n, 0.6f, 55.0);
                    src[3] = testSource(sr, n, 0.4f, 47.0);
                    src[5] = testSource(sr, n, 0.2f, 3100.0);
                    const std::vector<std::size_t> pat{128};
                    // Each layer alone through the graph without a bus chain: the reference outputs.
                    std::array<std::vector<float>, 4> alone;
                    const std::array<std::size_t, 4> which{0, 2, 3, 5};
                    for (std::size_t i = 0; i < 4; ++i) {
                        GraphRig lone(noBus, sr, q);
                        alone[i] = runGraph(*lone.graph, pointers(src, {which[i]}), n, pat);
                    }
                    GraphRig full(withBus, sr, q);
                    REQUIRE(full.graph->chainLatency(Route::Bus) == 0.0);
                    const auto out = runGraph(*full.graph, pointers(src, {0, 2, 3, 5}), n, pat);
                    const double g = static_cast<float>(std::pow(10.0, gainDb / 20.0));
                    float peakSum = 0.0f;
                    float worst = 0.0f;
                    bool exactAtUnity = true;
                    for (std::size_t i = 0; i < n; ++i) {
                        const float sum = ((alone[0][i] + alone[1][i]) + alone[2][i]) + alone[3][i];
                        peakSum = std::max(peakSum, std::abs(sum));
                        worst = std::max(worst, std::abs(out[i] - static_cast<float>(g) * sum));
                        exactAtUnity = exactAtUnity && (gainDb != 0.0 || out[i] == sum);
                    }
                    REQUIRE(peakSum > 0.05f);
                    // Within 4 float epsilons of the peak: one rounding of the gain, one of the product.
                    CHECK(worst <= 4.0f * FLT_EPSILON * static_cast<float>(g) * peakSum);
                    // With 0 dB the output is the sum bit for bit, which also pins the order of the sum.
                    CHECK(exactAtUnity);
                    // The check can fail: a gain that is wrong by 0.01 dB is far outside the bound.
                    const float wrong = static_cast<float>(std::pow(10.0, (gainDb + 0.01) / 20.0));
                    float worstWrong = 0.0f;
                    for (std::size_t i = 0; i < n; ++i) {
                        const float sum = ((alone[0][i] + alone[1][i]) + alone[2][i]) + alone[3][i];
                        worstWrong = std::max(worstWrong, std::abs(out[i] - wrong * sum));
                    }
                    CHECK(worstWrong > 4.0f * FLT_EPSILON * static_cast<float>(g) * peakSum);
                }
}

TEST_CASE("the bus chain sees the sum of the layers, not each layer", "[p1-eng-003][fast][graph][bus]") {
    // A hard clipper on the bus: clip(a + b) differs from clip(a) + clip(b) whenever the sum clips.
    const std::string json = presetJson(cat(layersOnly({2, 3}), shaper("shpC", "bus", 0, 12.0, "hard")));
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const double sr = 48000.0;
        const std::size_t n = 4096;
        Sources src;
        src[2] = testSource(sr, n, 0.4f, 60.0);
        src[3] = testSource(sr, n, 0.4f, 90.0);
        GraphRig full(json, sr, q);
        const auto out = runGraph(*full.graph, pointers(src, {2, 3}), n, {256});
        // Reference: the sum computed by the test, through the same bus chain alone.
        std::vector<float> sum(n);
        for (std::size_t i = 0; i < n; ++i) sum[i] = src[2][i] + src[3][i];
        GraphRig bus(json, sr, q);
        std::vector<float> ref(n);
        for (std::size_t i = 0; i < n; i += 256) bus.graph->processChain(Route::Bus, sum.data() + i, ref.data() + i, 256);
        // Layers have no chain, so the graph's latency is the bus chain's: ref is out by that many samples.
        const double lat = full.graph->latency();
        REQUIRE(lat == full.graph->chainLatency(Route::Bus));
        REQUIRE(lat > 0.5); // the clipper has an oversampler
        // Per-layer clipping instead would give this signal; it must be clearly different.
        std::vector<float> perLayer(n, 0.0f);
        for (std::size_t l : {2u, 3u}) {
            GraphRig one(presetJson(cat(layersOnly({2}), shaper("shpC", "bus", 0, 12.0, "hard"))), sr, q);
            std::vector<float> y(n), x = src[l];
            for (std::size_t i = 0; i < n; i += 256) one.graph->processChain(Route::Bus, x.data() + i, y.data() + i, 256);
            for (std::size_t i = 0; i < n; ++i) perLayer[i] += y[i];
        }
        CHECK(out == ref);
        CHECK(maxAbsDiff(out, perLayer) > 0.05f);
    }
}

TEST_CASE("the delay estimator reads known whole and fractional delays out to beyond the longest chain", "[p1-eng-003][fast][graph][latency][control]") {
    // Control for the alignment case below. Delays from 0 to 4200 samples (the graph aligns at most
    // kMaxAlign - 1 = 4095 whole samples, plus a fraction and the chain latency itself), the
    // response length covering the delay, at the three rates of the alignment case.
    double worst = 0.0;
    int wrapped = 0, total = 0;
    for (double sr : {44100.0, 48000.0, 192000.0})
        for (double whole : {0.0, 1.0, 7.0, 64.0, 98.0, 147.0, 160.0, 162.0, 330.0, 1000.0, 2048.0, 4095.0, 4200.0})
            for (double frac : {0.0, 0.05, 0.25, 0.4, 0.5, 0.6, 0.75, 0.95}) {
                const double delay = whole + frac;
                std::vector<std::vector<float>> responses;
                const std::size_t n = static_cast<std::size_t>(whole) + 256;
                if (frac == 0.0) responses.push_back(unitImpulse(n, static_cast<std::size_t>(whole), 1.0f));
                if (delay >= 0.5 && frac != 0.0) responses.push_back(thiranDelayedImpulse(n, delay));
                if (delay >= 65.0) responses.push_back(sincDelayedImpulse(n, delay));
                for (const auto& h : responses) {
                    const double d = measuredDelay(h, sr, 0);
                    const double err = std::abs(d - delay);
                    INFO("rate " << sr << " delay " << delay << " measured " << d);
                    CHECK(err < 0.005);
                    worst = std::max(worst, err);
                    // The impulse can sit anywhere: `at` is subtracted exactly.
                    CHECK(std::abs(measuredDelay(h, sr, 64) - (delay - 64.0)) < 0.005);
                    // The bare two-frequency slope (the old estimator) must wrap beyond sr / 600, else
                    // this control would not be testing what it was added for.
                    ++total;
                    if (std::abs(phaseSlopeDelay(h, sr, 0) - delay) > 1.0) {
                        ++wrapped;
                        CHECK(delay > sr / 600.0 - 1.0);
                    }
                }
            }
    INFO("worst error " << worst << " samples, bare slope wrapped in " << wrapped << " of " << total);
    CHECK(wrapped > 50);
    CHECK(worst < 0.005);
}

TEST_CASE("layers whose chains have different latencies stay sample-aligned at the bus", "[p1-eng-003][fast][graph][latency]") {
    // Tok: nothing. Tick: a flat bell (no latency). Punch: tanh shaper. Tail: tanh with three
    // reprocess passes (more delay). Rumble: hard clipper. Noise: nothing. Bus: a shaper too.
    const std::string json = presetJson(cat(cat(cat(allLayers(), bell(1, "tick", 0, "bell", 1000.0, 0.0)),
                                                 cat(shaper("shpA", "punch", 0, 0.0), cat(shaper("shpB", "tail", 0, 0.0), {num("shpB.passes", 3)}))),
                                            cat(shaper("shpC", "rumble", 0, 0.0, "hard"), shaper("shpD", "bus", 0, 0.0))));
    for (double sr : {44100.0, 48000.0, 192000.0})
        for (RenderQuality q : kQualities) {
            INFO("rate " << sr << " " << qname(q));
            GraphRig rig(json, sr, q);
            LayerGraph& g = *rig.graph;
            // Precondition: the chains really differ, by more than half a sample.
            double lo = 1e9, hi = -1e9;
            for (std::size_t l = 0; l < kNumSources; ++l) {
                lo = std::min(lo, g.chainLatency(static_cast<Route>(l)));
                hi = std::max(hi, g.chainLatency(static_cast<Route>(l)));
            }
            REQUIRE(hi - lo > 0.5);
            REQUIRE(g.latency() >= hi + g.chainLatency(Route::Bus) - 1e-9);
            REQUIRE(g.latency() <= hi + g.chainLatency(Route::Bus) + 1e-9);
            const std::size_t n = 16384, at = 64;
            double minRaw = 1e9, maxRaw = -1e9;
            for (std::size_t l = 0; l < kNumSources; ++l) {
                INFO("layer " << kLayerKeys[l]);
                Sources src;
                src[l] = unitImpulse(n, at, 1e-3f);
                GraphRig fresh(json, sr, q);
                const auto out = runGraph(*fresh.graph, pointers(src, {l}), n, {256});
                const double d = measuredDelay(out, sr, at);
                CHECK(std::abs(d - fresh.graph->latency()) < 0.05);
                // The control: the same layer's chain alone, without the alignment, is early.
                GraphRig raw(json, sr, q);
                std::vector<float> chainOnly(n), x = src[l];
                for (std::size_t i = 0; i < n; i += 256) raw.graph->processChain(static_cast<Route>(l), x.data() + i, chainOnly.data() + i, 256);
                const double dRaw = measuredDelay(chainOnly, sr, at);
                minRaw = std::min(minRaw, dRaw);
                maxRaw = std::max(maxRaw, dRaw);
                CHECK(std::abs(dRaw - raw.graph->chainLatency(static_cast<Route>(l))) < 0.05); // chainLatency tells the truth
            }
            CHECK(maxRaw - minRaw > 0.5); // the measurement can see a misalignment
        }
}

TEST_CASE("handing over a new graph mid-note allocates nothing on the audio thread", "[p1-eng-003][fast][graph][realtime]") {
    const std::string heavy = [] {
        std::vector<KV> v = allLayers();
        for (int g = 0; g < 4; ++g) v = cat(v, shaper((std::string("shp") + "ABCD"[g]).c_str(), g % 2 ? "bus" : "tail", g, 3.0));
        for (int b = 1; b <= 6; ++b) v = cat(v, bell(b, "punch", b));
        for (const char* fx : {"flanger", "ring", "disperser", "phaser", "revA", "revB"}) v = cat(v, effect(fx, "tail", 4));
        return presetJson(v);
    }();
    const std::string light = presetJson(cat(allLayers(), shaper("shpA", "tok", 0)));
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const double sr = 48000.0;
        GraphRig rig(light, sr, q);
        const auto heavyCfg = loadOk(heavy);
        const auto lightCfg = loadOk(light);
        const auto vHeavy = heavyCfg.preset.values.quantised();
        const auto vLight = lightCfg.preset.values.quantised();
        Sources src;
        for (auto l : {0u, 2u, 3u}) src[l] = testSource(sr, 8192, 0.5f, 55.0 + l * 20.0);
        const auto p = pointers(src, {0, 2, 3});
        std::vector<float> out(8192), before(8192), after(8192);
        before = runGraph(*rig.graph, p, 8192, {64}); // the note sounds on the light graph
        rig.graph->reset();
        rig.graph->configure(vLight, lightCfg.preset.curves, lightCfg.desc, 41);
        runGraph(*rig.graph, p, 2048, {64}); // mid-note: 2048 samples in
        if (km::test::allocCounterActive()) {
            const long a0 = km::test::audioThreadAllocations();
            {
                km::test::AudioThreadScope scope;
                for (int i = 0; i < 20; ++i) {
                    rig.graph->configure(i % 2 ? vHeavy : vLight, i % 2 ? heavyCfg.preset.curves : lightCfg.preset.curves,
                                         i % 2 ? heavyCfg.desc : lightCfg.desc, 36 + i);
                    for (std::size_t off = 0; off < 256; off += 64) {
                        std::array<const float*, kNumSources> s{};
                        for (std::size_t l : {0u, 2u, 3u}) s[l] = src[l].data() + off;
                        rig.graph->process(s, out.data() + off, 64);
                    }
                }
            }
            CHECK(km::test::audioThreadAllocations() == a0);
        }
        // The hand-over takes effect: the heavy description sounds different from the light one.
        rig.graph->configure(vHeavy, heavyCfg.preset.curves, heavyCfg.desc, 41);
        rig.graph->reset();
        after = runGraph(*rig.graph, p, 8192, {64});
        CHECK(km::test::allFinite(after));
        CHECK(maxAbsDiff(before, after) > 1e-2f);
        // The counter itself works (control): an array allocated inside the scope is counted.
        if (km::test::allocCounterActive()) {
            const long a0 = km::test::audioThreadAllocations();
            {
                km::test::AudioThreadScope scope;
                // The pointer escapes through a volatile store so that the compiler cannot elide the pair.
                static float* volatile escape;
                escape = new float[1000];
                escape[0] = 1.0f;
                delete[] escape;
            }
            CHECK(km::test::audioThreadAllocations() > a0);
        }
    }
}

// =============================================================== 4. the voice

TEST_CASE("each layer built from a JSON description renders finite output through the voice", "[p1-eng-003][fast][voice]") {
    for (std::size_t layer = 0; layer < kNumSources; ++layer) {
        const auto base = layersOnly({static_cast<int>(layer)});
        const auto chain = cat(mixedChain(kRouteNames[layer]), effect("revA", "bus", 0));
        const ParamValues withChain = valuesOf(presetJson(cat(base, chain)));
        const ParamValues without = valuesOf(presetJson(base));
        for (double sr : kRates)
            for (RenderQuality q : kQualities) {
                INFO("layer " << kLayerKeys[layer] << " rate " << sr << " " << qname(q));
                const std::size_t n = static_cast<std::size_t>(sr * 0.25);
                const auto a = renderVoice(withChain, sr, q, n, 64);
                CHECK(km::test::allFinite(a));
                const float peak = km::test::peakAbs(a);
                CHECK(peak > 1e-3f);
                CHECK(peak < kSafetyCeiling);
                const auto plain = renderVoice(without, sr, q, n, 64);
                CHECK(maxAbsDiff(a, plain) > 1e-2f); // the chain is in the sound
                const auto b = renderVoice(withChain, sr, q, n, 509);
                CHECK(a == b); // any host block size
            }
    }
}

TEST_CASE("the chains keep the onset on output sample 0 in every quality", "[p1-eng-003][fast][voice][latency]") {
    // The tok click alone, with and without a shaper and a flat bell on its chain (latency 3 to 50
    // samples): the first sample above 5 percent of the peak must not move by more than one sample.
    const auto base = cat(layersOnly({0}), {num("tok.ampAttack", 0.0), num("tok.level", 0.0)});
    const ParamValues plain = valuesOf(presetJson(base));
    const ParamValues chained = valuesOf(presetJson(cat(base, cat(shaper("shpA", "tok", 0, 0.0), bell(1, "tok", 1, "bell", 1000.0, 0.0)))));
    for (double sr : {44100.0, 48000.0, 192000.0})
        for (RenderQuality q : kQualities) {
            INFO("rate " << sr << " " << qname(q));
            const auto a = renderVoice(plain, sr, q, 4096);
            const auto b = renderVoice(chained, sr, q, 4096);
            auto onset = [](const std::vector<float>& x) {
                const float t = 0.05f * km::test::peakAbs(x);
                for (std::size_t i = 0; i < x.size(); ++i)
                    if (std::abs(x[i]) > t) return static_cast<long>(i);
                return -1L;
            };
            REQUIRE(onset(a) >= 0);
            REQUIRE(maxAbsDiff(a, b) > 1e-4f); // the chain is audible, so the comparison means something
            CHECK(std::abs(onset(a) - onset(b)) <= 1);
            CHECK(onset(b) <= 2);
        }
}

TEST_CASE("blocks that are present but disabled change no bit of the sound", "[p1-eng-003][fast][voice][equivalence]") {
    // Every block routed and positioned, none enabled: the graph has six empty chains, so this is
    // the default voice. Compared bit for bit at two rates and both qualities, defaults and a
    // busy layer setup.
    std::vector<KV> routed;
    for (int g = 0; g < 4; ++g) routed = cat(routed, {on((std::string("shp") + "ABCD"[g]) + ".enabled", false), str((std::string("shp") + "ABCD"[g]) + ".route", "punch"), num((std::string("shp") + "ABCD"[g]) + ".position", 6)});
    for (int b = 1; b <= 20; ++b) {
        char k[8];
        std::snprintf(k, sizeof k, "eq%02d", b);
        routed = cat(routed, {on(std::string(k) + ".enabled", false), str(std::string(k) + ".route", "tok"), num(std::string(k) + ".position", 3)});
    }
    for (const char* fx : {"flanger", "ring", "disperser", "phaser", "resonator", "revA", "revB"})
        routed = cat(routed, {on(std::string(fx) + ".enabled", false), str(std::string(fx) + ".route", "bus"), num(std::string(fx) + ".position", 2)});
    for (const auto& layers : {std::vector<KV>{}, allLayers()})
        for (double sr : {44100.0, 48000.0})
            for (RenderQuality q : kQualities) {
                INFO("rate " << sr << " " << qname(q));
                const auto plain = renderVoice(valuesOf(presetJson(layers)), sr, q, 24000);
                const auto routedOff = renderVoice(valuesOf(presetJson(cat(layers, routed))), sr, q, 24000);
                CHECK(km::test::peakAbs(plain) > 0.1f);
                CHECK(plain == routedOff);
            }
}

// The frozen sound of today's default voice (BRIEF 6.4 "wiring the graph changes no existing
// sound"). tests/golden/layer_graph_default_voice.json holds, per case, an FNV-1a hash of 24000
// output samples and every 64th of them. On the platform that produced the file the hash must match
// bit for bit; elsewhere (libm tanh and sin differ between C libraries, D-152) the decimated samples
// must agree within kLibmTolerance, which is four orders above the libm difference and four below
// any wiring change. Regenerate with KM_REGEN_LAYER_GRAPH_GOLDEN=<path> from the code of main at
// 4202f3b (the voice without a graph); the evaluator owns later changes (D-009).
namespace {
struct GoldenCase {
    double sr;
    RenderQuality q;
    int note;
};
constexpr std::array<GoldenCase, 6> kGoldenCases{{{48000.0, RenderQuality::Live, 41},
                                                   {44100.0, RenderQuality::Live, 36},
                                                   {96000.0, RenderQuality::Live, 41},
                                                   {48000.0, RenderQuality::Reference, 41},
                                                   {192000.0, RenderQuality::Live, 41},
                                                   {192000.0, RenderQuality::Reference, 36}}};
constexpr float kLibmTolerance = 2e-4f;
constexpr std::size_t kGoldenSamples = 24000, kGoldenStride = 64;

std::vector<float> goldenRender(const GoldenCase& c) { return renderVoice(ParamValues{}, c.sr, c.q, kGoldenSamples, 64, c.note); }
std::string goldenPath() { return std::string(KM_GOLDEN_DIR) + "/layer_graph_default_voice.json"; }
} // namespace

TEST_CASE("regenerate the default-voice golden file (only with KM_REGEN_LAYER_GRAPH_GOLDEN set)", "[p1-eng-003][fast][regen]") {
    const char* path = std::getenv("KM_REGEN_LAYER_GRAPH_GOLDEN");
    if (!path) return; // nothing to do in a normal run
    json::Value root = json::Value::object();
    root.set("description", "Default KickVoice output before the layer graph (P1-ENG-003). FNV-1a 64 of 24000 samples and every 64th sample.");
    json::Value cases = json::Value::array();
    for (const auto& c : kGoldenCases) {
        const auto x = goldenRender(c);
        json::Value e = json::Value::object();
        e.set("rate", c.sr);
        e.set("quality", qname(c.q));
        e.set("note", c.note);
        e.set("hash", fnv1a(x));
        json::Value s = json::Value::array();
        for (std::size_t i = 0; i < x.size(); i += kGoldenStride) s.push(json::Value::fromFloat(x[i]));
        e.set("samples", std::move(s));
        cases.push(std::move(e));
    }
    root.set("cases", std::move(cases));
    std::ofstream(path, std::ios::binary) << json::write(root) << "\n";
}

TEST_CASE("a description that reproduces the default voice renders exactly like the voice before the graph", "[p1-eng-003][fast][voice][equivalence]") {
    std::ifstream f(goldenPath(), std::ios::binary);
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    json::Value root;
    REQUIRE(json::parse(ss.str(), root).ok);
    const json::Value* cases = root.get("cases");
    REQUIRE(cases);
    REQUIRE(cases->size() == kGoldenCases.size());
    for (std::size_t i = 0; i < kGoldenCases.size(); ++i) {
        const auto& c = kGoldenCases[i];
        const json::Value& e = cases->at(i);
        INFO("rate " << c.sr << " " << qname(c.q) << " note " << c.note);
        REQUIRE(e.get("rate")->asNumber() == c.sr);
        // The default values are the empty description: the graph must add nothing.
        const auto x = goldenRender(c);
        const json::Value& s = *e.get("samples");
        float worst = 0.0f;
        for (std::size_t k = 0; k < s.size(); ++k)
            worst = std::max(worst, std::abs(x[k * kGoldenStride] - static_cast<float>(s.at(k).asNumber())));
        CHECK(worst <= kLibmTolerance);
        if (fnv1a(x) != e.get("hash")->asString()) {
            // Another libm: only the tolerance holds. Report it, do not hide it.
            WARN("hash differs from the golden file (expected on another C library); worst sample difference " << worst);
        }
    }
}

// The same golden file through the shared harness (P1-HAR-001). The old case above keeps its checks; this one
// adds what it never looked at: the quality and note of every case, that the file holds as many samples as the
// render needs, NaN, and the same-build hash where tests/golden/tolerances.json names the generating platform
// (the file itself has no "platform" key, so that name lives in the tolerance entry).
TEST_CASE("the default voice golden compares through the shared harness", "[p1-har-001][p1-eng-003][golden][fast][voice]") {
    namespace g = km::test::golden;
    const g::Tolerances tolerances = g::loadTolerancesFile(std::string(KM_GOLDEN_DIR) + "/tolerances.json");
    INFO("tolerances: " << tolerances.error);
    REQUIRE(tolerances.ok);
    const g::Tolerance tol = tolerances.forFile("layer_graph_default_voice.json");
    // Never looser than the constant it replaces, compared at the constant's float precision: the file holds
    // 2e-4 (test_golden_harness pins it), and the double 2e-4 is 5e-12 above the float 2e-4f.
    CHECK(static_cast<float>(tol.maxAbs) <= kLibmTolerance);

    std::vector<g::Render> renders;
    for (const auto& c : kGoldenCases) {
        g::Render r;
        r.rate = c.sr;
        r.quality = qname(c.q);
        r.note = c.note;
        r.stride = kGoldenStride;
        r.samples = goldenRender(c);
        REQUIRE(r.samples.size() == kGoldenSamples);
        renders.push_back(std::move(r));
    }
    const std::string tag = g::platformTag();
    g::GoldenFile file;
    REQUIRE(g::readGoldenFile(goldenPath(), file).empty());
    // The generating platform: the file's own key, else the tolerance entry's hash_platform.
    const std::string generating = file.platform.empty() ? tol.hashPlatform : file.platform;
    const bool sameBuild = !generating.empty() && generating == tag;

    const g::Verdict v = g::compareGolden(goldenPath(), renders, tag, tol);
    INFO("verdict " << g::statusName(v.status) << ": " << v.message);
    REQUIRE(v.cases.size() == kGoldenCases.size());
    if (sameBuild) {
        CHECK(v.status == g::Status::Match);
    } else {
        CHECK(v.passed());
        if (v.status == g::Status::ToleranceOnly) WARN("hash differs from the golden file on " << tag << " (expected on another C library): " << v.message);
    }

    // The structure is exact: a wrong quality, a wrong note, a shortened render are not tolerance questions.
    auto edited = renders;
    edited[3].quality = "live";
    CHECK(g::compareGolden(goldenPath(), edited, tag, tol).status == g::Status::StructureMismatch);
    edited = renders;
    edited[0].note += 1;
    CHECK(g::compareGolden(goldenPath(), edited, tag, tol).status == g::Status::StructureMismatch);
    edited = renders;
    edited[1].samples.resize(kGoldenSamples - 2 * kGoldenStride); // the file holds more samples than this render needs
    CHECK(g::compareGolden(goldenPath(), edited, tag, tol).status == g::Status::StructureMismatch);
    // NaN at a stride sample fails on any platform (the old std::max() ignored it).
    edited = renders;
    edited[2].samples[5 * kGoldenStride] = std::numeric_limits<float>::quiet_NaN();
    const g::Verdict nan = g::compareGolden(goldenPath(), edited, tag, tol);
    CHECK(!nan.passed());
    // A change just over the tolerance fails; just under passes on another platform, fails on the generating one.
    edited = renders;
    edited[0].samples[2 * kGoldenStride] += static_cast<float>(tol.maxAbs) * 1.5f;
    CHECK(!g::compareGolden(goldenPath(), edited, tag, tol).passed());
    edited = renders;
    edited[0].samples[2 * kGoldenStride] += static_cast<float>(tol.maxAbs) * 0.5f;
    const g::Verdict under = g::compareGolden(goldenPath(), edited, tag, tol);
    CHECK(under.status == (sameBuild ? g::Status::SameBuildMismatch : g::Status::ToleranceOnly));
}

TEST_CASE("a reverb on the bus rings on after the layer envelopes have ended", "[p1-eng-003][fast][voice][lifetime]") {
    // Punch and tail with 60 ms envelopes; a 1.5 s reverb on the bus. Without it the voice is silent
    // after 0.3 s, with it the tail is still audible at 1 s and the voice has not gone idle.
    const std::vector<KV> base{num("punch.ampDecay", 60.0), num("tail.ampDecay", 60.0), num("tail.ampHold", 0.0), num("punch.ampHold", 0.0),
                               num("voice.length", 3.0)};
    const ParamValues dry = valuesOf(presetJson(base));
    const ParamValues wet = valuesOf(presetJson(cat(base, {on("revB.enabled"), str("revB.route", "bus"), num("revB.decay", 1.5), num("revB.mix", 1.0)})));
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const double sr = 48000.0;
        const std::size_t n = static_cast<std::size_t>(sr * 1.5);
        auto windowPeak = [&](const std::vector<float>& x, double from, double to) {
            float p = 0.0f;
            for (std::size_t i = static_cast<std::size_t>(from * sr); i < static_cast<std::size_t>(to * sr) && i < x.size(); ++i) p = std::max(p, std::abs(x[i]));
            return p;
        };
        const auto a = renderVoice(dry, sr, q, n);
        const auto b = renderVoice(wet, sr, q, n);
        REQUIRE(windowPeak(a, 0.0, 0.1) > 0.1f);
        CHECK(windowPeak(a, 1.0, 1.5) < 1e-4f);
        CHECK(windowPeak(b, 1.0, 1.5) > 1e-3f);
        // The voice reports itself active while the reverb sounds.
        auto voice = makeVoice(wet, sr, q);
        voice->noteOn(41, 100);
        std::vector<float> x(n);
        for (std::size_t i = 0; i < n; i += 64) voice->process(x.data() + i, std::min<std::size_t>(64, n - i));
        CHECK(voice->isActive());
    }
}

TEST_CASE("a core reused by later note-ons plays the same note bit for bit like a fresh voice", "[p1-eng-003][fast][voice][repeatability]") {
    // A long, wet reverb in a layer chain or on the bus, both reverb types. Seven note-ons of one
    // note, 4800 samples apart, cycle all three cores several times; each retrigger lands while the
    // previous note's reverb is still ringing, so a core reconfigured without clearing the reverb
    // would carry that tail into the new note. After the 10 ms crossfade the output must equal a
    // fresh voice's, bit for bit.
    constexpr std::size_t period = 4800, from = 480, block = 64;
    for (const char* type : {"fdn", "plate"})
        for (const char* route : {"tok", "bus"})
            for (RenderQuality q : kQualities) {
                INFO(type << " reverb on " << route << ", " << qname(q));
                const double sr = 48000.0;
                const ParamValues v = valuesOf(presetJson(
                    cat(allLayers(), cat(effect("revA", route, 1), {str("revA.type", type), num("revA.decay", 3.0), num("revA.mix", 0.8), num("voice.length", 3.0)}))));
                const auto fresh = renderVoice(v, sr, q, period, block);
                REQUIRE(km::test::peakAbs(fresh) > 0.1f);
                auto voice = makeVoice(v, sr, q);
                for (int k = 0; k < 7; ++k) {
                    INFO("note-on " << k);
                    voice->noteOn(41, 100);
                    std::vector<float> out(period, 0.0f);
                    for (std::size_t i = 0; i < period; i += block) voice->process(out.data() + i, block);
                    CHECK(std::equal(out.begin() + from, out.end(), fresh.begin() + from));
                    // The control: the tail that the next note-on lands on is really there.
                    float tail = 0.0f;
                    for (std::size_t i = period - 480; i < period; ++i) tail = std::max(tail, std::abs(out[i]));
                    CHECK(tail > 1e-3f);
                }
            }
}

TEST_CASE("a new description handed to a sounding voice allocates nothing and plays from the next note", "[p1-eng-003][fast][voice][realtime]") {
    const ParamValues plain = valuesOf(presetJson(allLayers()));
    const ParamValues heavy = valuesOf(presetJson(cat(allLayers(), cat(mixedChain("tail"), cat(shaper("shpC", "bus", 0, 3.0), effect("revA", "punch", 0))))));
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const double sr = 48000.0;
        auto voice = makeVoice(plain, sr, q);
        std::vector<float> first(9600), second(9600), tmp(512);
        voice->noteOn(41, 100);
        for (std::size_t i = 0; i < first.size(); i += 64) voice->process(first.data() + i, 64);
        // Mid-note: 4800 samples into the next kick, the new description arrives, then a note-on.
        voice->noteOn(41, 100);
        for (int i = 0; i < 75; ++i) voice->process(tmp.data(), 64);
        if (km::test::allocCounterActive()) {
            const long a0 = km::test::audioThreadAllocations();
            {
                km::test::AudioThreadScope scope;
                voice->setParams(heavy);
                voice->noteOn(41, 100);
                for (int i = 0; i < 150; ++i) voice->process(tmp.data(), 64);
                voice->setParams(plain);
                voice->noteOn(41, 100);
                voice->process(tmp.data(), 64);
                voice->setParams(heavy);
            }
            CHECK(km::test::audioThreadAllocations() == a0);
        } else {
            voice->setParams(heavy);
        }
        voice->noteOn(41, 100);
        for (std::size_t i = 0; i < second.size(); i += 64) voice->process(second.data() + i, 64);
        // The kick that follows the hand-over is the heavy one, from its first sample on.
        CHECK(km::test::allFinite(second));
        auto diffFrom = [](const std::vector<float>& a, const std::vector<float>& b, std::size_t from) {
            float m = 0.0f;
            for (std::size_t i = from; i < std::min(a.size(), b.size()); ++i) m = std::max(m, std::abs(a[i] - b[i]));
            return m;
        };
        CHECK(diffFrom(first, second, 400) > 1e-2f); // past the retrigger fade, which would count the old kick
        // After the 5 ms retrigger fade (240 samples at most) the kick is exactly a fresh heavy kick (D-235).
        const auto fresh = renderVoice(heavy, sr, q, second.size());
        CHECK(std::equal(second.begin() + 400, second.end(), fresh.begin() + 400));
        // ... and it is not the light one: the fresh light kick differs from it.
        CHECK(diffFrom(renderVoice(plain, sr, q, second.size()), second, 400) > 1e-2f);
    }
}

// =============================================================== 5. fuzz

TEST_CASE("random descriptions are always valid and render finite sound", "[p1-eng-003][fuzz]") {
    const std::uint32_t seed = [] {
        const char* s = std::getenv("KM_FUZZ_SEED");
        return s ? static_cast<std::uint32_t>(std::strtoul(s, nullptr, 10)) : 20261218u;
    }();
    INFO("seed " << seed << " (set KM_FUZZ_SEED to repeat)");
    std::mt19937 rng(seed);
    auto pick = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    const char* types[] = {"hard", "tanh", "cubic", "sinefold", "overdrive", "diode", "waveshaper", "inflator", "halfsine", "wavefolder", "bitcrusher"};
    const char* btypes[] = {"bell", "lowCut", "highCut", "lowShelf", "highShelf", "notch", "bandPass"};
    for (int iter = 0; iter < 120; ++iter) {
        std::vector<KV> v;
        for (std::size_t l = 0; l < kNumSources; ++l) v.push_back(on(std::string(kLayerKeys[l]) + ".enabled", pick(0, 3) != 0));
        for (int g = 0; g < 4; ++g) {
            const std::string k = std::string("shp") + "ABCD"[g];
            v = cat(v, {on(k + ".enabled", pick(0, 2) != 0), str(k + ".route", kRouteNames[static_cast<std::size_t>(pick(0, 6))]),
                        num(k + ".position", pick(-2, 9)), str(k + ".type", types[pick(0, 10)]), num(k + ".drive", pick(-5, 60)),
                        num(k + ".passes", pick(0, 6)), num(k + ".mix", pick(0, 3) / 2.0), num(k + ".outGain", pick(-30, 15))});
        }
        for (int b = 1; b <= 20; ++b) {
            char k[8];
            std::snprintf(k, sizeof k, "eq%02d", b);
            if (pick(0, 2) == 0) v = cat(v, bell(b, kRouteNames[static_cast<std::size_t>(pick(0, 6))], pick(0, 7), btypes[pick(0, 6)], pick(5, 30000), pick(-40, 40)));
        }
        for (const char* fx : {"flanger", "ring", "disperser", "phaser", "resonator", "vocoder", "formant", "revA", "revB", "mb", "transient"})
            if (pick(0, 3) == 0) v = cat(v, effect(fx, kRouteNames[static_cast<std::size_t>(pick(0, 6))], pick(0, 7)));
        const std::string json = presetJson(v);
        Preset p;
        GraphDesc d;
        INFO("iteration " << iter);
        REQUIRE(loadGraphJson(json, p, d).ok);
        checkDescInvariants(d);
        CHECK(sameDesc(d, describeGraph(p.values, p.curves))); // loader and pure function agree
        // Render a short note through the voice at a random rate and quality.
        const double sr = kRates[static_cast<std::size_t>(pick(0, 3))];
        const RenderQuality q = kQualities[static_cast<std::size_t>(pick(0, 1))];
        const auto x = renderVoice(p.values, sr, q, static_cast<std::size_t>(sr * 0.1), static_cast<std::size_t>(pick(1, 700)));
        REQUIRE(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) <= kSafetyCeiling);
    }
}
