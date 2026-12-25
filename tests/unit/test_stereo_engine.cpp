// Stereo width in the engine (docs/contracts/stereo-width.md, rows 1, 2, 6 to 10, 12, 13, 15, 16). Blocks go through
// PresetLoader, as in the plugin. Today's output is the mono call of the same engine: one channel, no side.

#include "CacheHost.h"
#include "EngineHost.h"
#include "TestUtils.h"

#include "engine/BundledPresets.h"
#include "engine/ParamIds.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"
#include "engine/StereoSettings.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace km::engine;
using namespace km::test;
using km::test::cached::ManualExecutor;

namespace {

const PresetCatalog& catalogue() {
    static const PresetCatalog c(bundledPresets());
    return c;
}

Preset entry(std::string_view id) {
    const auto* e = catalogue().find(id);
    REQUIRE(e != nullptr);
    return e->preset;
}

void put(Preset& p, std::string_view key, float v) {
    const auto i = ParamRegistry::instance().indexOf(key);
    INFO(key);
    REQUIRE(i.has_value());
    p.values.setAt(*i, v);
}

/// The preset with the widest setting there is; the steep edge low, so that it hides nothing.
Preset wide(Preset p, float width = 2.0f, float freq = 500.0f, float edge = 100.0f) {
    put(p, "widener.enabled", 1.0f);
    put(p, "widener.width", width);
    put(p, "widener.freq", freq);
    put(p, "widener.lowBypass", edge);
    put(p, "monoBelow.freq", edge);
    return p;
}

struct Pair {
    std::vector<float> left, right;
};
bool same(const std::vector<float>& a, const std::vector<float>& b) { return a == b; }

/// What the plugin's glue holds, with one or two output channels.
struct Wide {
    explicit Wide(double rate = 48000.0, bool worker = false) : sr(rate), engine(std::make_unique<KickEngine>(worker ? &exec : nullptr)) {
        loader = std::make_unique<PresetLoader>(*engine);
        const auto& reg = ParamRegistry::instance();
        for (const auto& h : hostParams()) host.push_back(reg[h.index].def);
        REQUIRE(engine->prepare(sr, 512));
    }
    void load(const Preset& p) {
        const LoadPlan plan = Session::planOf(p);
        REQUIRE(loader->load(plan.snapshot, host.data()));
        host = plan.hostValues;
        loader->hostValuesWritten();
    }
    void set(std::string_view key, float v) { host[hostSlot(key)] = v; }
    using Changes = std::vector<std::pair<std::int64_t, std::function<void(Wide&)>>>;

    Pair play(std::int64_t total, const std::vector<Midi>& notes, std::size_t cut = 256, bool mono = false, const Changes& between = {}) {
        Pair o;
        o.left.assign(static_cast<std::size_t>(total), 7.0f);
        o.right.assign(mono ? 0 : static_cast<std::size_t>(total), 7.0f);
        std::size_t next = 0, change = 0;
        for (std::int64_t pos = 0; pos < total;) {
            while (change < between.size() && between[change].first <= pos) between[change++].second(*this);
            std::int64_t n = std::min(total - pos, static_cast<std::int64_t>(cut));
            if (change < between.size()) n = std::min(n, between[change].first - pos);
            std::vector<MidiEvent> events;
            for (; next < notes.size() && notes[next].at < pos + n; ++next)
                events.push_back(midiAt(static_cast<int>(notes[next].at - pos), notes[next].status, notes[next].data1, notes[next].data2));
            float* const l = o.left.data() + pos;
            const AudioOut out = mono ? AudioOut(l) : AudioOut(l, o.right.data() + pos);
            loader->beginBlock();
            if (offline) {
                loader->processBlockOffline(out, static_cast<std::size_t>(n), host.data(), 150.0, events.data(), events.size());
            } else {
                const AudioThreadScope audio;
                loader->processBlock(out, static_cast<std::size_t>(n), host.data(), 150.0, events.data(), events.size());
            }
            pos += n;
        }
        return o;
    }
    /// Every render asked for so far is stored.
    void serve() {
        while (exec.render()) {
            exec.deliver();
            play(1, {});
        }
    }

