#include "engine/KickRenderer.h"
#include "AllocCounter.h"
#include "GoldenHarness.h"
#include "TestUtils.h"
#include "dsp/Loudness.h"
#include "dsp/TruePeak.h"
#include "dsp/WindowedDc.h"
#include "dsp/ZeroPhaseSubsonic.h"
#include "engine/Json.h"
#include "engine/KickVoice.h"
#include "engine/Preset.h"
#include "engine/ReferenceRenderer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace km::engine;

namespace {
std::vector<float> renderKick(double sr, std::size_t block, int note = 30, std::size_t n = 48000) {
    KickRenderer k;
    k.prepare(sr, 2048);
    k.noteOn(note);
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; i += block) k.process(out.data() + i, std::min(block, n - i));
    return out;
}
} // namespace

TEST_CASE("kick render is finite, bounded and decays", "[engine]") {
    const auto x = renderKick(48000.0, 128);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.0f);
    CHECK(km::test::peakAbs(x) > 0.3f);
    std::vector<float> tail(x.end() - 4800, x.end());
    CHECK(km::test::peakAbs(tail) < 0.05f);
}

TEST_CASE("kick render is deterministic and block-size independent", "[engine][determinism]") {
    const auto ref = renderKick(48000.0, 32);
    const auto block = GENERATE(1, 17, 64, 128, 441, 2048);
    CHECK(renderKick(48000.0, static_cast<std::size_t>(block)) == ref);
}

TEST_CASE("kick renders at every supported sample rate", "[engine][samplerate]") {
    const double sr = GENERATE(44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    const auto x = renderKick(sr, 256, 30, static_cast<std::size_t>(sr));
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.0f);
}

TEST_CASE("retrigger restarts identically", "[engine][determinism]") {
    KickRenderer k;
    k.prepare(48000.0, 512);
    std::vector<float> a(9600), b(9600);
    k.noteOn(33);
    k.process(a.data(), a.size());
    k.noteOn(33);
    k.process(b.data(), b.size());
    CHECK(a == b);
}

// ---- P1-ENG-001: fixed 32-sample sub-blocks (contract docs/contracts/P1-ENG-001.md) ----

static_assert(kSubBlock == 32, "P1-ENG-001: the engine sub-block size is the constant 32");

namespace {
/// Renders `total` samples by calling process() with the host block sizes in `pattern`, cycled.
/// Returns the output and the number of sub-blocks the renderer computed.
std::pair<std::vector<float>, std::size_t> renderPattern(double sr, const std::vector<std::size_t>& pattern,
                                                         std::size_t total) {
    KickRenderer k;
    k.prepare(sr, 4096);
    k.noteOn(30);
    // Sentinel: any sample the renderer fails to write keeps a value it can never produce.
    std::vector<float> out(total, 1234.5f);
    std::size_t pos = 0, idx = 0;
    while (pos < total) {
        const std::size_t want = pattern[idx++ % pattern.size()];
        const std::size_t n = std::min(want, total - pos);
        k.process(out.data() + pos, n);
        pos += n;
    }
    return {out, k.subBlocksRendered()};
}
} // namespace

TEST_CASE("engine sub-block size is the constant 32", "[engine][subblock][acceptance]") {
    CHECK(kSubBlock == 32u);
    // The renderer computes exactly ceil(n / 32) sub-blocks for n samples, whatever the host does.
    for (const std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{31}, std::size_t{32}, std::size_t{33},
                                std::size_t{1000}}) {
        KickRenderer k;
        k.prepare(48000.0, 512);
        k.noteOn(30);
        std::vector<float> out(n);
        k.process(out.data(), n);
        CHECK(k.subBlocksRendered() == (n + kSubBlock - 1) / kSubBlock);
    }
}

TEST_CASE("host buffers of any size are chopped identically into 32-sample sub-blocks",
          "[engine][subblock][determinism][acceptance]") {
    // Acceptance list (1, 32, 64, 127, 128, 512, 1024) plus the evaluator's sizes, at three rates.
    const std::vector<std::size_t> sizes = {1, 7, 31, 32, 33, 64, 127, 128, 333, 512, 1024, 4096};
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto total = static_cast<std::size_t>(0.75 * sr) + 17; // not a multiple of 32
        const auto [ref, refBlocks] = renderPattern(sr, {kSubBlock}, total);
        REQUIRE(km::test::allFinite(ref));
        CHECK(refBlocks == (total + kSubBlock - 1) / kSubBlock);
        for (const std::size_t size : sizes) {
            INFO("rate " << sr << " host block " << size);
            const auto [out, blocks] = renderPattern(sr, {size}, total);
            CHECK(out == ref); // bit-identical, and no sample left at the sentinel
            CHECK(blocks == refBlocks);
        }
    }
}

TEST_CASE("odd and irregular host sizes carry the remainder with no sample loss",
          "[engine][subblock][determinism][acceptance]") {
    // Irregular sequences, zero-length calls included (a host may call process with 0 samples).
    const std::vector<std::vector<std::size_t>> patterns = {
        {0, 1, 0, 31, 33, 0, 7},
        {5, 0, 0, 127, 1, 64, 333, 0},
        {1023, 1, 0, 2, 4096, 3},
        {17, 19, 23, 29, 0, 31, 37},
    };
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto total = static_cast<std::size_t>(0.5 * sr) + 5;
        const auto [ref, refBlocks] = renderPattern(sr, {kSubBlock}, total);
        for (std::size_t p = 0; p < patterns.size(); ++p) {
            INFO("rate " << sr << " pattern " << p);
            const auto [out, blocks] = renderPattern(sr, patterns[p], total);
            CHECK(out == ref);
            CHECK(blocks == refBlocks);
        }
    }
}

// ---- P1-DSP-010 placement: the DC blocker sits before the final clipper ----

TEST_CASE("kick DC blocker runs before the final clipper", "[engine][dc][acceptance]") {
    // A hard-driven kick whose first half cycle is a large positive lobe (sine from its peak,
    // fast 36-semitone drop): the pre-clip signal is asymmetric and carries DC. The clipper
    // (tanh times outGain) is the last stage, so the output never exceeds outGain. With the
    // blocker after the clipper (the order before D-155) the blocker's step response overshoots
    // the ceiling on the squared-off lobes.
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const float drive : {2.0f, 8.0f, 30.0f}) {
            SimpleKickParams p;
            p.drive = drive;
            p.outGain = 0.8f;
            p.decaySec = 1.2;
            p.ampTension = -0.5f; // long body: a slow, square-ish clipped tail
            KickRenderer k;
            k.prepare(sr, 512);
            k.setParams(p);
            k.noteOn(26);
            std::vector<float> x(static_cast<std::size_t>(1.5 * sr));
            k.process(x.data(), x.size());
            INFO("rate " << sr << " drive " << drive << " peak " << km::test::peakAbs(x) << " mean "
                         << km::test::mean(x));
            CHECK(km::test::allFinite(x));
            CHECK(km::test::peakAbs(x) <= p.outGain);
            CHECK(std::abs(km::test::mean(x)) < 2e-3);
        }
    }
}

// =====================================================================================================
// P1-ENG-004: the reference renderer (contract docs/contracts/P1-ENG-004.md, D-255)
//
// Written before the implementation (D-226). The renderer is engine/ReferenceRenderer.h: the voice at
// Reference quality, then the output chain: normaliser gain (out.normalise), playback gain (option),
// true-peak limiter, limiter latency dropped. The tests below pin that chain with an executable
// oracle built from the public blocks, so a wrong order, a missing latency trim or a wrong quality
// cannot hide behind "it is deterministic". Controls (cases whose check is shown to be able to fail)
// are inside each case. Everything is synthetic: the signals come from the voice itself.
// =====================================================================================================

