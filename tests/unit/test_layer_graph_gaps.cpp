// P1-ENG-003, test gaps found by the evaluator's mutation run on PR #33 (head 7162b10). Each case
// here kills a mutant of plugin/Source/engine/LayerGraph.cpp or KickVoice.cpp that the earlier
// suites let survive:
//   - state reset at configure: the in-segment EQ bell and the layer alignment ring;
//   - the in-segment dry path of a partly wet shaper: delayed like the wet path, linear;
//   - the disperser's dry weight;
//   - key tracking of the flanger and the ring modulator;
//   - the registry's choice indices reaching the resonator scale and the reverb type;
//   - the voice's hold timer reset at note-on, and retrigger hits through the punch chain in both
//     the shared-hit and the non-shared-hit render paths.
// The cases pass on the code as it is (tests of behaviour that exists); each was run against its
// mutant and fails on it (see the PR notes).
#include "TestUtils.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"
#include "dsp/FdnReverb.h"
#include "dsp/PlateReverb.h"
#include "dsp/ResonatorBank.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numbers>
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

// ---------------------------------------------------------------- signals and rigs

std::vector<float> testSource(double sr, std::size_t n, float amp = 0.7f, double hz = 55.0) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * hz * t) * std::exp(-6.0 * t));
    }
    return x;
}

/// A steady sine from sample 0: the same waveform at any amplitude, for linearity checks.
std::vector<float> steadySine(double sr, std::size_t n, double amp, double hz) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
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

using Sources = std::array<std::vector<float>, kNumSources>;
std::array<const float*, kNumSources> pointers(const Sources& s, std::initializer_list<std::size_t> which) {
    std::array<const float*, kNumSources> p{};
    for (auto w : which) p[w] = s[w].data();
    return p;
}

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

/// `x` through the tok layer only (a bit-exact bypass when the tok chain is empty).
std::vector<float> throughTok(const std::string& json, const std::vector<float>& x, RenderQuality q, double sr, int note) {
    GraphRig rig(json, sr, q, note);
    Sources src;
    src[0] = x;
    return runGraph(*rig.graph, pointers(src, {0}), x.size(), {64});
}

float maxAbsDiff(const std::vector<float>& a, const std::vector<float>& b) {
    float m = 0.0f;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) m = std::max(m, std::abs(a[i] - b[i]));
    return m;
}
float maxAbsDiffFrom(const std::vector<float>& a, const std::vector<float>& b, std::size_t from) {
    float m = 0.0f;
    for (std::size_t i = from; i < std::min(a.size(), b.size()); ++i) m = std::max(m, std::abs(a[i] - b[i]));
    return m;
}
float peakFrom(const std::vector<float>& a, std::size_t from) {
    float m = 0.0f;
    for (std::size_t i = from; i < a.size(); ++i) m = std::max(m, std::abs(a[i]));
    return m;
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
                               bool sharedHits = true) {
    auto voice = makeVoice(v, sr, q);
    voice->setSharedHits(sharedHits);
    voice->noteOn(41, 100);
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

constexpr std::array<RenderQuality, 2> kQualities{RenderQuality::Live, RenderQuality::Reference};
const char* qname(RenderQuality q) { return q == RenderQuality::Live ? "live" : "reference"; }

} // namespace

// =============================================================== state reset at configure