    ManualExecutor exec; // outlives the engine
    double sr;
    bool offline = false;
    std::vector<float> host;
    std::unique_ptr<KickEngine> engine;
    std::unique_ptr<PresetLoader> loader;
};

double truePeak(const std::vector<float>& x, double sr) {
    km::dsp::TruePeakMeter m;
    m.prepare(sr, 4096);
    m.process(x.data(), x.size());
    return m.peakDb();
}

/// Largest |(left + right) / 2 - mono| and largest |side|.
std::pair<double, double> sumError(const Pair& s, const std::vector<float>& mono) {
    double error = 0.0, side = 0.0;
    for (std::size_t i = 0; i < mono.size(); ++i) {
        error = std::max(error, std::abs(0.5 * (static_cast<double>(s.left[i]) + s.right[i]) - mono[i]));
        side = std::max(side, std::abs(0.5 * (static_cast<double>(s.left[i]) - s.right[i])));
    }
    return {error, side};
}

std::vector<float> sideOf(const Pair& s) {
    std::vector<float> x(s.left.size());
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (s.left[i] - s.right[i]);
    return x;
}

const std::vector<Midi> kRoll{noteOn(0, 29), noteOn(4000, 33), noteOn(5000, 36), noteOn(5100, 29), noteOn(9000, 31), noteOn(20000, 29)};

float largestStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = from; i < to; ++i) m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}

} // namespace

TEST_CASE("width off: both channels are today's output, every bundled preset", "[p3-dsp-019][width][engine]") {
    for (const auto& e : catalogue().entries())
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
            if (sr > 50000.0 && e.id != "zaag_02" && e.id != "uptempo_01") continue;
            CAPTURE(e.id, sr);
            const auto a = std::make_unique<Wide>(sr), b = std::make_unique<Wide>(sr);
            a->load(e.preset);
            b->load(e.preset);
            const auto total = static_cast<std::int64_t>(0.6 * sr);
            const auto mono = a->play(total, kRoll, 256, true);
            const auto two = b->play(total, kRoll);
            CHECK(peakAbs(mono.left) > 0.1f);
            CHECK(same(two.left, mono.left));
            CHECK(same(two.right, mono.left));
            CHECK(a->engine->latencySamples() == b->engine->latencySamples());
        }
}

TEST_CASE("width at most 1 is off as well", "[p3-dsp-019][width][engine]") {
    const auto a = std::make_unique<Wide>();
    a->load(entry("zaag_01"));
    const auto mono = a->play(20000, kRoll, 256, true);
    for (const float w : {0.0f, 0.7f, 1.0f}) {
        const auto b = std::make_unique<Wide>();
        b->load(wide(entry("zaag_01"), w));
        const auto two = b->play(20000, kRoll);
        CHECK(same(two.left, mono.left));
        CHECK(same(two.right, mono.left));
    }
}

TEST_CASE("width: the mono sum is today's kick, and one channel never gets a side", "[p3-dsp-019][width][engine]") {
    for (const auto& e : catalogue().entries()) {
        CAPTURE(e.id);
        const auto plain = std::make_unique<Wide>(), one = std::make_unique<Wide>(), two = std::make_unique<Wide>();
        plain->load(e.preset);
        one->load(wide(e.preset));
        two->load(wide(e.preset));
        const auto mono = plain->play(30000, kRoll, 256, true);
        CHECK(same(one->play(30000, kRoll, 256, true).left, mono.left));
        const auto s = two->play(30000, kRoll);
        const auto [error, side] = sumError(s, mono.left);
        CHECK(error <= 1e-6);
        CHECK(side > 0.01);
        CHECK(plain->engine->latencySamples() == two->engine->latencySamples());
    }
}

namespace {
/// Live and stored kicks of every bundled preset at the widest setting; returns the highest true peak.
double checkCeiling(double sr, std::size_t cut, int step) {
    double worst = -200.0;
    for (const auto& e : catalogue().entries()) {
        const auto p = std::make_unique<Wide>(sr, true);
        p->load(wide(e.preset));
        for (int note = 24; note <= 47; note += step)
            for (const bool stored : {false, true}) {
                if (stored) p->serve();
                const auto hits = p->engine->cacheHits();
                const auto s = p->play(static_cast<std::int64_t>(0.5 * sr), {noteOn(0, note)}, cut);
                REQUIRE((p->engine->cacheHits() > hits) == stored);
                const double peak = std::max(truePeak(s.left, sr), truePeak(s.right, sr));
                INFO(e.id << " note " << note << (stored ? " stored" : " live") << " at " << sr << " Hz, blocks of " << cut << ": " << peak);
                CHECK(peak <= -0.1);
                CHECK(s.left != s.right);
                worst = std::max(worst, peak);
                p->engine->reset();
            }
    }
    std::printf("width | engine, %.0f Hz, blocks of %zu: worst true peak %.3f dBTP\n", sr, cut, worst);
    return worst;
}
} // namespace