namespace re4 {

using km::dsp::RenderQuality;
using km::engine::ParamValues;
using km::engine::ReferenceRenderer;
using km::engine::RenderOptions;
using km::engine::RenderReport;
using km::engine::RenderRequest;
namespace pid = km::engine::pid;

// ---------------------------------------------------------------- preset descriptions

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
using KVs = std::vector<KV>;

/// a with the values of b: a key of both takes b's, as the loader does, and stands once (D-551).
KVs cat(KVs a, const KVs& b) {
    for (const KV& x : b) {
        const auto known = std::find_if(a.begin(), a.end(), [&](const KV& y) { return y.key == x.key; });
        if (known != a.end()) known->value = x.value;
        else a.push_back(x);
    }
    return a;
}

std::string presetJson(const KVs& params) {
    std::string s = R"({"format":"kicksmachine.preset","schema_version":2,"params":{)";
    for (std::size_t i = 0; i < params.size(); ++i) {
        if (i) s += ",";
        s += "\"" + params[i].key + "\":" + params[i].value;
    }
    return s + "}}";
}

ParamValues valuesOf(const KVs& params) {
    km::engine::Preset p;
    const auto r = km::engine::loadPreset(presetJson(params), p);
    INFO("loadPreset: " << r.error);
    REQUIRE(r.ok);
    // An unknown key or a bad choice name would be ignored with a warning and leave the test
    // checking the default sound: refuse that here.
    std::string all;
    for (const auto& w : r.warnings) all += w + "; ";
    INFO("loadPreset warnings: " << all);
    REQUIRE(r.warnings.empty());
    return p.values;
}

KVs shaper(const char* g, const char* route, int position, double driveDb, const char* type) {
    const std::string k = g;
    return {on(k + ".enabled"), str(k + ".route", route), num(k + ".position", position), str(k + ".type", type),
            num(k + ".drive", driveDb)};
}
KVs bell(int n, const char* route, int position, double freq, double gainDb) {
    char k[8];
    std::snprintf(k, sizeof k, "eq%02d", n);
    const std::string key = k;
    return {on(key + ".enabled"), str(key + ".route", route), num(key + ".position", position),
            str(key + ".type", "bell"), num(key + ".freq", freq), num(key + ".gain", gainDb)};
}
KVs effect(const char* key, const char* route, int position) {
    const std::string k = key;
    return {on(k + ".enabled"), str(k + ".route", route), num(k + ".position", position)};
}

struct NamedPreset {
    std::string name;
    KVs kv;
};

/// The presets of the grids. `length` shortens voice.length so a grid stays fast; the default
/// kick (2 s) is rendered whole in the acceptance and golden cases.
std::vector<NamedPreset> grid(double length) {
    const KV len = num("voice.length", length);
    std::vector<NamedPreset> v;
    v.push_back({"default", {len}});
    v.push_back({"shaped", cat({len}, cat(shaper("shpA", "tok", 0, 12.0, "tanh"),
                                       cat(bell(1, "punch", 5, 90.0, 6.0), shaper("shpB", "bus", 0, 6.0, "hard"))))});
    v.push_back({"reverb", {len, on("tok.enabled"), on("revB.enabled"), str("revB.route", "bus"), num("revB.decay", 1.2),
                            num("revB.mix", 0.4)}});
    v.push_back({"repitch retrigger", {len, on("punch.repitch"), on("tail.repitch"), on("retrig.enabled"),
                                       num("retrig.count", 3), num("retrig.offsetBeats", 0.25)}});
    v.push_back({"noise tick", {len, on("tick.enabled"), on("noise.enabled"), on("rumble.enabled"), num("busClip.drive", 18.0)}});
    KVs heavy{len, on("tok.enabled"), on("tick.enabled"), on("noise.enabled"), on("rumble.enabled"), on("punch.repitch"),
              on("retrig.enabled"), num("retrig.count", 2), num("retrig.offsetBeats", 0.5)};
    heavy = cat(heavy, shaper("shpA", "tok", 0, 18.0, "diode"));
    heavy = cat(heavy, shaper("shpB", "punch", 0, 12.0, "overdrive"));
    heavy = cat(heavy, shaper("shpC", "bus", 0, 12.0, "tanh"));
    heavy = cat(heavy, bell(1, "punch", 5, 80.0, 6.0));
    heavy = cat(heavy, bell(2, "bus", 5, 3000.0, -4.0));
    heavy = cat(heavy, effect("flanger", "tail", 3));
    heavy = cat(heavy, effect("phaser", "rumble", 3));
    heavy = cat(heavy, effect("revA", "bus", 7));
    heavy.push_back(num("revA.mix", 0.3));
    v.push_back({"heavy", heavy});
    // The same presets with the normaliser on, at targets from a cut to a boost.
    const double targets[] = {-24.0, -16.0, -12.0, -9.0, -22.0, -8.0};
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) {
        v.push_back({v[i].name + " normalised", cat(v[i].kv, {on("out.normalise"), num("out.targetLufs", targets[i])})});
    }
    return v;
}

struct Combo {
    int note, velocity;
    double sampleRate, bpm;
};
constexpr std::array<Combo, 4> kCombos{{{41, 127, 48000.0, 150.0}, {30, 64, 44100.0, 160.0}, {53, 1, 96000.0, 140.0}, {36, 100, 192000.0, 175.0}}};

// ---------------------------------------------------------------- running the renderer

struct Got {
    bool ok = false;
    std::vector<float> x;
    RenderReport r;
};

Got renderWith(ReferenceRenderer& rr, const ParamValues& v, const Combo& c, const RenderOptions& o = {}) {
    Got g;
    g.ok = rr.render(v, RenderRequest{c.note, c.velocity, c.bpm, c.sampleRate}, g.x, &g.r, o);
    return g;
}
Got renderFresh(const ParamValues& v, const Combo& c, const RenderOptions& o = {}) {
    ReferenceRenderer rr;
    return renderWith(rr, v, c, o);
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}
bool sameBits(const Got& a, const Got& b) { return a.ok == b.ok && a.r == b.r && sameBits(a.x, b.x); }

std::size_t firstDifference(const std::vector<float>& a, const std::vector<float>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
        if (std::memcmp(&a[i], &b[i], sizeof(float)) != 0) return i;
    return n;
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

// ---------------------------------------------------------------- independent meters

/// True peak in dBTP by the 4x meter the limiter is specified against (81 taps, kicklab's).
double truePeakDb4x(const std::vector<float>& x, double sr) {
    km::dsp::TruePeakMeter m;
    m.prepare(sr, 4096);
    for (std::size_t i = 0; i < x.size(); i += 4096) m.process(x.data() + i, std::min<std::size_t>(4096, x.size() - i));
    return m.peakDb();
}

/// A second opinion that shares no code with the limiter: 8x windowed sinc (Hann, 64 taps), upper
/// bound on the 4x reading for kick-like content within a fraction of a dB.
double truePeakDb8x(const std::vector<float>& x) {
    constexpr int kUp = 8, kHalf = 32;
    static const std::array<std::array<double, 2 * kHalf>, kUp> table = [] {
        std::array<std::array<double, 2 * kHalf>, kUp> t{};
        for (int p = 1; p < kUp; ++p)
            for (int k = -kHalf + 1; k <= kHalf; ++k) {
                const double d = static_cast<double>(k) - static_cast<double>(p) / kUp; // sample k, point between 0 and 1
                const double s = std::sin(std::numbers::pi * d) / (std::numbers::pi * d);
                const double w = 0.5 + 0.5 * std::cos(std::numbers::pi * d / kHalf);
                t[static_cast<std::size_t>(p)][static_cast<std::size_t>(k + kHalf - 1)] = s * w;
            }
        return t;
    }();
    double peak = 0.0;
    for (const float v : x) peak = std::max(peak, static_cast<double>(std::abs(v)));
    const auto n = static_cast<std::ptrdiff_t>(x.size());
    for (std::ptrdiff_t i = 0; i < n; ++i)
        for (int p = 1; p < kUp; ++p) {
            double acc = 0.0;
            for (int k = -kHalf + 1; k <= kHalf; ++k) {
                const auto j = i + k;
                if (j >= 0 && j < n) acc += static_cast<double>(x[static_cast<std::size_t>(j)]) *
                                            table[static_cast<std::size_t>(p)][static_cast<std::size_t>(k + kHalf - 1)];
            }
            peak = std::max(peak, std::abs(acc));
        }
    return peak > 0.0 ? 20.0 * std::log10(peak) : -150.0;
}

double shortTermLufs(const std::vector<float>& x, double sr) {
    km::dsp::LoudnessMeter m;
    m.prepare(sr, 4096);
    for (std::size_t i = 0; i < x.size(); i += 4096) m.process(x.data() + i, std::min<std::size_t>(4096, x.size() - i));
    return m.shortTermMaxLufs();
}

// ---------------------------------------------------------------- the executable oracle (contract section 2)

struct Oracle {
    std::vector<float> x;
    double measuredLufs = km::dsp::LoudnessMeter::kFloorLufs, gainDb = 0.0, reductionDb = 0.0;
    int dcPasses = 0; ///< D-265 DC passes kept
};

/// The chain of the contract written out with the public blocks, from the voice at `quality`.
/// `length` is the kick length the renderer reported (tested separately against voice.length).
/// D-265: the zero-phase subsonic removal runs on the timbre before the gains (`subsonic` false
/// leaves it out: with `limit` false too that is the bare voice). Where the limiter reduces gain and
/// the D-260 reading of its output (dsp::WindowedDc) is at least 2.5e-4, up to 3 passes remove that
/// reading and run the limiter again from reset (one more latency trim each); a pass that does not
/// lower the reading is undone and ends the passes.
/// `limiterFirst` swaps the gain and the limiter (a deliberately wrong order, for the controls);
/// `limit` false leaves the limiter out; `trim` false leaves its latency in.
Oracle oracle(const ParamValues& v, const Combo& c, std::int64_t length, double ceilingDb, bool applyPlayback,
              RenderQuality quality = RenderQuality::Reference, bool limiterFirst = false, bool limit = true,
              bool trim = true, bool subsonicStage = true) {
    using namespace km::engine;
    Oracle o;
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(c.sampleRate, 512, quality);
    voice->setParams(v);
    voice->setTempo(c.bpm);
    voice->noteOn(c.note, c.velocity);
    km::dsp::TruePeakLimiter lim;
    lim.prepare(c.sampleRate, 512);
    lim.reset();
    lim.setCeilingDb(ceilingDb);
    const int lat = lim.latencySamples();
    const auto n = static_cast<std::size_t>(length);
    constexpr int kDcPasses = 3;
    std::vector<float> w(n + (1 + kDcPasses) * static_cast<std::size_t>(lat), 0.0f);
    for (std::size_t i = 0; i < w.size(); i += 512) voice->processTimbre(w.data() + i, std::min<std::size_t>(512, w.size() - i));
    const double endFade = std::max(1.0, KickVoice::kEndFadeSeconds * c.sampleRate);
    km::dsp::ZeroPhaseSubsonic subsonic;
    subsonic.prepare(c.sampleRate, n);
    if (subsonicStage) subsonic.process(w.data(), n, n, endFade);
    std::size_t limiterLatency = static_cast<std::size_t>(lat);
    auto gainStage = [&] {
        if (v.getBool(pid::fx(pid::Fx::Output, pid::kFxEnabled))) {
            km::dsp::LoudnessNormaliser norm;
            norm.prepare(c.sampleRate, 512);
            norm.reset();
            norm.setTargetLufs(v.get(pid::fx(pid::Fx::Output, 2)));
            for (std::size_t i = 0; i < n; i += 512) norm.analyse(w.data() + i, std::min<std::size_t>(512, n - i));
            o.measuredLufs = norm.measuredLufs();
            o.gainDb = norm.gainDb();
            norm.process(w.data(), w.size());
        }
        if (applyPlayback) {
            const float g = voice->playbackGain();
            for (auto& s : w) s *= g;
        }
    };
    auto limitStage = [&] {
        if (!limit) return;
        for (std::size_t i = 0; i < w.size(); i += 512) lim.process(w.data() + i, std::min<std::size_t>(512, w.size() - i));
        double reduction = lim.maxGainReductionDb();
        if (reduction > 0.0) {
            double dc = km::dsp::WindowedDc::read(w.data() + limiterLatency, n, c.sampleRate);
            for (int pass = 0; pass < kDcPasses && std::abs(dc) >= 2.5e-4; ++pass) {
                const std::vector<float> before(w.begin() + static_cast<std::ptrdiff_t>(limiterLatency),
                                                w.begin() + static_cast<std::ptrdiff_t>(limiterLatency + n));
                km::dsp::WindowedDc::remove(w.data() + limiterLatency, n, c.sampleRate, endFade, dc);
                lim.reset();
                lim.setCeilingDb(ceilingDb);
                for (std::size_t i = limiterLatency; i < w.size(); i += 512) lim.process(w.data() + i, std::min<std::size_t>(512, w.size() - i));
                const double next = km::dsp::WindowedDc::read(w.data() + limiterLatency + static_cast<std::size_t>(lat), n, c.sampleRate);
                if (!(std::abs(next) < std::abs(dc))) {
                    std::copy(before.begin(), before.end(), w.begin() + static_cast<std::ptrdiff_t>(limiterLatency));
                    break;
                }
                reduction = std::max(reduction, lim.maxGainReductionDb());
                limiterLatency += static_cast<std::size_t>(lat);
                ++o.dcPasses;
                dc = next;
            }
        }
        o.reductionDb = std::min(reduction, RenderReport::kMaxReportedReductionDb);
    };
    if (limiterFirst) {
        limitStage();
        gainStage();
    } else {
        gainStage();
        limitStage();
    }
    const std::size_t skip = trim && limit ? limiterLatency : 0u;
    o.x.assign(w.begin() + static_cast<std::ptrdiff_t>(skip), w.begin() + static_cast<std::ptrdiff_t>(skip + n));
    return o;
}

} // namespace re4