TEST_CASE("repeated notes through an in-segment bell and aligned layers repeat the fresh voice bit for bit", "[p1-eng-003][gaps][fast][repeatability]") {
    // Layer chains of different latencies (shaper segments on the tail and the punch, none on the
    // tok), so the alignment ring is in use, and an EQ bell sitting between two tail shapers, so it
    // runs inside the oversampled segment (the in-segment bell). Seven note-ons cycle the three
    // cores; each retrigger lands on a core that still holds the previous note's bell, ADAA and ring
    // state, and the reverb tail on the bus is still ringing. Configure alone must clear that state:
    // after the 10 ms crossfade the output equals a fresh voice's, bit for bit.
    constexpr std::size_t period = 4800, from = 480, block = 64;
    const double sr = 48000.0;
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const ParamValues v = valuesOf(presetJson(cat(
            cat(cat(allLayers(), shaper("shpA", "tail", 0, 3.0)), cat(bell(1, "tail", 1, "bell", 300.0, 4.0), shaper("shpB", "tail", 2, 2.0))),
            cat(shaper("shpC", "punch", 0, 0.0, "hard"),
                cat(effect("revA", "bus", 5), {num("revA.decay", 3.0), num("revA.mix", 0.5), num("voice.length", 3.0)})))));
        const auto fresh = renderVoice(v, sr, q, period, block);
        REQUIRE(km::test::peakAbs(fresh) > 0.1f);
        auto voice = makeVoice(v, sr, q);
        for (int k = 0; k < 7; ++k) {
            INFO("note-on " << k);
            voice->noteOn(41, 100);
            std::vector<float> out(period, 0.0f);
            for (std::size_t i = 0; i < period; i += block) voice->process(out.data() + i, block);
            CHECK(std::equal(out.begin() + from, out.end(), fresh.begin() + from));
        }
    }
}

TEST_CASE("a graph configured again plays the same as a fresh graph: bell and alignment ring", "[p1-eng-003][gaps][fast][repeatability]") {
    // The same fact at graph level, without the voice's own resets: a layer on the tail chain whose
    // in-segment bell and alignment ring are left full by the first run, then configure again with
    // the identical description and run again.
    const double sr = 48000.0;
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        const std::string json = presetJson(cat(layersOnly({0, 3}),
            cat(cat(shaper("shpA", "tail", 0, 3.0), bell(1, "tail", 1, "bell", 300.0, 12.0)), shaper("shpB", "tail", 2, 2.0))));
        GraphRig rig(json, sr, q);
        REQUIRE(rig.graph->chainLatency(Route::Tail) > rig.graph->chainLatency(Route::Tok));
        Sources src;
        src[0] = testSource(sr, 4096, 0.5f, 80.0);
        src[3] = testSource(sr, 4096, 0.7f, 120.0);
        const auto first = runGraph(*rig.graph, pointers(src, {0, 3}), 4096, {64});
        REQUIRE(km::test::peakAbs(first) > 0.05f);
        rig.graph->configure(rig.cfg.preset.values.quantised(), rig.cfg.preset.curves, rig.cfg.desc, 41);
        const auto second = runGraph(*rig.graph, pointers(src, {0, 3}), 4096, {64});
        CHECK(first == second);
    }
}

// =============================================================== the in-segment dry path