TEST_CASE("width: left and right stay under the ceiling, live and stored", "[p3-dsp-019][width][engine]") {
    CHECK(checkCeiling(48000.0, 64, 11) > -1.0); // it does come near
}
TEST_CASE("width: the ceiling on every note, 44.1 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(44100.0, 480, 1); }
TEST_CASE("width: the ceiling on every note, 48 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(48000.0, 4096, 1); }
TEST_CASE("width: the ceiling on every note, 88.2 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(88200.0, 64, 1); }
TEST_CASE("width: the ceiling on every note, 96 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(96000.0, 1, 1); }
TEST_CASE("width: the ceiling on every note, 176.4 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(176400.0, 480, 1); }
TEST_CASE("width: the ceiling on every note, 192 kHz", "[p3-dsp-019][width][engine][slow]") { checkCeiling(192000.0, 64, 1); }

TEST_CASE("width: every cut of the stream gives the same bits", "[p3-dsp-019][width][engine]") {
    const Wide::Changes changes{{4500, [](Wide& w) { w.set("widener.width", 1.2f); }}, {8000, [](Wide& w) { w.set("widener.freq", 9000.0f); }}};
    const auto reference = std::make_unique<Wide>();
    reference->load(wide(entry("raw_01"), 1.8f));
    const auto want = reference->play(40000, kRoll, 256, false, changes);
    CHECK(want.left != want.right);
    for (const std::size_t cut : {std::size_t{1}, std::size_t{37}, std::size_t{480}, std::size_t{4096}}) {
        const auto p = std::make_unique<Wide>();
        p->load(wide(entry("raw_01"), 1.8f));
        const auto got = p->play(40000, kRoll, cut, false, changes);
        INFO("blocks of " << cut);
        CHECK(same(got.left, want.left));
        CHECK(same(got.right, want.right));
    }
}

TEST_CASE("width: a kick after silence does not depend on the past", "[p3-dsp-019][width][engine]") {
    const auto fresh = std::make_unique<Wide>(), used = std::make_unique<Wide>();
    fresh->load(wide(entry("zaag_01"), 1.5f, 1700.0f));
    used->load(wide(entry("raw_01"), 2.0f, 500.0f, 20.0f));
    used->play(90000, kRoll);
    std::int64_t waited = 0;
    for (; !used->engine->isIdle() && waited < 480000; waited += 256) used->play(256, {});
    REQUIRE(used->engine->isIdle());
    const auto silence = used->play(512, {});
    CHECK(peakAbs(silence.left) == 0.0f);
    CHECK(peakAbs(silence.right) == 0.0f);
    used->load(wide(entry("zaag_01"), 1.5f, 1700.0f));
    const auto a = fresh->play(24000, {noteOn(100)}), b = used->play(24000, {noteOn(100)});
    CHECK(a.left != a.right);
    CHECK(same(a.left, b.left));
    CHECK(same(a.right, b.right));
}

TEST_CASE("width: the side of a roll is that of its mono sum", "[p3-dsp-019][width][engine]") {
    // No note starts the stage again while another sounds. Quiet, so that nothing is turned down.
    for (const char* id : {"zaag_01", "euphoric_01", "uptempo_01"}) {
        CAPTURE(id);
        Preset p = wide(entry(id), 1.8f, 900.0f, 50.0f);
        put(p, "master.gain", -30.0f);
        const auto a = std::make_unique<Wide>(), b = std::make_unique<Wide>();
        a->load(p);
        b->load(p);
        const auto s = a->play(40000, kRoll);
        const auto both = widened(b->play(40000, kRoll, 256, true).left, a->engine->effectiveValues(), 48000.0, 39, 0.9885f);
        float worst = 0.0f, side = 0.0f;
        for (std::size_t i = 0; i < s.left.size(); ++i) {
            worst = std::max({worst, std::abs(s.left[i] - both[2 * i]), std::abs(s.right[i] - both[2 * i + 1])});
            side = std::max(side, 0.5f * std::abs(s.left[i] - s.right[i]));
        }
        CHECK(side > 0.001f);
        CHECK(worst <= 1e-7f);
    }
}

TEST_CASE("width: a sounding kick keeps its width until the next note", "[p3-dsp-019][width][engine]") {
    const auto a = std::make_unique<Wide>(), b = std::make_unique<Wide>();
    a->load(wide(entry("zaag_01"), 1.6f));
    b->load(wide(entry("zaag_01"), 1.6f));
    const auto want = a->play(16000, {noteOn(0)});
    const auto got = b->play(16000, {noteOn(0)}, 256, false, {{3000, [](Wide& w) { w.set("widener.width", 1.0f); }}, {5000, [](Wide& w) { w.load(entry("zaag_01")); }}});
    CHECK(want.left != want.right);
    CHECK(same(got.left, want.left));
    CHECK(same(got.right, want.right));
}

TEST_CASE("width: automation across 1 during a roll makes no click", "[p3-dsp-019][width][engine]") {
    std::vector<Midi> notes;
    Wide::Changes changes;
    for (int i = 0; i < 12; ++i) {
        notes.push_back(noteOn(3000 * i));
        const float w = i % 2 == 0 ? 1.8f : 0.9f;
        changes.emplace_back(3000 * i, [w](Wide& p) { p.set("widener.width", w); });
    }
    const auto p = std::make_unique<Wide>(), q = std::make_unique<Wide>();
    p->load(wide(entry("zaag_01"), 1.8f, 900.0f));
    q->load(wide(entry("zaag_01"), 1.8f, 900.0f));
    const auto moved = p->play(36000, notes, 256, false, changes), still = q->play(36000, notes);
    for (int i = 1; i < 12; ++i) {
        const auto from = static_cast<std::size_t>(3000 * i), to = from + 400;
        INFO("note " << i);
        // The mid is the same in both, so a click could only be in the side.
        CHECK(largestStep(sideOf(moved), from, to) <= 1.05f * largestStep(sideOf(still), from, to));
    }
    CHECK(moved.left != still.left);
}

TEST_CASE("width: moving it renders nothing new and costs no miss", "[p3-dsp-019][width][engine][cachekey]") {
    const auto p = std::make_unique<Wide>(48000.0, true);
    p->load(wide(entry("zaag_01"), 1.5f));
    p->play(12000, {noteOn(0)});
    p->serve();
    const auto misses = p->engine->cacheMisses(), jobs = p->engine->jobsPosted();
    std::vector<float> last;
    for (const auto& [key, v] : std::vector<std::pair<const char*, float>>{{"widener.width", 1.9f}, {"widener.freq", 9000.0f}, {"widener.lowBypass", 300.0f},
                                                                          {"monoBelow.freq", 400.0f}, {"monoBelow.enabled", 0.0f}, {"widener.enabled", 0.0f}}) {
        const std::string name = key;
        if (name.ends_with(".enabled")) { // no host parameter: it comes with a preset
            Preset q = wide(entry("zaag_01"), 1.9f, 9000.0f, 300.0f);
            put(q, "monoBelow.freq", 400.0f);
            put(q, "monoBelow.enabled", 0.0f);
            put(q, name, v);
            p->load(q);
        } else {
            p->set(name, v);
        }
        const auto s = p->play(24000, {noteOn(0)});
        INFO(key);
        CHECK(p->engine->cacheMisses() == misses);
        CHECK(s.left != last); // it is heard
        last = s.left;
    }
    CHECK(p->engine->jobsPosted() == jobs);
    p->set("punch.pitchStart", 11.0f); // the control: heard in the render
    p->play(24000, {noteOn(0)});
    CHECK(p->engine->cacheMisses() == misses + 1);
}

TEST_CASE("width: the frequency is a parameter of schema 3, the others stay as they were", "[p3-dsp-019][width][engine][schema]") {
    const auto& reg = ParamRegistry::instance();
    CHECK(kParamSchemaVersion == 3);
    const auto* freq = reg.find("widener.freq");
    REQUIRE(freq != nullptr);
    CHECK(freq->id == pid::fx(pid::Fx::Widener, 4));
    CHECK(freq->since == 3);
    CHECK(freq->type == ParamType::Float);
    CHECK(freq->scale == ParamScale::Log);
    CHECK(freq->automatable);
    CHECK(freq->min == 500.0f);
    CHECK(freq->max == 16000.0f);
    CHECK(freq->def == 4000.0f);
    std::size_t added = 0;
    for (const auto& p : reg.all()) added += p.since == 3 ? 1u : 0u;
    CHECK(added == 1);
    for (const char* key : {"widener.enabled", "widener.width", "widener.lowBypass", "widener.freq", "monoBelow.enabled", "monoBelow.freq"}) {
        INFO(key);
        REQUIRE(reg.find(key) != nullptr);
        CHECK_FALSE(reg.find(key)->keyed);
    }
    CHECK(reg.find("widener.enabled")->def == 0.0f); // so every older preset and project stays mono
    CHECK(reg.find("widener.width")->def == 1.0f);
}

TEST_CASE("width: a preset file of schema 2 loads as before", "[p3-dsp-019][width][engine][schema]") {
    for (const auto& b : bundledPresets()) {
        CAPTURE(std::string(b.id));
        std::string old(b.json);
        for (const auto& [now, then] : std::vector<std::pair<std::string, std::string>>{{"\"schema_version\": 3", "\"schema_version\": 2"},
                                                                                        {"    \"widener.freq\": 4000,\n", ""}}) {
            REQUIRE(old.find(now) != std::string::npos);
            old.replace(old.find(now), now.size(), then);
        }
        Preset was, is;
        const auto loaded = loadPreset(old, was);
        REQUIRE(loaded.ok);
        CHECK(loaded.warnings.empty());
        REQUIRE(loadPreset(b.json, is).ok);
        CHECK(was.values == is.values);
        CHECK(stereoSettings(was.values).width == 1.0f); // mono
    }
}

TEST_CASE("width: a stored and an offline kick get the same side", "[p3-dsp-019][width][engine]") {
    const auto stored = std::make_unique<Wide>(48000.0, true), offline = std::make_unique<Wide>(48000.0, true);
    for (Wide* p : {stored.get(), offline.get()}) p->load(wide(entry("euphoric_01"), 1.7f, 1700.0f));
    stored->play(12000, {noteOn(0)});
    stored->serve();
    stored->engine->reset();
    offline->offline = true;
    const auto a = stored->play(24000, {noteOn(0)}), b = offline->play(24000, {noteOn(0)});
    CHECK(a.left != a.right);
    CHECK(same(a.left, b.left));
    CHECK(same(a.right, b.right));
}

TEST_CASE("width: a preset load while a kick sounds", "[p3-dsp-019][width][engine]") {
    // The sounding kick keeps its side, the next note has the new one's, and the mono sum is that of the same story in mono.
    const Wide::Changes change{{3000, [](Wide& w) { w.load(wide(entry("raw_01"), 1.3f, 9000.0f)); }}};
    const auto a = std::make_unique<Wide>(), b = std::make_unique<Wide>();
    a->load(wide(entry("zaag_01"), 1.9f));
    b->load(wide(entry("zaag_01"), 1.9f));
    const std::vector<Midi> notes{noteOn(0), noteOn(6000)};
    const auto mono = a->play(24000, notes, 256, true, change);
    const auto s = b->play(24000, notes, 256, false, change);
    const auto [error, side] = sumError(s, mono.left);
    CHECK(error <= 1e-6);
    CHECK(side > 0.01);
}

TEST_CASE("width: how side and mid correlate above 1 kHz", "[p3-dsp-019][width][engine]") {
    // For information, no cap (lead session, 2026-12-25). The references read under 0.1.
    for (const auto& e : catalogue().entries()) {
        const auto p = std::make_unique<Wide>();
        p->load(wide(e.preset, 1.79f, 1700.0f));
        const auto s = p->play(24000, {noteOn(0, 33)});
        double mm = 0.0, ss = 0.0, ms = 0.0, lm = 0.0, ls = 0.0;
        for (std::size_t i = 0; i < s.left.size(); ++i) {
            const double m = 0.5 * (static_cast<double>(s.left[i]) + s.right[i]), d = 0.5 * (static_cast<double>(s.left[i]) - s.right[i]);
            lm += 0.123 * (m - lm); // one-pole at 1 kHz: what is above it is left
            ls += 0.123 * (d - ls);
            mm += (m - lm) * (m - lm);
            ss += (d - ls) * (d - ls);
            ms += (m - lm) * (d - ls);
        }
        CHECK(ss > 0.0);
        std::printf("width | %s: correlation of side and mid above 1 kHz %.2f\n", e.id.c_str(), ss > 0.0 ? ms / std::sqrt(mm * ss) : 0.0);
    }
}