// ---- determinism and block-size independence (the two acceptance texts of the feature) ----

TEST_CASE("two runs are bit-identical", "[p1-eng-004][fast][determinism]") {
    using namespace re4;
    const auto presets = grid(0.5);
    std::size_t renders = 0;
    for (std::size_t i = 0; i < presets.size(); ++i) {
        const ParamValues v = valuesOf(presets[i].kv);
        for (std::size_t k = 0; k < 2; ++k) {
            const Combo& c = kCombos[(i + k) % kCombos.size()];
            INFO("preset " << presets[i].name << " note " << c.note << " velocity " << c.velocity << " rate " << c.sampleRate);
            const Got a = renderFresh(v, c);
            const Got b = renderFresh(v, c);
            REQUIRE(a.ok);
            REQUIRE(b.ok);
            REQUIRE(!a.x.empty());
            CHECK(km::test::allFinite(a.x));
            CHECK(km::test::peakAbs(a.x) > 1e-3f); // a kick, not silence: the equality below is not vacuous
            CHECK(sameBits(a, b));
            if (!sameBits(a, b)) CHECK(firstDifference(a.x, b.x) == a.x.size());
            // Playback gain and a non-default ceiling are inputs of the same function.
            RenderOptions o;
            o.applyPlaybackGain = true;
            o.ceilingDb = -3.0;
            CHECK(sameBits(renderFresh(v, c, o), renderFresh(v, c, o)));
            ++renders;
        }
    }
    CHECK(renders == presets.size() * 2);

    // Controls: the comparison can fail. Another note, a one-ulp edit and a changed report all differ.
    const ParamValues v = valuesOf(grid(0.5)[0].kv);
    const Got base = renderFresh(v, kCombos[0]);
    Combo other = kCombos[0];
    other.note += 1;
    CHECK(!sameBits(base, renderFresh(v, other)));
    Got edited = base;
    REQUIRE(!edited.x.empty());
    edited.x[edited.x.size() / 2] = std::nextafter(edited.x[edited.x.size() / 2], 2.0f);
    CHECK(!sameBits(base, edited));
    Got other2 = base;
    other2.r.normaliserGainDb += 1e-12;
    CHECK(!sameBits(base, other2)); // the report is part of the product
}

TEST_CASE("Rendering with host blocks of 32 and 1024 yields bit-identical output", "[p1-eng-004][fast][determinism][blocks]") {
    using namespace re4;
    // The whole default kick (2 s) and the heavy graph (1 s), normaliser off and on.
    const auto presets = grid(2.0);
    for (const std::size_t idx : {std::size_t{0}, std::size_t{5}, std::size_t{6}, std::size_t{11}}) {
        const ParamValues v = valuesOf(presets[idx].kv);
        INFO("preset " << presets[idx].name);
        RenderOptions a, b;
        a.blockSize = 32;
        b.blockSize = 1024;
        const Got x = renderFresh(v, kCombos[0], a);
        const Got y = renderFresh(v, kCombos[0], b);
        REQUIRE(x.ok);
        REQUIRE(y.ok);
        CHECK(x.x.size() == 96000);
        CHECK(sameBits(x, y));
        if (!sameBits(x, y)) CHECK(firstDifference(x.x, y.x) == x.x.size());
    }
}

TEST_CASE("host blocks of 1, 7, 32, 33, 64, 509, 1024 and 4096 are all bit-identical", "[p1-eng-004][fast][determinism][blocks]") {
    using namespace re4;
    const auto presets = grid(0.4);
    const std::array<std::size_t, 8> blocks{1, 7, 32, 33, 64, 509, 1024, 4096};
    for (std::size_t i = 0; i < presets.size(); i += 2) {
        const ParamValues v = valuesOf(presets[i].kv);
        const Combo& c = kCombos[i % 3]; // 44.1, 48 and 96 kHz (block 1 at 192 kHz is the slow one)
        INFO("preset " << presets[i].name << " rate " << c.sampleRate);
        RenderOptions o0;
        o0.blockSize = 512;
        const Got ref = renderFresh(v, c, o0);
        REQUIRE(ref.ok);
        for (const std::size_t b : blocks) {
            INFO("block " << b);
            RenderOptions o;
            o.blockSize = b;
            const Got g = renderFresh(v, c, o);
            CHECK(sameBits(g, ref));
        }
        o0.blockSize = 0; // 0 takes the default
        CHECK(sameBits(renderFresh(v, c, o0), ref));
    }
    // Control: a block-dependent latency or chunk edge would show. The same render shifted by one
    // sample, or with one sample changed at a 32-sample edge, is not equal to itself.
    const ParamValues v = valuesOf(presets[0].kv);
    const Got ref = renderFresh(v, kCombos[1]);
    std::vector<float> shifted(ref.x.begin() + 1, ref.x.end());
    shifted.push_back(0.0f);
    CHECK(!sameBits(shifted, ref.x));
    std::vector<float> edge = ref.x;
    edge[32 * 40] = std::nextafter(edge[32 * 40], 2.0f);
    CHECK(!sameBits(edge, ref.x));
}