TEST_CASE("a partly wet shaper keeps a dry path that is linear and delayed like the wet path", "[p1-eng-003][gaps][fast][mix]") {
    // Inside the oversampled segment (a shaper with mix above 0) the dry signal is delayed by the
    // passes' ADAA delay, whole high-rate samples plus a half-sample average: the response of the
    // shaper to a linear input. The output is m * wet + (1 - m) * dry, so the dry path of a run at
    // mix m is dry = (y(m) - m * y(1)) / (1 - m). Three facts pin it, each failing on a mutant:
    //  - linear: that dry path of a steady 2 kHz sine scales exactly with the input amplitude, even
    //    where the shaper saturates (fails when the dry path is the wet signal);
    //  - aligned: far below the shaper's knee it equals the wet output to 0.2% of the peak (fails
    //    when it misses the half-sample delay: the two then differ by 3% at 2 kHz);
    //  - weighted: it comes out the same from mix 0.5 and mix 0.25 (fails on a wrong dry weight).
    // The drive is 0 dB so the oversampling tier does not depend on the mix (checked below): the
    // renders being combined run through the same filters.
    const double sr = 48000.0;
    constexpr std::size_t n = 8192, skip = 256;
    for (RenderQuality q : kQualities)
        for (int passes : {1, 2, 3}) {
            INFO(qname(q) << ", " << passes << " passes");
            int factor = -1;
            auto run = [&](double mix, double amp) {
                const std::string json = presetJson(cat(layersOnly({0}),
                    cat(shaper("shpA", "tok", 0, 0.0), {num("shpA.mix", mix), num("shpA.passes", passes)})));
                GraphRig rig(json, sr, q);
                if (factor < 0) factor = rig.graph->segmentFactor(Route::Tok);
                REQUIRE(factor > 1);
                REQUIRE(rig.graph->segmentFactor(Route::Tok) == factor);
                Sources src;
                src[0] = steadySine(sr, n, amp, 2000.0);
                return runGraph(*rig.graph, pointers(src, {0}), n, {64});
            };
            auto dryOf = [&](double m, double amp, const std::vector<float>& wet) {
                const auto mixed = run(m, amp);
                std::vector<float> d(n);
                for (std::size_t i = 0; i < n; ++i) d[i] = static_cast<float>((static_cast<double>(mixed[i]) - m * wet[i]) / (1.0 - m));
                return d;
            };
            const auto wetBig = run(1.0, 0.8), wetSmall = run(1.0, 1e-3);
            const auto dryBig = dryOf(0.5, 0.8, wetBig), drySmall = dryOf(0.5, 1e-3, wetSmall), dryBigQ = dryOf(0.25, 0.8, wetBig);
            REQUIRE(peakFrom(dryBig, skip) > 0.1f);
            REQUIRE(maxAbsDiffFrom(wetBig, dryBig, skip) > 0.05f); // the shaper does saturate
            // Linear: dry(0.8) / 0.8 equals dry(0.001) / 0.001.
            float lin = 0.0f;
            for (std::size_t i = skip; i < n; ++i) lin = std::max(lin, std::abs(static_cast<float>(dryBig[i] / 0.8 - drySmall[i] / 1e-3)));
            INFO("linearity: |dry(0.8) / 0.8 - dry(1e-3) / 1e-3| = " << lin << " of peak " << peakFrom(dryBig, skip) / 0.8f);
            CHECK(lin < 1e-3f * (peakFrom(dryBig, skip) / 0.8f));
            // Aligned: the shaper is the identity far below its knee, so wet and dry agree.
            INFO("small signal: |wet - dry| = " << maxAbsDiffFrom(wetSmall, drySmall, skip) << " of peak " << peakFrom(wetSmall, skip));
            CHECK(maxAbsDiffFrom(wetSmall, drySmall, skip) < 2e-3f * peakFrom(wetSmall, skip));
            // Weighted: the same dry path from two mixes.
            INFO("dry from mix 0.5 vs mix 0.25: " << maxAbsDiffFrom(dryBig, dryBigQ, skip));
            CHECK(maxAbsDiffFrom(dryBig, dryBigQ, skip) < 1e-4f);
        }
}

// =============================================================== disperser dry weight

TEST_CASE("the disperser at mix 0 is a bit-exact bypass and at other mixes the linear blend", "[p1-eng-003][gaps][fast][fx]") {
    const double sr = 48000.0;
    const auto x = testSource(sr, 8192, 0.5f, 200.0);
    auto run = [&](double mix) {
        return throughTok(presetJson(cat(layersOnly({0}), cat(effect("disperser", "tok", 0), {num("disperser.mix", mix), num("disperser.stages", 16)}))),
                          x, RenderQuality::Live, sr, 41);
    };
    const auto bypass = throughTok(presetJson(layersOnly({0})), x, RenderQuality::Live, sr, 41);
    const auto wet = run(1.0);
    REQUIRE(maxAbsDiff(wet, bypass) > 0.05f); // the disperser does something
    CHECK(run(0.0) == bypass);
    for (double m : {0.25, 0.5, 0.75}) {
        const auto mixed = run(m);
        float worst = 0.0f;
        for (std::size_t i = 0; i < x.size(); ++i)
            worst = std::max(worst, std::abs(mixed[i] - static_cast<float>(m * wet[i] + (1.0 - m) * bypass[i])));
        INFO("mix " << m << ": worst deviation from m * wet + (1 - m) * dry = " << worst);
        CHECK(worst < 1e-6f);
    }
}

// =============================================================== key tracking

