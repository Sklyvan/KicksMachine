// Stereo width in the engine (docs/contracts/stereo-width.md, rows 1, 2, 6 to 10, 12, 13, 15, 16). Blocks go through
// PresetLoader, as in the plugin. Today's output is the mono call of the same engine: one channel, no side.

#include "CacheHost.h"
#include "EngineHost.h"
#include "ResponseUtils.h"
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
#include <numeric>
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

/// The preset with its width switched off. Uptempo 02 to 08 are saved with it on.
Preset widthOff(Preset p) {
    put(p, "widener.enabled", 0.0f);
    return p;
}

} // namespace

TEST_CASE("width off: both channels are today's output, every bundled preset", "[p3-dsp-019][width][engine]") {
    for (const auto& e : catalogue().entries())
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
            if (sr > 50000.0 && e.id != "zaag_02" && e.id != "uptempo_01") continue;
            CAPTURE(e.id, sr);
            const auto a = std::make_unique<Wide>(sr), b = std::make_unique<Wide>(sr);
            a->load(e.preset);
            b->load(widthOff(e.preset));
            const auto total = static_cast<std::int64_t>(0.6 * sr);
            const auto mono = a->play(total, kRoll, 256, true);
            const auto two = b->play(total, kRoll);
            CHECK(peakAbs(mono.left) > 0.1f);
            CHECK(same(two.left, mono.left));
            CHECK(same(two.right, mono.left));
            CHECK(a->engine->latencySamples() == b->engine->latencySamples());
        }
}

TEST_CASE("width off: both channels are today's output, stored kicks", "[p3-dsp-019][width][engine]") {
    for (const auto& e : catalogue().entries()) {
        CAPTURE(e.id);
        const auto p = std::make_unique<Wide>(48000.0, true);
        p->load(widthOff(e.preset));
        for (const auto& note : kRoll) { // one by one, so that each is stored
            p->play(3000, {{0, note.status, note.data1, note.data2}});
            p->serve();
        }
        const auto hits = p->engine->cacheHits();
        p->engine->reset();
        const auto two = p->play(29000, kRoll);
        CHECK(p->engine->cacheHits() == hits + kRoll.size());
        p->engine->reset();
        const auto mono = p->play(29000, kRoll, 256, true);
        CHECK(peakAbs(mono.left) > 0.1f);
        CHECK(same(two.left, mono.left));
        CHECK(same(two.right, mono.left));
    }
}

TEST_CASE("width: of two starts on one sample the last one sets the side", "[p3-dsp-019][width][engine]") {
    // PresetLoader starts a note twice when a load arrives under it: first with the held host values, then with the right ones.
    // From silence, over a sounding wide kick, and over a sounding kick without width.
    for (const float before : {0.0f, 1.0f, 1.7f}) {
        CAPTURE(before);
        std::array<Pair, 2> got;
        for (const bool twice : {false, true}) {
            const auto p = std::make_unique<Wide>();
            p->load(wide(entry("zaag_01"), std::max(before, 1.0f)));
            if (before > 0.0f) p->play(3000, {noteOn(0)});
            if (twice) {
                std::vector<float> stale = p->host;
                stale[hostSlot("widener.width")] = 2.0f;
                stale[hostSlot("widener.freq")] = 500.0f;
                stale[hostSlot("widener.lowBypass")] = 20.0f;
                float l = 0.0f, r = 0.0f;
                const MidiEvent on = midiAt(0, 0x90, 33, 127);
                p->engine->processBlock(AudioOut(&l, &r), 0, stale.data(), 150.0, &on, 1);
            }
            p->set("widener.width", 1.3f);
            p->set("widener.freq", 9000.0f);
            p->set("widener.lowBypass", 100.0f);
            got[twice ? 1 : 0] = p->play(12000, {{0, 0x90, 33, 127}});
        }
        CHECK(got[0].left != got[0].right);
        CHECK(same(got[0].left, got[1].left));
        CHECK(same(got[0].right, got[1].right));
    }
}