TEST_CASE("a reused renderer equals a fresh one", "[p1-eng-004][fast][determinism][reuse]") {
    using namespace re4;
    const auto presets = grid(0.5);
    struct Step {
        std::size_t preset;
        std::size_t combo;
        double ceiling;
        bool gain;
        std::size_t block;
    };
    // Heavy, then default at another rate, then a hot kick at a deep ceiling, then the same kick at
    // the default ceiling (the ceiling is set once per render: nothing of the -12 dB render may
    // survive), a reverb after a retrigger kick, the very first one again, and a block size change.
    const std::vector<Step> steps{{5, 0, -0.1, false, 512}, {0, 1, -0.1, false, 512}, {4, 0, -12.0, true, 512},
                                  {4, 0, -0.1, true, 512},  {2, 0, -0.1, false, 33},   {3, 2, -0.1, false, 512},
                                  {5, 0, -0.1, false, 512}, {11, 3, -0.1, false, 1},   {1, 0, -6.0, true, 4096},
                                  {0, 0, -0.1, false, 512}};
    ReferenceRenderer reused;
    for (std::size_t s = 0; s < steps.size(); ++s) {
        const Step& st = steps[s];
        const ParamValues v = valuesOf(presets[st.preset].kv);
        RenderOptions o;
        o.ceilingDb = st.ceiling;
        o.applyPlaybackGain = st.gain;
        o.blockSize = st.block;
        INFO("step " << s << " preset " << presets[st.preset].name << " ceiling " << st.ceiling);
        const Got a = renderWith(reused, v, kCombos[st.combo], o);
        const Got b = renderFresh(v, kCombos[st.combo], o);
        REQUIRE(a.ok);
        CHECK(sameBits(a, b));
        if (!sameBits(a, b)) CHECK(firstDifference(a.x, b.x) == a.x.size());
    }
    // The same render twice in a row on one renderer, and a refused request in between.
    const ParamValues v = valuesOf(presets[5].kv);
    const Got first = renderWith(reused, v, kCombos[0]);
    std::vector<float> junk(10, 1.0f);
    CHECK(!reused.render(v, RenderRequest{41, 127, 150.0, 0.0}, junk));
    CHECK(junk.empty());
    CHECK(sameBits(renderWith(reused, v, kCombos[0]), first));
    // A prepare() of the same rate changes nothing either.
    reused.prepare(48000.0);
    CHECK(sameBits(renderWith(reused, v, kCombos[0]), first));
}

// ---- the chain, pinned by an executable oracle ----

TEST_CASE("the output is the voice at Reference quality through normaliser, playback gain and limiter, latency trimmed",
          "[p1-eng-004][fast][chain]") {
    using namespace re4;
    const auto presets = grid(0.8);
    struct Case {
        std::size_t preset, combo;
        double ceiling;
        bool gain;
    };
    // 0 default; 6 default normalised to -24 (a cut); 11 heavy normalised to -8 (a boost the limiter
    // has to take back); 1 shaped with playback gain and a -3 dB ceiling; 4 noise at 96 kHz with gain;
    // 3 repitch and retrigger at 192 kHz; 9 noise normalised at 44.1 kHz.
    const std::array<Case, 7> cases{{{0, 0, -0.1, false}, {6, 0, -0.1, false}, {11, 0, -0.1, false}, {1, 1, -3.0, true},
                                     {4, 2, -0.1, true}, {3, 3, -0.1, false}, {10, 1, -1.0, false}}};
    for (const Case& cs : cases) {
        const ParamValues v = valuesOf(presets[cs.preset].kv);
        const Combo& c = kCombos[cs.combo];
        INFO("preset " << presets[cs.preset].name << " rate " << c.sampleRate << " ceiling " << cs.ceiling << " gain " << cs.gain);
        RenderOptions o;
        o.ceilingDb = cs.ceiling;
        o.applyPlaybackGain = cs.gain;
        const Got got = renderFresh(v, c, o);
        REQUIRE(got.ok);
        REQUIRE(got.r.lengthSamples == static_cast<std::int64_t>(got.x.size()));
        const Oracle want = oracle(v, c, got.r.lengthSamples, cs.ceiling, cs.gain);
        CHECK(sameBits(got.x, want.x));
        if (!sameBits(got.x, want.x)) CHECK(firstDifference(got.x, want.x) == got.x.size());
        CHECK(got.r.latencySamples > 0);
        CHECK(got.r.ceilingDb == cs.ceiling);
        CHECK(got.r.measuredLufs == want.measuredLufs);
        CHECK(got.r.normaliserGainDb == want.gainDb);
        CHECK(got.r.maxGainReductionDb == want.reductionDb);
        CHECK(got.r.dcPasses == want.dcPasses);
        CHECK(got.r.normalised == v.getBool(pid::fx(pid::Fx::Output, pid::kFxEnabled)));

        // Controls: every part of the chain is needed, so each wrong version differs.
        const Oracle live = oracle(v, c, got.r.lengthSamples, cs.ceiling, cs.gain, RenderQuality::Live);
        CHECK(!sameBits(live.x, got.x)); // Reference quality, not the live renderer
        const Oracle untrimmed = oracle(v, c, got.r.lengthSamples, cs.ceiling, cs.gain, RenderQuality::Reference, false, true, false);
        CHECK(!sameBits(untrimmed.x, got.x)); // the limiter delay is trimmed
        const Oracle noLimit = oracle(v, c, got.r.lengthSamples, cs.ceiling, cs.gain, RenderQuality::Reference, false, false);
        if (want.reductionDb > 0.01) {
            CHECK(!sameBits(noLimit.x, got.x)); // the limiter acted
            const Oracle swapped = oracle(v, c, got.r.lengthSamples, cs.ceiling, cs.gain, RenderQuality::Reference, true);
            if (got.r.normalised && want.gainDb > 3.0) CHECK(!sameBits(swapped.x, got.x)); // gain before limiter, not after
        }
    }
    // The boost case really exercised the limiter and the cut case did not.
    {
        RenderOptions o;
        const Got boost = renderFresh(valuesOf(presets[11].kv), kCombos[0], o);
        const Got cut = renderFresh(valuesOf(presets[6].kv), kCombos[0], o);
        CHECK(boost.r.normaliserGainDb > 3.0);
        CHECK(boost.r.maxGainReductionDb > 1.0);
        CHECK(cut.r.normaliserGainDb < -1.0);
        CHECK(cut.r.maxGainReductionDb < 0.5);
    }
}

TEST_CASE("the onset is on sample 0 with the limiter latency trimmed", "[p1-eng-004][fast][latency]") {
    using namespace re4;
    // An impulse-like kick: tok only, a 3 ms envelope, quiet enough that the limiter stays at unity.
    KVs click;
    for (const char* l : {"tok", "tick", "punch", "tail", "rumble", "noise"}) click.push_back(on(std::string(l) + ".enabled", std::string(l) == "tok"));
    click = cat(click, {num("tok.ampDecay", 3.0), num("tok.ampAttack", 0.0), num("busClip.ceiling", -6.0), num("voice.length", 0.25)});
    const ParamValues v = valuesOf(click);
    auto onset = [](const std::vector<float>& x) -> std::size_t {
        const float peak = km::test::peakAbs(x);
        for (std::size_t i = 0; i < x.size(); ++i)
            if (std::abs(x[i]) > 0.05f * peak) return i;
        return x.size();
    };
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
        for (const int note : {30, 41, 60}) {
            const Combo c{note, 127, sr, 150.0};
            INFO("rate " << sr << " note " << note);
            const Got got = renderFresh(v, c);
            REQUIRE(got.ok);
            REQUIRE(km::test::peakAbs(got.x) > 0.05f);
            CHECK(got.r.maxGainReductionDb == 0.0); // precondition: the limiter is at unity here
            // The renderer's onset equals the voice's own (which compensates its clipper latency).
            const Oracle bare = oracle(v, c, got.r.lengthSamples, -0.1, false, RenderQuality::Reference, false, false, true, false);
            CHECK(onset(got.x) == onset(bare.x));
            CHECK(onset(got.x) <= 1);
            // At unity the limiter is a pure delay: after the trim the output is the voice after the
            // zero-phase subsonic stage (D-265), bit for bit.
            const Oracle unlimited = oracle(v, c, got.r.lengthSamples, -0.1, false, RenderQuality::Reference, false, false);
            CHECK(sameBits(got.x, unlimited.x));
            // Against the real voice (processTimbre): sample 0 and the last sample are its bits, and
            // the first 1 ms moves by at most 1e-4 (the stage's onset ramp; 2.6e-5 measured, D-265).
            REQUIRE(got.x.size() == bare.x.size());
            CHECK(std::memcmp(&got.x.front(), &bare.x.front(), sizeof(float)) == 0);
            CHECK(std::memcmp(&got.x.back(), &bare.x.back(), sizeof(float)) == 0);
            double firstMs = 0.0;
            for (std::size_t i = 0; i < static_cast<std::size_t>(0.001 * sr); ++i)
                firstMs = std::max(firstMs, static_cast<double>(std::abs(got.x[i] - bare.x[i])));
            CHECK(firstMs <= 1e-4);
            // Control: untrimmed, the onset sits `latencySamples()` later.
            const Oracle late = oracle(v, c, got.r.lengthSamples, -0.1, false, RenderQuality::Reference, false, true, false);
            CHECK(onset(late.x) == onset(got.x) + static_cast<std::size_t>(got.r.latencySamples));
            km::dsp::TruePeakLimiter lim;
            lim.prepare(sr, 512);
            CHECK(got.r.latencySamples == lim.latencySamples()); // the limiter's own figure, not a constant
        }
    // The same holds with the limiter working hard (a boosted kick): the onset does not move.
    RenderOptions hot;
    hot.applyPlaybackGain = true;
    KVs loud = click;
    loud = cat(loud, {num("master.gain", 12.0), num("busClip.ceiling", 0.0), num("busClip.drive", 24.0)});
    const Got g = renderFresh(valuesOf(loud), kCombos[0], hot);
    REQUIRE(g.ok);
    CHECK(g.r.maxGainReductionDb > 1.0);
    CHECK(onset(g.x) <= 1);
}