TEST_CASE("flanger and ring modulator follow the played note only with key tracking on", "[p1-eng-003][gaps][fast][fx]") {
    const double sr = 48000.0;
    const auto x = testSource(sr, 8192, 0.5f, 200.0);
    auto run = [&](const char* fx, bool track, int note) {
        const std::string k = fx;
        return throughTok(presetJson(cat(layersOnly({0}), cat(effect(fx, "tok", 0), {on(k + ".keyTrack", track), num(k + ".mix", 0.5)}))),
                          x, RenderQuality::Live, sr, note);
    };
    for (const char* fx : {"flanger", "ring"}) {
        const auto tracked41 = run(fx, true, 41), tracked53 = run(fx, true, 53);
        const auto fixed41 = run(fx, false, 41), fixed53 = run(fx, false, 53);
        INFO(fx << ": tracked 41 vs 53 differ by " << maxAbsDiff(tracked41, tracked53) << ", fixed 41 vs 53 by " << maxAbsDiff(fixed41, fixed53));
        CHECK(maxAbsDiff(tracked41, tracked53) > 1e-2f);
        CHECK(fixed41 == fixed53);
        // Control: the block is audible (the output is not the input).
        CHECK(maxAbsDiff(tracked41, x) > 1e-2f);
    }
    // The fixed pitch is note 41: a tracked block played on note 41 is the fixed block.
    CHECK(run("ring", true, 41) == run("ring", false, 41));
    CHECK(run("ring", true, 53) != run("ring", false, 53));
}

// =============================================================== registry choice indices

namespace {

struct ScaleCase {
    const char* name;
    km::dsp::ResonatorTuning tuning;
    km::dsp::ResonatorScale scale;
};

/// What each choice of resonator.scale means: "harmonic" tunes to the note's harmonics, the rest to a scale.
constexpr std::array<ScaleCase, 6> kScaleCases{{
    {"harmonic", km::dsp::ResonatorTuning::Harmonic, km::dsp::ResonatorScale::Chromatic},
    {"chromatic", km::dsp::ResonatorTuning::Scale, km::dsp::ResonatorScale::Chromatic},
    {"major", km::dsp::ResonatorTuning::Scale, km::dsp::ResonatorScale::Major},
    {"minor", km::dsp::ResonatorTuning::Scale, km::dsp::ResonatorScale::NaturalMinor},
    {"harmonicMinor", km::dsp::ResonatorTuning::Scale, km::dsp::ResonatorScale::HarmonicMinor},
    {"pentatonic", km::dsp::ResonatorTuning::Scale, km::dsp::ResonatorScale::MinorPentatonic},
}};

} // namespace

TEST_CASE("every resonator.scale choice of the registry reaches the bank as its own tuning and scale", "[p1-eng-003][gaps][fast][fx]") {
    const double sr = 48000.0;
    const int note = 48;
    const auto* spec = ParamRegistry::instance().find("resonator.scale");
    REQUIRE(spec != nullptr);
    REQUIRE(spec->choices.size() == kScaleCases.size());
    const auto x = testSource(sr, 9600, 0.5f, 110.0);
    const float noteHz = static_cast<float>(440.0 * std::exp2((note - 69) / 12.0));
    auto expected = [&](const ScaleCase& c) {
        km::dsp::ResonatorBank rb;
        rb.prepare(sr, 32);
        rb.setNoteHz(noteHz);
        rb.setCount(16);
        rb.setTuning(c.tuning);
        rb.setScale(c.scale);
        rb.setDecay(300.0f * 1e-3f);
        rb.setTilt((0.5f - 0.5f) * 12.0f);
        rb.setMix(1.0f);
        km::dsp::ResonatorDesign d{};
        km::dsp::ResonatorBank::design(rb.settings(), sr, d, false);
        rb.publishDesign(d);
        rb.reset();
        std::vector<float> y = x;
        for (std::size_t i = 0; i < y.size(); i += 32) rb.process(y.data() + i, std::min<std::size_t>(32, y.size() - i));
        return y;
    };
    std::vector<std::vector<float>> all;
    for (std::size_t i = 0; i < spec->choices.size(); ++i) {
        const ScaleCase& c = kScaleCases[i];
        INFO("choice " << i << " is " << spec->choices[i]);
        REQUIRE(spec->choices[i] == c.name); // the registry order is the contract of this table
        GraphRig rig(presetJson(cat(layersOnly({0}), cat(effect("resonator", "tok", 0),
                         {str("resonator.scale", c.name), num("resonator.count", 16), num("resonator.decay", 300.0),
                          num("resonator.bright", 0.5), num("resonator.mix", 1.0), on("resonator.keyTrack")}))),
                     sr, RenderQuality::Live, note);
        std::vector<float> y(x.size());
        rig.graph->processChain(Route::Tok, x.data(), y.data(), x.size());
        const auto want = expected(c);
        REQUIRE(km::test::peakAbs(want) > 0.01f);
        CHECK(maxAbsDiff(y, want) <= 1e-6f * km::test::peakAbs(want));
        all.push_back(want);
    }
    // Control: the choices are told apart by this test's own signal (the references are distinct).
    for (std::size_t a = 0; a < all.size(); ++a)
        for (std::size_t b = a + 1; b < all.size(); ++b) {
            INFO(kScaleCases[a].name << " vs " << kScaleCases[b].name);
            CHECK(maxAbsDiff(all[a], all[b]) > 1e-3f);
        }
}