TEST_CASE("width: a wide kick after one without width starts from nothing", "[p3-dsp-019][width][engine]") {
    const auto used = std::make_unique<Wide>(), fresh = std::make_unique<Wide>();
    for (Wide* p : {used.get(), fresh.get()}) p->load(wide(entry("zaag_01"), 1.8f, 900.0f, 20.0f));
    used->play(9000, {noteOn(0)});
    used->set("widener.width", 1.0f);
    used->play(96000, {noteOn(0)});
    REQUIRE(used->engine->isIdle());
    used->set("widener.width", 1.8f);
    const auto a = used->play(24000, {noteOn(0)}), b = fresh->play(24000, {noteOn(0)});
    CHECK(a.left != a.right);
    CHECK(same(a.left, b.left));
    CHECK(same(a.right, b.right));
}

TEST_CASE("width: one channel for a while, and both channels in one buffer", "[p3-dsp-019][width][engine]") {
    const auto a = std::make_unique<Wide>(), b = std::make_unique<Wide>(), c = std::make_unique<Wide>(), fresh = std::make_unique<Wide>();
    for (Wide* p : {a.get(), b.get(), c.get(), fresh.get()}) p->load(wide(entry("zaag_01"), 1.8f, 900.0f));
    const auto mono = a->play(9000, {noteOn(0)}, 256, true);
    // A block without a right channel ends the side: the rest of that kick is mono, the next one is wide again.
    b->play(3000, {noteOn(0)});
    b->play(1000, {}, 256, true);
    const auto rest = b->play(5000, {});
    CHECK(same(rest.left, rest.right));
    CHECK(std::equal(rest.left.begin(), rest.left.end(), mono.left.begin() + 4000));
    b->engine->reset();
    const auto again = b->play(9000, {noteOn(0)}), first = fresh->play(9000, {noteOn(0)});
    CHECK(again.left != again.right);
    CHECK(same(again.left, first.left));
    CHECK(same(again.right, first.right));
    // The same buffer twice is one channel.
    std::vector<float> both(9000);
    const MidiEvent on = midiAt(0, 0x90, 29, 127);
    const auto expected = [&] { fresh->engine->reset(); std::vector<float> x(9000); fresh->engine->processBlock(AudioOut(x.data()), x.size(), fresh->host.data(), 150.0, &on, 1); return x; }();
    c->engine->processBlock(AudioOut(both.data(), both.data()), both.size(), c->host.data(), 150.0, &on, 1);
    CHECK(peakAbs(expected) > 0.1f);
    CHECK(same(both, expected));
}