TEST_CASE("the output true peak is at most the ceiling plus 0.001 dB on the 4x meter", "[p1-eng-004][fast][truepeak]") {
    using namespace re4;
    // A hot kick: drive into a 0 dB bus ceiling and +12 dB master gain applied, so the unlimited
    // render is far over any ceiling.
    const KVs hotBase{num("voice.length", 0.6), num("busClip.drive", 30.0), num("busClip.ceiling", 0.0), num("master.gain", 12.0),
                      on("tok.enabled"), on("tick.enabled"), on("noise.enabled")};
    const KVs hotShaped = cat(hotBase, cat(shaper("shpA", "tok", 0, 24.0, "hard"), shaper("shpB", "bus", 0, 12.0, "tanh")));
    for (const KVs* preset : {&hotBase, &hotShaped}) {
        const ParamValues v = valuesOf(*preset);
        for (const std::size_t ci : {std::size_t{0}, std::size_t{1}, std::size_t{3}})
            for (const double ceiling : {0.0, -0.1, -1.0, -6.0, -12.0}) {
                const Combo& c = kCombos[ci];
                INFO("rate " << c.sampleRate << " ceiling " << ceiling << (preset == &hotBase ? " plain" : " shaped"));
                RenderOptions o;
                o.ceilingDb = ceiling;
                o.applyPlaybackGain = true;
                const Got got = renderFresh(v, c, o);
                REQUIRE(got.ok);
                const double tp = truePeakDb4x(got.x, c.sampleRate);
                CHECK(tp <= ceiling + 0.001);
                CHECK(tp >= ceiling - 1.5);                // limited, not squashed
                CHECK(truePeakDb8x(got.x) <= ceiling + 0.3); // second opinion, no shared code
                CHECK(km::test::allFinite(got.x));
                // Control: without the limiter the same kick is well over this ceiling.
                const Oracle bare = oracle(v, c, got.r.lengthSamples, ceiling, true, RenderQuality::Reference, false, false, true, false);
                CHECK(truePeakDb4x(bare.x, c.sampleRate) > ceiling + 2.0);
                CHECK(got.r.maxGainReductionDb > 2.0);
            }
    }
    // The cacheable product (no playback gain) is limited too.
    const Got cache = renderFresh(valuesOf(hotShaped), kCombos[0]);
    CHECK(truePeakDb4x(cache.x, 48000.0) <= -0.1 + 0.001);
    // Ceilings outside the limiter's range clamp; NaN takes the default; the report says what was used.
    struct Odd {
        double in, used;
    };
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const Odd& od : {Odd{3.0, 0.0}, Odd{-30.0, -12.0}, Odd{nan, -0.1}, Odd{std::numeric_limits<double>::infinity(), 0.0},
                          Odd{-std::numeric_limits<double>::infinity(), -12.0}}) {
        RenderOptions o;
        o.ceilingDb = od.in;
        o.applyPlaybackGain = true;
        const Got got = renderFresh(valuesOf(hotShaped), kCombos[0], o);
        INFO("ceiling " << od.in);
        CHECK(got.r.ceilingDb == od.used);
        CHECK(truePeakDb4x(got.x, 48000.0) <= od.used + 0.001);
    }
}

TEST_CASE("the loudness normaliser reaches the target within 0.1 LU and the limiter only ever takes level away",
          "[p1-eng-004][fast][loudness]") {
    using namespace re4;
    const ParamValues plain = valuesOf({num("voice.length", 2.0)});
    const double sr = 48000.0;
    const Got off = renderFresh(plain, kCombos[0]);
    REQUIRE(off.ok);
    const double l0 = shortTermLufs(off.x, sr);
    INFO("default kick reads " << l0 << " LUFS");
    CHECK(!off.r.normalised);
    CHECK(off.r.normaliserGainDb == 0.0);
    CHECK(off.r.measuredLufs == km::dsp::LoudnessMeter::kFloorLufs);

    // A cut: the limiter is not involved, the output reads the target.
    const double cutTarget = std::max(-30.0, std::floor(l0) - 6.0);
    // A quiet kick (bus ceiling -18 dB) and a loud one reach the same target (boost for the quiet one).
    const KVs quiet{num("voice.length", 2.0), num("busClip.ceiling", -18.0)};
    for (const double target : {cutTarget, -24.0, -20.0}) {
        for (const KVs& base : {KVs{num("voice.length", 2.0)}, quiet}) {
            for (const std::size_t ci : {std::size_t{0}, std::size_t{1}, std::size_t{2}}) {
                const Combo& c = kCombos[ci];
                const ParamValues v = valuesOf(cat(base, {on("out.normalise"), num("out.targetLufs", target)}));
                const Got got = renderFresh(v, c);
                REQUIRE(got.ok);
                INFO("target " << target << " rate " << c.sampleRate << " ceiling bus " << base.size() << " measured " << got.r.measuredLufs
                               << " gain " << got.r.normaliserGainDb << " reduction " << got.r.maxGainReductionDb);
                CHECK(got.r.normalised);
                CHECK(got.r.maxGainReductionDb < 0.05); // precondition: the limiter did not take level away
                const double out = shortTermLufs(got.x, c.sampleRate);
                CHECK(std::abs(out - target) <= 0.1);
                CHECK(std::abs(got.r.measuredLufs + got.r.normaliserGainDb - target) <= 0.001);
            }
        }
    }
    // Two different-level kicks reach the same loudness (the feature's reason to exist).
    {
        const double target = -22.0;
        const Got a = renderFresh(valuesOf(cat({num("voice.length", 2.0)}, {on("out.normalise"), num("out.targetLufs", target)})), kCombos[0]);
        const Got b = renderFresh(valuesOf(cat(quiet, {on("out.normalise"), num("out.targetLufs", target)})), kCombos[0]);
        CHECK(std::abs(shortTermLufs(a.x, sr) - shortTermLufs(b.x, sr)) <= 0.1);
        const Got qa = renderFresh(valuesOf(quiet), kCombos[0]);
        CHECK(shortTermLufs(off.x, sr) - shortTermLufs(qa.x, sr) > 10.0); // control: they differ by themselves
    }
    // A boost the limiter cannot deliver: never louder than the target, never quieter than the
    // target minus the limiter's own reduction, the true peak at the ceiling.
    {
        const double target = -8.0;
        const Got got = renderFresh(valuesOf(cat({num("voice.length", 2.0)}, {on("out.normalise"), num("out.targetLufs", target)})), kCombos[0]);
        const double out = shortTermLufs(got.x, sr);
        INFO("boost: out " << out << " reduction " << got.r.maxGainReductionDb);
        CHECK(got.r.normaliserGainDb > 3.0);
        CHECK(got.r.maxGainReductionDb > 1.0);
        CHECK(out <= target + 0.1);
        CHECK(out >= target - got.r.maxGainReductionDb - 0.1);
        CHECK(truePeakDb4x(got.x, sr) <= -0.1 + 0.001);
    }
    // Silence and near silence are not boosted into noise (the normaliser's floor, D-252).
    {
        const KVs mute{num("voice.length", 0.5), on("out.normalise"), num("out.targetLufs", -8.0), num("master.gain", -48.0),
                       on("tok.enabled", false), on("punch.enabled", false), on("tail.enabled", false), on("tick.enabled", false),
                       on("rumble.enabled", false), on("noise.enabled", false)};
        const Got got = renderFresh(valuesOf(mute), kCombos[0]);
        REQUIRE(got.ok);
        CHECK(got.r.normaliserGainDb == 0.0);
        CHECK(km::test::peakAbs(got.x) == 0.0f);
    }
}