TEST_CASE("every reverb type choice of the registry reaches the matching reverb", "[p1-eng-003][gaps][fast][fx]") {
    const double sr = 48000.0;
    const auto x = testSource(sr, 9600, 0.5f, 110.0);
    std::vector<std::vector<float>> byType;
    for (const char* key : {"revA", "revB"}) {
        const auto* spec = ParamRegistry::instance().find(std::string(key) + ".type");
        REQUIRE(spec != nullptr);
        REQUIRE(spec->choices.size() == 2);
        REQUIRE(spec->choices[0] == "fdn");
        REQUIRE(spec->choices[1] == "plate");
        byType.clear();
        for (const std::string& type : spec->choices) {
            INFO(key << " type " << type);
            const std::string k = key;
            GraphRig rig(presetJson(cat(layersOnly({0}), cat(effect(key, "tok", 0),
                             {str(k + ".type", type), num(k + ".decay", 1.0), num(k + ".damping", 8000.0), num(k + ".predelay", 0.0), num(k + ".mix", 1.0)}))),
                         sr, RenderQuality::Live);
            std::vector<float> y(x.size());
            rig.graph->processChain(Route::Tok, x.data(), y.data(), x.size());
            std::vector<float> want = x;
            if (type == "fdn") {
                km::dsp::FdnReverb r;
                r.prepare(sr, 32);
                r.setDecay(1.0f);
                r.setDampingFrequency(8000.0f);
                r.setPreDelayMs(0.0f);
                r.setMix(1.0f);
                r.reset();
                for (std::size_t i = 0; i < want.size(); i += 32) r.process(want.data() + i, std::min<std::size_t>(32, want.size() - i));
            } else {
                km::dsp::PlateReverb r;
                r.prepare(sr, 32);
                r.setDecay(1.0f);
                r.setDampingFrequency(8000.0f);
                r.setPreDelayMs(0.0f);
                r.setMix(1.0f);
                r.reset();
                for (std::size_t i = 0; i < want.size(); i += 32) r.process(want.data() + i, std::min<std::size_t>(32, want.size() - i));
            }
            REQUIRE(km::test::peakAbs(want) > 0.01f);
            CHECK(maxAbsDiff(y, want) <= 1e-6f * km::test::peakAbs(want));
            byType.push_back(want);
        }
        CHECK(maxAbsDiff(byType[0], byType[1]) > 1e-3f); // control: the two types sound different
    }
}

// =============================================================== voice: hold timer, retrigger hits