namespace {
/// The widths whose bass in the side is capped: like the two groups of references, and the widest there is.
struct Kind {
    const char* name;
    float width, freq;
};
constexpr std::array<Kind, 3> kKinds{{{"narrow", 1.48f, 8400.0f}, {"wide", 1.65f, 1400.0f}, {"most", 2.0f, 500.0f}}};

/// Side against mid, 20 to 200 Hz, edge 200 Hz, dB.
double bassInSide(const Preset& saved, const Kind& kind, float lower, int note) {
    const auto energy = [](const std::vector<float>& x) {
        double sum = 0.0;
        for (double f = 20.0; f <= 200.0; f += 3.0) sum += std::pow(static_cast<double>(km::test::dtftMag(x, f, 48000.0)), 2.0);
        return 10.0 * std::log10(sum + 1e-30);
    };
    Preset p = wide(saved, kind.width, kind.freq, 200.0f);
    put(p, "master.gain", p.values.at(*ParamRegistry::instance().indexOf("master.gain")) - lower);
    const auto w = std::make_unique<Wide>();
    w->load(p);
    const auto s = w->play(48000, {{0, 0x90, static_cast<std::uint8_t>(note), 127}});
    std::vector<float> mid(s.left.size());
    for (std::size_t i = 0; i < mid.size(); ++i) mid[i] = 0.5f * (s.left[i] + s.right[i]);
    return energy(sideOf(s)) - energy(mid);
}

// The side starts above 200 Hz. Turning it down for the peaks follows the bass period and so puts some bass back; the mono sum
// has none of it. Accepted by the lead session (D-607, BLOCKERS "Stereo width"). Caps: the readings of 2026-12-26 at 48 kHz
// plus 1 dB, at least -90; narrow, wide, most, each as saved and 6 dB lower.
// Three caps of zaag_02 and zaag_03 (wide, 6 dB lower) and the rows of uptempo_02 to 08 are of 2026-12-27: every run of shapers is band-limited (P3-DSP-026B).
struct BassCaps {
    std::string_view id;
    std::array<double, 6> note33, worst; // worst: notes 24 to 47
};
constexpr BassCaps kBassCaps[] = {
    {"init", {-90.0, -90.0, -46.6, -90.0, -33.6, -83.0}, {-79.5, -90.0, -35.4, -83.6, -26.3, -34.1}},
    {"euphoric_01", {-64.3, -90.0, -43.3, -58.6, -30.0, -37.2}, {-55.0, -90.0, -33.9, -48.4, -23.9, -30.1}},
    {"raw_01", {-64.4, -90.0, -42.0, -56.9, -29.7, -36.1}, {-61.7, -90.0, -31.8, -56.9, -23.0, -32.6}},
    {"zaag_01", {-58.5, -90.0, -31.8, -90.0, -23.1, -41.0}, {-48.9, -90.0, -29.3, -56.1, -20.9, -17.6}},
    {"zaag_02", {-55.8, -90.0, -41.6, -56.2, -39.6, -37.8}, {-55.5, -90.0, -40.3, -50.2, -31.7, -35.7}},
    {"zaag_03", {-54.8, -90.0, -48.6, -67.3, -45.2, -44.1}, {-53.6, -90.0, -36.0, -53.3, -31.5, -32.3}},
    {"gabber_01", {-90.0, -90.0, -42.7, -90.0, -34.6, -44.2}, {-90.0, -90.0, -35.2, -83.8, -26.6, -44.2}},
    {"frenchcore_01", {-53.0, -90.0, -32.3, -57.5, -27.0, -31.4}, {-41.7, -90.0, -22.1, -52.2, -16.6, -22.4}},
    {"uptempo_01", {-60.8, -90.0, -37.6, -87.8, -28.4, -37.6}, {-56.5, -90.0, -33.4, -83.0, -21.8, -32.6}},
    {"uptempo_02", {-58.0, -90.0, -36.7, -74.0, -28.9, -35.0}, {-50.9, -90.0, -32.3, -43.2, -25.8, -27.5}},
    {"uptempo_03", {-56.0, -90.0, -38.6, -50.5, -31.3, -29.7}, {-43.0, -90.0, -24.9, -31.9, -18.4, -14.4}},
    {"uptempo_04", {-64.5, -90.0, -49.8, -67.5, -43.4, -47.8}, {-56.2, -90.0, -35.8, -57.5, -30.6, -34.5}},
    {"uptempo_05", {-56.0, -90.0, -37.8, -61.3, -31.4, -33.4}, {-53.1, -90.0, -34.8, -55.1, -26.6, -30.5}},
    {"uptempo_06", {-58.2, -90.0, -40.6, -60.0, -33.5, -35.1}, {-57.1, -90.0, -35.9, -52.1, -27.9, -33.7}},
    {"uptempo_07", {-57.4, -90.0, -33.0, -90.0, -30.8, -31.4}, {-51.1, -90.0, -33.0, -55.3, -25.6, -28.5}},
    {"uptempo_08", {-54.8, -90.0, -35.7, -65.4, -30.7, -30.2}, {-49.5, -90.0, -32.0, -50.8, -28.5, -26.9}},
    {"uptempo_09", {-67.5, -90.0, -46.1, -90.0, -35.4, -50.4}, {-55.8, -90.0, -36.0, -52.5, -29.7, -37.3}},
    {"uptempo_10", {-60.5, -90.0, -39.6, -90.0, -31.4, -41.0}, {-52.2, -90.0, -30.2, -66.7, -22.4, -26.7}},
    {"uptempo_11", {-57.6, -90.0, -37.6, -90.0, -35.0, -45.5}, {-57.0, -90.0, -37.6, -76.0, -29.2, -34.6}},
};

void checkBass(std::string_view id, const std::vector<int>& notes, std::array<double, 6> BassCaps::*caps) {
    const auto* row = std::find_if(std::begin(kBassCaps), std::end(kBassCaps), [&](const BassCaps& r) { return r.id == id; });
    CHECK(row != std::end(kBassCaps)); // a new preset needs its readings
    std::printf("width | bass in the side, %zu notes, %-13s", notes.size(), std::string(id).c_str());
    for (std::size_t i = 0; i < 6; ++i) {
        const Kind& kind = kKinds[i / 2];
        double worst = -300.0;
        int at = 0;
        for (const int note : notes) {
            const double db = bassInSide(entry(id), kind, i % 2 == 1 ? 6.0f : 0.0f, note);
            if (db > worst) { worst = db; at = note; }
        }
        CAPTURE(id, kind.name, i % 2, at);
        std::printf(" %6.1f (%d)", worst, at);
        if (row != std::end(kBassCaps)) CHECK(worst <= (row->*caps)[i]);
    }
    std::printf(" dB\n");
}
} // namespace