TEST_CASE("kick length: voice.length, held layers and retrigger hits, tails are not cut", "[p1-eng-004][fast][length]") {
    using namespace re4;
    // voice.length gives the length, to the sample, at every rate.
    for (const double len : {0.25, 1.0, 3.7})
        for (const double sr : {44100.0, 48000.0, 96000.0}) {
            const Combo c{41, 127, sr, 150.0};
            const Got got = renderFresh(valuesOf({num("voice.length", len)}), c);
            INFO("length " << len << " rate " << sr);
            REQUIRE(got.ok);
            const auto want = static_cast<std::size_t>(std::llround(len * sr));
            CHECK(got.x.size() == want);
            CHECK(got.r.lengthSamples == static_cast<std::int64_t>(want));
            // The voice's own end fade ends the kick: the last sample is nearly zero.
            CHECK(std::abs(got.x.back()) < 0.02f * km::test::peakAbs(got.x));
        }
    // A tail that is still ringing at 3 s survives the limiter and the trim: it equals the voice's.
    {
        const ParamValues v = valuesOf({num("voice.length", 4.0), num("tail.ampDecay", 3000.0), num("tail.ampTension", 0.0), num("tok.level", -60.0)});
        const Combo c = kCombos[0];
        const Got got = renderFresh(v, c);
        const Oracle bare = oracle(v, c, got.r.lengthSamples, -0.1, false, RenderQuality::Reference, false, false, true, false);
        REQUIRE(got.x.size() == 192000);
        auto rms = [](const std::vector<float>& x, std::size_t a, std::size_t b) {
            double s = 0.0;
            for (std::size_t i = a; i < b; ++i) s += static_cast<double>(x[i]) * x[i];
            return std::sqrt(s / static_cast<double>(b - a));
        };
        const double late = rms(got.x, 120000, 144000); // 2.5 s to 3.0 s
        CHECK(late > 1e-3);
        CHECK(std::abs(20.0 * std::log10(late / rms(bare.x, 120000, 144000))) < 0.05);
        // Control: a 2 s kick of the same sound ends before that window.
        const Got shortOne = renderFresh(valuesOf({num("voice.length", 2.0), num("tail.ampDecay", 3000.0), num("tail.ampTension", 0.0), num("tok.level", -60.0)}), c);
        CHECK(shortOne.x.size() == 96000);
    }
    // Held layers given in beats and retrigger hits stretch the kick beyond voice.length (the voice's
    // own rule), the same length at every host block size; at 60 BPM a beat is one second.
    {
        const KVs held{num("voice.length", 0.5), str("tail.lengthMode", "beats"), num("tail.ampHoldBeats", 3.0), num("tail.ampDecay", 400.0)};
        const Combo slow{41, 127, 48000.0, 60.0};
        const Combo fast{41, 127, 48000.0, 120.0};
        const Got a = renderFresh(valuesOf(held), slow);
        const Got b = renderFresh(valuesOf(held), fast);
        REQUIRE(a.ok);
        CHECK(a.x.size() >= static_cast<std::size_t>(3.0 * 48000.0));
        CHECK(b.x.size() >= static_cast<std::size_t>(1.5 * 48000.0));
        CHECK(a.x.size() > b.x.size() + 40000);
        CHECK(a.r.lengthSamples == static_cast<std::int64_t>(a.x.size()));
        REQUIRE(a.x.size() > 132000); // the window below must exist (a crash is not a failure message)
        // The hold is audible at 2.5 s (the tail layer is held at full level).
        double late = 0.0;
        for (std::size_t i = 120000; i < 132000; ++i) late = std::max(late, static_cast<double>(std::abs(a.x[i])));
        CHECK(late > 1e-2);
        RenderOptions o;
        o.blockSize = 1000;
        CHECK(sameBits(a, renderFresh(valuesOf(held), slow, o)));
        const KVs hits{num("voice.length", 0.5), on("retrig.enabled"), num("retrig.count", 3), num("retrig.offsetBeats", 1.0)};
        const Got h = renderFresh(valuesOf(hits), slow);
        CHECK(h.x.size() >= static_cast<std::size_t>(3.0 * 48000.0)); // the third hit starts at 3 s
    }
}

TEST_CASE("every supported rate renders; a rate outside 44.1 kHz to 384 kHz is refused", "[p1-eng-004][fast][rates]") {
    using namespace re4;
    // D-257: the voice's domain. Its DC blocker is asserted for 44.1 kHz and up and the limiter's
    // latency is over 2 ms below it; lower host rates are the plugin's business (resample or refuse).
    const ParamValues v = valuesOf({num("voice.length", 0.5)});
    for (const double sr : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 384000.0}) {
        const Got got = renderFresh(v, Combo{41, 127, sr, 150.0});
        INFO("rate " << sr);
        REQUIRE(got.ok);
        CHECK(got.x.size() == static_cast<std::size_t>(std::llround(0.5 * sr)));
        CHECK(km::test::allFinite(got.x));
        CHECK(km::test::peakAbs(got.x) > 0.05f);
        CHECK(truePeakDb4x(got.x, sr) <= -0.1 + 0.001);
    }
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (const double sr : {nan, inf, -inf, 0.0, -48000.0, 8000.0, 22050.0, 32000.0, 44099.9, 384001.0, 1e12}) {
        ReferenceRenderer rr;
        std::vector<float> out(7, 1.0f);
        RenderReport rep;
        rep.lengthSamples = 99;
        INFO("rate " << sr);
        CHECK(!rr.render(v, RenderRequest{41, 127, 150.0, sr}, out, &rep));
        CHECK(out.empty());
        CHECK(rep == RenderReport{});
        CHECK(rr.render(v, RenderRequest{41, 127, 150.0, 48000.0}, out)); // still usable
        CHECK(out.size() == 24000);
    }
}

TEST_CASE("requests out of range clamp like the voice and extreme parameters give finite, limited output", "[p1-eng-004][fast][robust]") {
    using namespace re4;
    const auto presets = grid(0.5);
    const ParamValues v = valuesOf(presets[3].kv); // repitch and retrigger: tempo matters
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    // Notes 0..127, velocity 1..127, tempo clampBpm (20..999, NaN gives 120).
    CHECK(sameBits(renderFresh(v, Combo{-3, 127, 48000.0, 150.0}), renderFresh(v, Combo{0, 127, 48000.0, 150.0})));
    CHECK(sameBits(renderFresh(v, Combo{300, 127, 48000.0, 150.0}), renderFresh(v, Combo{127, 127, 48000.0, 150.0})));
    CHECK(sameBits(renderFresh(v, Combo{41, 0, 48000.0, 150.0}), renderFresh(v, Combo{41, 1, 48000.0, 150.0})));
    CHECK(sameBits(renderFresh(v, Combo{41, 5000, 48000.0, 150.0}), renderFresh(v, Combo{41, 127, 48000.0, 150.0})));
    CHECK(sameBits(renderFresh(v, Combo{41, 127, 48000.0, nan}), renderFresh(v, Combo{41, 127, 48000.0, 120.0})));
    CHECK(sameBits(renderFresh(v, Combo{41, 127, 48000.0, 3.0}), renderFresh(v, Combo{41, 127, 48000.0, 20.0})));
    CHECK(sameBits(renderFresh(v, Combo{41, 127, 48000.0, inf}), renderFresh(v, Combo{41, 127, 48000.0, 999.0})));
    // Control: those are real inputs, the tempo changes this preset.
    CHECK(!sameBits(renderFresh(v, Combo{41, 127, 48000.0, 90.0}), renderFresh(v, Combo{41, 127, 48000.0, 150.0})));

    // Every parameter at its minimum, its maximum, NaN, inf and 1e30 at once (the setter clamps; the
    // stored values are checked finite first), then the whole registry at random: finite output,
    // inside the ceiling, the same bits at another block size.
    const auto& reg = km::engine::ParamRegistry::instance();
    const float pats[] = {-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(),
                          1e30f, -1e30f};
    std::vector<ParamValues> extremes;
    for (int kind = 0; kind < 7; ++kind) {
        ParamValues e;
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const auto& s = reg[i];
            if (kind == 0) e.setAt(i, s.min);
            else if (kind == 1) e.setAt(i, s.max);
            else e.setAt(i, pats[kind - 2]);
        }
        e.set(km::engine::pid::kVoiceLengthSec, 0.4f);
        extremes.push_back(e);
    }
    for (std::size_t k = 0; k < extremes.size(); ++k) {
        const ParamValues& e = extremes[k];
        for (std::size_t i = 0; i < reg.size(); ++i) REQUIRE(std::isfinite(e.at(i)));
        INFO("extreme pattern " << k);
        for (const double ceiling : {-0.1, -12.0}) {
            RenderOptions o;
            o.ceilingDb = ceiling;
            o.applyPlaybackGain = true;
            const Got got = renderFresh(e, kCombos[0], o);
            REQUIRE(got.ok);
            CHECK(!got.x.empty());
            CHECK(km::test::allFinite(got.x));
            CHECK(truePeakDb4x(got.x, 48000.0) <= ceiling + 0.001);
            CHECK(std::isfinite(got.r.measuredLufs));
            CHECK(std::isfinite(got.r.normaliserGainDb));
            CHECK(std::isfinite(got.r.maxGainReductionDb));
            CHECK(got.r.maxGainReductionDb <= RenderReport::kMaxReportedReductionDb);
            RenderOptions o2 = o;
            o2.blockSize = 77;
            CHECK(sameBits(renderFresh(e, kCombos[0], o2), got));
        }
    }
}

// ---- the report caps the limiter's gain reduction (BLOCKERS P1-DSP-020: +inf after a huge burst) ----

TEST_CASE("the report caps the limiter's gain reduction at 120 dB", "[p1-eng-004][fast][report]") {
    using namespace re4;
    // A legal preset (review of PR #35): the bus clipper off, +12 dB master gain and twelve +30 dB bells
    // at 87.31 Hz on the bus put the limiter's raw reading at about 362 dB (finite, far over the cap).
    KVs kv{num("voice.length", 0.5), on("busClip.enabled", false), num("master.gain", 12.0)};
    for (int i = 1; i <= 12; ++i) {
        char q[16];
        std::snprintf(q, sizeof q, "eq%02d.q", i);
        kv = cat(kv, bell(i, "bus", 5, 87.31, 30.0));
        kv.push_back(num(q, 2.0));
    }
    const ParamValues v = valuesOf(kv);
    RenderOptions o;
    o.applyPlaybackGain = true;
    const Got got = renderFresh(v, Combo{41, 127, 48000.0, 150.0}, o);
    REQUIRE(got.ok);
    INFO("reduction " << got.r.maxGainReductionDb);
    CHECK(got.r.maxGainReductionDb == RenderReport::kMaxReportedReductionDb);
    CHECK(std::isfinite(got.r.maxGainReductionDb));
    CHECK(km::test::allFinite(got.x));
    CHECK(km::test::peakAbs(got.x) > 0.0f); // the kick is there, not a muted buffer
    CHECK(truePeakDb4x(got.x, 48000.0) <= -0.1 + 0.001);
    // Control: the cap is not a constant. A tame kick reports its own small reduction, under the cap.
    const Got tame = renderFresh(valuesOf({num("voice.length", 0.5)}), Combo{41, 127, 48000.0, 150.0});
    CHECK(tame.r.maxGainReductionDb < RenderReport::kMaxReportedReductionDb);
}