TEST_CASE("a core reused after a long note idles at the same time as a fresh core", "[p1-eng-003][gaps][fast][voice][lifetime]") {
    // The graph hold (D-254) is a deadline in layer time, renewed by every sounding sub-block. The
    // note-on that reuses a core restarts layer time at 0, so the deadline of the previous note
    // (here about two seconds away, from a loud reverb) must be forgotten. It is only visible when
    // the new note has nothing sounding to renew it: every layer off and one shaper on the bus
    // (graph on). That voice must then go idle exactly when a fresh voice does, within a few blocks.
    const double sr = 48000.0;
    constexpr std::size_t block = 64, maxBlocks = 6 * 48000 / block;
    const ParamValues longV = valuesOf(presetJson(cat(allLayers(), cat(effect("revA", "bus", 1),
        {num("revA.decay", 4.0), num("revA.mix", 0.9), num("voice.length", 3.0)}))));
    const ParamValues silentV = valuesOf(presetJson(cat(layersOnly({}), cat(shaper("shpA", "bus", 0, 3.0), {num("voice.length", 3.0)}))));
    auto idleBlocks = [&](KickVoice& voice) {
        std::vector<float> out(block);
        for (std::size_t b = 0; b < maxBlocks; ++b) {
            voice.process(out.data(), block);
            if (!voice.isActive()) return b + 1;
        }
        return maxBlocks;
    };
    for (RenderQuality q : kQualities) {
        INFO(qname(q));
        auto fresh = makeVoice(silentV, sr, q);
        fresh->noteOn(41, 100);
        const std::size_t freshIdle = idleBlocks(*fresh);
        REQUIRE(freshIdle < 64); // a silent note: idle within a few grid sub-blocks plus the graph hold

        auto voice = makeVoice(longV, sr, q);
        std::vector<float> out(block);
        for (int k = 0; k < 3; ++k) { // one long loud note per core
            voice->noteOn(41, 100);
            for (std::size_t b = 0; b < 2 * 48000 / block; ++b) voice->process(out.data(), block);
            REQUIRE(voice->isActive());
        }
        voice->setParams(silentV);
        voice->noteOn(41, 100); // lets the last long note fade out (10 ms) and its core settle
        idleBlocks(*voice);
        for (int k = 0; k < 3; ++k) { // each core replays the silent description in turn
            voice->noteOn(41, 100);
            const std::size_t idle = idleBlocks(*voice);
            INFO("silent note " << k << " on a reused core idles after " << idle << " blocks, a fresh voice after " << freshIdle);
            CHECK(idle == freshIdle);
        }
    }
}

TEST_CASE("three retrigger hits go through a gain-only punch chain, shared hits or not", "[p1-eng-003][gaps][fast][voice][retrigger]") {
    // Hits start later than the note but are punch-layer signal: they must pass the punch chain
    // like the first hit. A gain-only chain (mix 0 shaper, out gain g) is g times the output without a
    // chain, to float rounding. The shared-hit path replays the first hit from a history; the non-shared path
    // renders every hit itself (also what one hit and hits further apart than the history use).
    const double sr = 48000.0;
    constexpr std::size_t n = 48000;
    for (RenderQuality q : kQualities)
        for (bool shared : {true, false})
            for (int count : {3, 1}) {
                const auto base = cat(layersOnly({2}), {on("retrig.enabled"), num("retrig.count", count), num("retrig.offsetBeats", 0.25), on("busClip.enabled", false)});
                const auto plain = renderVoice(valuesOf(presetJson(base)), sr, q, n, 64, shared);
                const float latePeak = peakFrom(plain, 6000);
                for (double gdb : {0.0, -6.0}) {
                    const auto chained = renderVoice(valuesOf(presetJson(cat(base, {on("shpA.enabled"), str("shpA.route", "punch"), num("shpA.mix", 0.0), num("shpA.outGain", gdb)}))),
                                                     sr, q, n, 64, shared);
                    const float g = static_cast<float>(std::pow(10.0, gdb / 20.0));
                    float worst = 0.0f;
                    for (std::size_t i = 0; i < n; ++i) worst = std::max(worst, std::abs(chained[i] - g * plain[i]));
                    INFO(qname(q) << ", " << (shared ? "shared" : "non-shared") << " hits, " << count << " hits, gain " << gdb
                                  << " dB: worst |chain - g * plain| " << worst << ", peak " << km::test::peakAbs(plain)
                                  << ", peak after sample 6000 " << latePeak);
                    CHECK(km::test::peakAbs(plain) > 0.1f);
                    if (count > 1) CHECK(latePeak > 0.05f); // the later hits are really there
                    CHECK(worst < 2e-6f * km::test::peakAbs(plain)); // float rounding of the DC blocker state: 1e-6 of the peak seen
                }
            }
}