TEST_CASE("width: bass in the side while it is turned down", "[p3-dsp-019][width][engine]") {
    for (const auto& e : catalogue().entries()) {
        checkBass(e.id, {33}, &BassCaps::note33);
        // Nothing is turned down 20 dB lower: the 60 dB of the contract.
        for (const Kind& kind : kKinds) CHECK(bassInSide(e.preset, kind, 20.0f, 33) <= -60.0);
    }
}

TEST_CASE("width: bass in the side on every note", "[p3-dsp-019][width][engine][slow]") {
    std::vector<int> notes(24);
    std::iota(notes.begin(), notes.end(), 24);
    for (const auto& e : catalogue().entries()) checkBass(e.id, notes, &BassCaps::worst);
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
        // A file of schema 2 has no edge of its own. A preset saved with another one takes part with the default edge, and
        // keeps its width: that parameter is older.
        Preset p;
        REQUIRE(loadPreset(b.json, p).ok);
        const float width = stereoSettings(p.values).width;
        std::string file(b.json);
        if (width > 1.0f) {
            put(p, "widener.freq", 4000.0f);
            file = savePreset(p);
        }
        std::string old = file;
        for (const auto& [now, then] : std::vector<std::pair<std::string, std::string>>{{"\"schema_version\": 3", "\"schema_version\": 2"},
                                                                                        {"    \"widener.freq\": 4000,\n", ""}}) {
            REQUIRE(old.find(now) != std::string::npos);
            old.replace(old.find(now), now.size(), then);
        }
        Preset was, is;
        const auto loaded = loadPreset(old, was);
        REQUIRE(loaded.ok);
        CHECK(loaded.warnings.empty());
        REQUIRE(loadPreset(file, is).ok);
        CHECK(was.values == is.values);
        CHECK(stereoSettings(was.values).width == width); // 1, mono, for all but the wide ones
        CHECK((width > 1.0f) == (b.id.starts_with("uptempo_0") && b.id != "uptempo_01" && b.id != "uptempo_05"));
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
    // No step in the side: its largest one while the new note takes over is at most that of the two kicks alone.
    const auto old = std::make_unique<Wide>(), fresh = std::make_unique<Wide>();
    old->load(wide(entry("zaag_01"), 1.9f));
    fresh->load(wide(entry("raw_01"), 1.3f, 9000.0f));
    const auto was = sideOf(old->play(24000, {noteOn(0)})), is = sideOf(fresh->play(18000, {noteOn(0)}));
    CHECK(largestStep(sideOf(s), 2990, 3300) <= 1.05f * largestStep(was, 2990, 3300)); // the load itself
    CHECK(largestStep(sideOf(s), 5990, 6400) <= 1.05f * (largestStep(was, 5990, 6400) + largestStep(is, 1, 400)));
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