// ---- off the audio thread, but no per-render allocation after the first ----

TEST_CASE("after a first render a renderer allocates nothing for an equal or shorter kick at the same rate", "[p1-eng-004][fast][realtime]") {
    using namespace re4;
    if (!km::test::allocCounterActive()) {
        SUCCEED("allocation counter compiled out (sanitiser build)");
        return;
    }
    const auto presets = grid(1.0);
    const ParamValues heavy = valuesOf(presets[5].kv);
    const ParamValues normalised = valuesOf(presets[11].kv);
    const ParamValues plain = valuesOf(grid(0.5)[0].kv);
    ReferenceRenderer rr;
    std::vector<float> out;
    RenderReport rep;
    RenderOptions o;
    // Warm up with the longest and richest kick of the sequence, then touch the lazily built tables.
    REQUIRE(rr.render(heavy, RenderRequest{41, 127, 150.0, 48000.0}, out, &rep, o));
    REQUIRE(rr.render(normalised, RenderRequest{41, 127, 150.0, 48000.0}, out, &rep, o));
    const auto ref = out;
    long before = 0, after = 0;
    bool allOk = true;
    {
        before = km::test::audioThreadAllocations();
        const km::test::AudioThreadScope scope; // no Catch macros inside
        for (int round = 0; round < 3; ++round) {
            o.blockSize = round == 0 ? 32 : 1024;
            allOk = rr.render(heavy, RenderRequest{41 + round, 100, 150.0, 48000.0}, out, &rep, o) && allOk;
            allOk = rr.render(plain, RenderRequest{36, 127, 150.0, 48000.0}, out, &rep, o) && allOk;
            allOk = rr.render(normalised, RenderRequest{41, 127, 150.0, 48000.0}, out, &rep, o) && allOk;
        }
        after = km::test::audioThreadAllocations();
    }
    CHECK(allOk);
    CHECK(after - before == 0);
    CHECK(sameBits(out, ref)); // and the last one is the render it should be
    // Review round 2 of PR #40, finding A: a kick longer than the 2 s reserve that takes a D-265 DC
    // pass, after a render of the same length that takes none, allocates nothing either (the pass
    // keeps a copy of the kick to undo it; that copy grows with the scratch).
    {
        const KVs longKick{num("voice.length", 4.0), on("tok.enabled"), on("tick.enabled", false), on("punch.enabled"),
                           on("tail.enabled", false), on("rumble.enabled", false), on("noise.enabled", false)};
        const ParamValues clean = valuesOf(cat(longKick, {num("tok.ampDecay", 4000.0), num("punch.ampDecay", 4000.0)}));
        const ParamValues dcKick = valuesOf(cat(longKick, {num("tok.ampDecay", 4000.0), num("punch.ampDecay", 4000.0),
                                                           on("shpA.enabled"), str("shpA.route", "punch"), num("shpA.position", 0.0),
                                                           str("shpA.type", "diode"), num("shpA.drive", 30.0), num("shpA.bias", 0.7),
                                                           on("shpB.enabled"), str("shpB.route", "bus"), num("shpB.position", 0.0),
                                                           str("shpB.type", "hard"), num("shpB.drive", 12.0)}));
        ReferenceRenderer fresh;
        RenderOptions lo;
        lo.ceilingDb = -6.0;
        RenderReport cleanRep, dcRep;
        REQUIRE(fresh.render(clean, RenderRequest{24, 127, 150.0, 48000.0}, out, &cleanRep, lo));
        REQUIRE(cleanRep.lengthSamples == 192000);
        REQUIRE(cleanRep.dcPasses == 0);
        long b = 0, a = 0;
        bool ok = true;
        {
            b = km::test::audioThreadAllocations();
            const km::test::AudioThreadScope scope;
            ok = fresh.render(dcKick, RenderRequest{24, 127, 150.0, 48000.0}, out, &dcRep, lo);
            a = km::test::audioThreadAllocations();
        }
        CHECK(ok);
        CHECK(dcRep.lengthSamples == 192000);
        CHECK(dcRep.dcPasses >= 1); // precondition: the pass that keeps a copy ran
        CHECK(a - b == 0);
    }
    // Control: the counter counts (an allocation inside the scope is seen).
    {
        long b = 0, a = 0;
        {
            b = km::test::audioThreadAllocations();
            const km::test::AudioThreadScope scope;
            // The pointer escapes through a volatile store so that the compiler cannot elide the pair
            // (AppleClang 17 removed it, as in test_layer_graph.cpp).
            static std::array<char, 4096>* volatile escape;
            escape = new std::array<char, 4096>;
            (*escape)[0] = 1;
            a = km::test::audioThreadAllocations();
            delete escape;
        }
        CHECK(a - b >= 1);
    }
}

// ---- the golden file for the default preset (hash plus decimated samples, D-152 tolerance) ----

namespace re4 {
struct GoldenCase {
    const char* name;
    std::size_t preset; ///< index in grid(2.0): 0 default, 5 heavy, 6 default normalised to -24
    std::size_t combo;
    bool playbackGain;
    double ceiling;
};
// 48 kHz throughout; the default kick whole (2 s), with playback gain at another note and velocity,
// normalised, and the heavy graph.
constexpr std::array<GoldenCase, 4> kGolden{{{"default", 0, 0, false, -0.1},
                                             {"default velocity 100 note 36 with playback gain", 0, 0, true, -0.1},
                                             {"default normalised to -24 LUFS", 6, 0, false, -0.1},
                                             {"heavy graph, ceiling -1 dBTP", 5, 0, false, -1.0}}};
constexpr std::size_t kGoldenStride = 128;
constexpr float kGoldenTolerance = 5e-4f; ///< libm differences between C libraries (D-152) are 4 orders below
const char* platformTag() {
#if defined(_WIN32)
#define KM_OS "windows"
#elif defined(__APPLE__)
#define KM_OS "macos"
#else
#define KM_OS "linux"
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#define KM_ARCH "arm64"
#else
#define KM_ARCH "x64"
#endif
#if defined(__clang__)
#define KM_CC "clang"
#elif defined(_MSC_VER)
#define KM_CC "msvc"
#else
#define KM_CC "gcc"
#endif
    return KM_OS "-" KM_ARCH "-" KM_CC;
}
Combo goldenCombo(const GoldenCase& g) {
    Combo c = kCombos[g.combo];
    if (g.playbackGain) {
        c.note = 36;
        c.velocity = 100;
    }
    return c;
}
Got goldenRender(const GoldenCase& g) {
    RenderOptions o;
    o.applyPlaybackGain = g.playbackGain;
    o.ceilingDb = g.ceiling;
    return renderFresh(valuesOf(grid(2.0)[g.preset].kv), goldenCombo(g), o);
}
std::string goldenPath() { return std::string(KM_GOLDEN_DIR) + "/reference_renderer_default.json"; }
} // namespace re4

TEST_CASE("regenerate the reference renderer golden file (only with KM_REGEN_REFERENCE_GOLDEN set)", "[p1-eng-004][fast][regen]") {
    const char* path = std::getenv("KM_REGEN_REFERENCE_GOLDEN");
    if (!path) return; // nothing to do in a normal run
    using namespace re4;
    km::engine::json::Value root = km::engine::json::Value::object();
    root.set("description", "ReferenceRenderer output (P1-ENG-004, D-255): FNV-1a 64 of every sample and every 128th sample, 48 kHz, "
                            "cases generated by tests/unit/test_kick_renderer.cpp from the presets in that file.");
    root.set("platform", platformTag());
    km::engine::json::Value cases = km::engine::json::Value::array();
    for (const auto& g : kGolden) {
        const Got x = goldenRender(g);
        km::engine::json::Value e = km::engine::json::Value::object();
        e.set("name", g.name);
        e.set("rate", goldenCombo(g).sampleRate);
        e.set("length", static_cast<double>(x.x.size()));
        e.set("latency", x.r.latencySamples);
        e.set("hash", fnv1a(x.x));
        km::engine::json::Value s = km::engine::json::Value::array();
        for (std::size_t i = 0; i < x.x.size(); i += kGoldenStride) s.push(km::engine::json::Value::fromFloat(x.x[i]));
        e.set("samples", std::move(s));
        cases.push(std::move(e));
    }
    root.set("cases", std::move(cases));
    std::ofstream(path, std::ios::binary) << km::engine::json::write(root) << "\n";
}

TEST_CASE("the reference render of the default preset matches its golden file", "[p1-eng-004][golden][fast]") {
    using namespace re4;
    namespace json = km::engine::json;
    std::ifstream f(goldenPath(), std::ios::binary);
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    json::Value root;
    REQUIRE(json::parse(ss.str(), root).ok);
    const json::Value* cases = root.get("cases");
    REQUIRE(cases);
    REQUIRE(cases->size() == kGolden.size());
    const bool sameBuild = root.get("platform") && root.get("platform")->asString() == platformTag();
    for (std::size_t i = 0; i < kGolden.size(); ++i) {
        const json::Value& e = cases->at(i);
        const Got x = goldenRender(kGolden[i]);
        INFO("golden case " << kGolden[i].name);
        REQUIRE(x.ok);
        // Platform independent: the length is voice.length to the sample and the latency is the
        // limiter's declared one; neither depends on libm.
        CHECK(static_cast<double>(x.x.size()) == e.get("length")->asNumber());
        CHECK(static_cast<double>(x.r.latencySamples) == e.get("latency")->asNumber());
        CHECK(goldenCombo(kGolden[i]).sampleRate == e.get("rate")->asNumber());
        const json::Value& s = *e.get("samples");
        REQUIRE(s.size() == (x.x.size() + kGoldenStride - 1) / kGoldenStride);
        float worst = 0.0f;
        for (std::size_t k = 0; k < s.size(); ++k)
            worst = std::max(worst, std::abs(x.x[k * kGoldenStride] - static_cast<float>(s.at(k).asNumber())));
        CHECK(worst <= kGoldenTolerance);
        const bool same = fnv1a(x.x) == e.get("hash")->asString();
        if (sameBuild) {
            CHECK(same); // the generating platform and compiler: bit for bit
        } else if (!same) {
            WARN("hash differs from the golden file on " << platformTag() << " (file: " << root.get("platform")->asString()
                                                         << "; expected on another C library or compiler); worst sample difference " << worst);
        }
    }
}

// ---- the same golden file through the shared harness (P1-HAR-001, D-284, D-285) ----
// The comparison rules (hash first, the tolerance on another platform only, NaN fails, structure exact)
// live in tests/GoldenHarness.h; the threshold lives in tests/golden/tolerances.json. The case above stays
// as it is; this one proves the harness reads the same file to the same verdict, and a control shows it can fail.
TEST_CASE("the reference render golden compares through the shared harness", "[p1-har-001][p1-eng-004][golden][fast]") {
    namespace g = km::test::golden;
    using namespace re4;
    const g::Tolerances tolerances = g::loadTolerancesFile(std::string(KM_GOLDEN_DIR) + "/tolerances.json");
    INFO("tolerances: " << tolerances.error);
    REQUIRE(tolerances.ok);
    const g::Tolerance tol = tolerances.forFile("reference_renderer_default.json");
    CHECK(tol.maxAbs <= static_cast<double>(kGoldenTolerance)); // never looser than the constant it replaces

    std::vector<g::Render> renders;
    for (const auto& c : kGolden) {
        const Got x = goldenRender(c);
        REQUIRE(x.ok);
        g::Render r;
        r.name = c.name;
        r.rate = static_cast<double>(goldenCombo(c).sampleRate);
        r.latency = static_cast<std::int64_t>(x.r.latencySamples);
        r.stride = kGoldenStride;
        r.samples = x.x;
        renders.push_back(std::move(r));
    }
    g::GoldenFile file;
    REQUIRE(g::readGoldenFile(goldenPath(), file).empty());
    const std::string tag = g::platformTag();
    const bool sameBuild = file.platform == tag; // this machine made the file (windows-x64-clang), or it did not

    const g::Verdict v = g::compareGolden(goldenPath(), renders, tag, tol);
    INFO("verdict " << g::statusName(v.status) << ": " << v.message);
    REQUIRE(v.cases.size() == kGolden.size());
    if (sameBuild) {
        CHECK(v.status == g::Status::Match); // bit for bit on the generating platform
    } else {
        CHECK(v.passed()); // Match, or ToleranceOnly (reported as a WARN) on another C library or compiler
        if (v.status == g::Status::ToleranceOnly) WARN("golden hash differs on " << tag << " (file: " << file.platform << "): " << v.message);
    }

    // Controls: the harness can fail. A 1e-6 change at a stride sample.
    auto edited = renders;
    edited[0].samples[10 * kGoldenStride] += 1e-6f;
    const g::Verdict small = g::compareGolden(goldenPath(), edited, tag, tol);
    INFO("small change: " << g::statusName(small.status) << " " << small.message);
    CHECK(small.status == (sameBuild ? g::Status::SameBuildMismatch : g::Status::ToleranceOnly));
    // A change outside the tolerance fails on any platform.
    edited = renders;
    edited[1].samples[3 * kGoldenStride] += 0.01f;
    const g::Verdict big = g::compareGolden(goldenPath(), edited, tag, tol);
    CHECK(!big.passed());
    CHECK(big.status == (sameBuild ? g::Status::SameBuildMismatch : g::Status::OutOfTolerance));
    // A render of another length is a different case, not a tolerance question.
    edited = renders;
    edited[2].samples.pop_back();
    CHECK(g::compareGolden(goldenPath(), edited, tag, tol).status == g::Status::StructureMismatch);
}

// ---- budget: BRIEF 9b, background reference render of a 2 s kick under 150 ms ----

namespace re4 {
/// Wall-clock gates are hard in normal builds and report-only where the allocation counter is compiled
/// out (ASan, TSan, MSan, RTSan: the instrumented code runs several times slower), the same detection
/// the allocation case uses. The thresholds are not loosened.
bool timingGatesHard() { return km::test::allocCounterActive(); }
} // namespace re4

TEST_CASE("a 2 s reference kick at 48 kHz renders within the 150 ms reference budget", "[p1-eng-004][perf]") {
    using namespace re4;
    const auto presets = grid(2.0);
    for (const std::size_t idx : {std::size_t{0}, std::size_t{5}, std::size_t{11}}) {
        const ParamValues v = valuesOf(presets[idx].kv);
        ReferenceRenderer rr;
        std::vector<float> out;
        RenderReport rep;
        REQUIRE(rr.render(v, RenderRequest{41, 127, 150.0, 48000.0}, out, &rep)); // prepare and warm
        double best = 1e9;
        for (int i = 0; i < 7; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            rr.render(v, RenderRequest{41, 127, 150.0, 48000.0}, out, &rep);
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        INFO("preset " << presets[idx].name << " best of 7: " << best << " ms, limiter reduction " << rep.maxGainReductionDb << " dB");
        if (timingGatesHard()) {
            CHECK(best < 150.0);
        } else {
            WARN("instrumented build: report only, " << presets[idx].name << " best of 7 " << best << " ms (gate 150 ms)");
        }
    }
    // The limiter and the normaliser are a small part of it: the output chain of a 2 s kick costs
    // less than 6 ms (the P1-DSP-020 budget is 0.2 percent of a core, 4 ms per 2 s at 48 kHz mono).
    std::vector<float> x(96000);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 1.4f * std::sin(0.05f * static_cast<float>(i)) * std::exp(-static_cast<float>(i) * 1e-4f);
    km::dsp::TruePeakLimiter lim;
    lim.prepare(48000.0, 512);
    double best = 1e9;
    for (int r = 0; r < 7; ++r) {
        auto y = x;
        lim.reset();
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < y.size(); i += 512) lim.process(y.data() + i, std::min<std::size_t>(512, y.size() - i));
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    INFO("limiter over 2 s of a limited kick: " << best << " ms");
    if (timingGatesHard()) {
        CHECK(best < 6.0);
    } else {
        WARN("instrumented build: report only, limiter over 2 s " << best << " ms (gate 6 ms)");
    }
}

// ---- seeded fuzz over the whole registry ----

TEST_CASE("random whole-registry presets render finite, limited, deterministic kicks", "[p1-eng-004][fuzz]") {
    using namespace re4;
    const std::uint32_t seed = [] {
        const char* s = std::getenv("KM_FUZZ_SEED");
        return s ? static_cast<std::uint32_t>(std::strtoul(s, nullptr, 10)) : 20261218u;
    }();
    INFO("seed " << seed << " (set KM_FUZZ_SEED to repeat)");
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const auto& reg = km::engine::ParamRegistry::instance();
    ReferenceRenderer reused; // one renderer through the whole run: reuse is part of the property
    const std::array<double, 4> rates{44100.0, 48000.0, 96000.0, 192000.0};
    const std::array<std::size_t, 5> blocks{1, 32, 64, 509, 1024};
    for (int iter = 0; iter < 40; ++iter) {
        ParamValues v;
        // A mix of states: some layers off, blocks on with probability 1/3, values anywhere in range.
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const auto& s = reg[i];
            float x = s.min + unit(rng) * (s.max - s.min);
            if (s.type == km::engine::ParamType::Bool) x = unit(rng) < 0.35f ? 1.0f : 0.0f;
            v.setAt(i, x);
        }
        v.set(km::engine::pid::kVoiceLengthSec, 0.3f);
        const Combo c{static_cast<int>(rng() % 100), 1 + static_cast<int>(rng() % 127), rates[rng() % rates.size()], 60.0 + static_cast<double>(rng() % 140)};
        RenderOptions o;
        o.applyPlaybackGain = (rng() & 1u) != 0;
        o.ceilingDb = -12.0 + 12.0 * static_cast<double>(unit(rng));
        o.blockSize = blocks[rng() % blocks.size()];
        INFO("iteration " << iter << " rate " << c.sampleRate << " note " << c.note << " ceiling " << o.ceilingDb << " block " << o.blockSize);
        const Got a = renderWith(reused, v, c, o);
        REQUIRE(a.ok);
        CHECK(km::test::allFinite(a.x));
        CHECK(truePeakDb4x(a.x, c.sampleRate) <= o.ceilingDb + 0.001);
        RenderOptions o2 = o;
        o2.blockSize = 211;
        CHECK(sameBits(renderFresh(v, c, o2), a));
    }
}
