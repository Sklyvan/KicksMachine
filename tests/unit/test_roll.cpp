// P5-PRE-002: rolls (docs/contracts/P5-PRE-002.md, D-700 to D-702). The seeds here are 0 to 999. The tables were set with
// seeds from 1000000 on (case "[.tune]"), so the rendered rows are read on other rolls than those. The contract lists where a
// reading of 0 to 999 has led to a change after all.

#include "Equivalence.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "TailPitch.h"
#include "TestUtils.h"
#include "engine/KickLength.h"
#include "engine/LayerGraph.h"
#include "engine/Roll.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

using namespace km::engine;
using namespace km::test;
using km::dsp::RenderQuality;
namespace inv = km::test::inv;

namespace {

constexpr std::uint64_t kSeeds = 1000;
constexpr std::uint64_t kFirstTuningSeed = 1000000;
constexpr double kBpm = 160.0;

const std::vector<std::string>& expectedStyles() {
    static const std::vector<std::string> names{"euphoric", "frenchcore", "gabber", "raw", "uptempo", "zaag"};
    return names;
}

const Roller& roller() {
    static const Roller r(bundledRollTables(), bundledPresets());
    return r;
}

const Roller::Style& styleOf(const std::string& id) {
    const auto all = roller().styles();
    const auto at = std::find_if(all.begin(), all.end(), [&](const Roller::Style& s) { return s.id == id; });
    REQUIRE(at != all.end());
    return *at;
}

Preset rolled(const std::string& style, std::uint64_t seed) {
    RollResult r = roller().roll(style, seed);
    INFO(style << ", seed " << seed << ": " << r.error);
    REQUIRE(r.ok);
    return r.preset;
}

ParamValues effectiveOf(const Preset& p) {
    ParamValues v;
    applyMacros(p.macros, p.values, v);
    return v;
}

std::uint64_t fnv1a(std::string_view text) {
    std::uint64_t h = 14695981039346656037ull;
    for (const char c : text) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    return h;
}

/// A roller of one hand-written table on the bundled presets.
Roller withTable(const std::string& id, const std::string& text) {
    const BundledPreset table{id, text};
    return Roller({&table, 1}, bundledPresets());
}

std::string tableText(const std::string& draws, const std::string& start = "zaag_01", const std::string& style = "zaag") {
    return R"({"format": "kicksmachine.roll_table", "version": 1, "style": ")" + style + R"(", "start": ")" + start +
           R"(", "source": "hand-set", "draws": )" + draws + "}";
}

/// What a kick reads, the worst over its notes.
struct Reading {
    double dc = 0.0;       ///< times the limit for a shipped kick
    double cents = 0.0;    ///< of the tail, on tailNotes()
    double presence = 1.0; ///< of the fundamental, the lowest
    double rmsLow = 200.0, rmsHigh = -200.0; ///< first 300 ms, dBFS
    bool finite = true;
};

/// The notes on which tail and fundamental are read: F1 to F2, and for uptempo also D2 to A#2, where it is played
/// (docs/LISTENING_TODO.md). Its sub and its tail can cancel each other on single notes, so there every note is read.
std::set<int> tailNotes(const std::string& style) {
    std::set<int> notes{29, 33, 36, 41};
    if (style == "uptempo")
        for (int note = 38; note <= 46; ++note) notes.insert(note);
    return notes;
}

Reading read(const ParamValues& v, RenderQuality q, double sr, const std::set<int>& tail, double bpm = kBpm) {
    Reading out;
    std::set<int> notes{24, 29, 33, 36, 41, 47};
    notes.insert(tail.begin(), tail.end());
    for (const int note : notes) {
        std::vector<float> x;
        if (q == RenderQuality::Reference) {
            const Delivered d = renderReference(v, note, 127, bpm, sr, false);
            x = d.x;
        } else {
            x = renderLive(v, q, note, 127, bpm, sr, 512);
        }
        if (x.empty() || !inv::allFinite(x)) {
            out.finite = false;
            continue;
        }
        out.dc = std::max(out.dc, inv::dcAfter100ms(x, sr) / (inv::kDcLimit * std::max(1.0, inv::maxAbs(x))));
        const double rms = inv::rmsDb(std::span<const float>(x).first(std::min(x.size(), static_cast<std::size_t>(0.3 * sr))));
        out.rmsLow = std::min(out.rmsLow, rms);
        out.rmsHigh = std::max(out.rmsHigh, rms);
        if (tail.count(note) == 0) continue;
        const double expected = tailHz(v, note);
        const auto to = std::min(x.size(), static_cast<std::size_t>(readEndSeconds(v, kickLengthSamples(v.quantised(), bpm, sr), sr) * sr));
        const Pitch got = readPitch(x, sr, expected, readStart(sr, expected, to), to);
        out.presence = std::min(out.presence, got.presence);
        out.cents = std::max(out.cents, got.hz > 0.0 ? std::abs(cents(got.hz, expected)) : 1200.0);
    }
    return out;
}

/// The highest live DC with one knob at an end and the others as saved, in times the limit; -1 for a render that is not finite.
double worstKnobDc(const Preset& p) {
    double worst = 0.0;
    for (std::size_t m = 0; m < p.macros.count; ++m)
        for (const float end : {0.0f, 1.0f}) {
            Preset turned = p;
            turned.values.set(pid::macro(static_cast<std::uint32_t>(m)), end);
            const Reading r = read(effectiveOf(turned), RenderQuality::Live, 48000.0, {});
            if (!r.finite) return -1.0;
            worst = std::max(worst, r.dc);
        }
    return worst;
}

/// How far two kicks are apart to the ear, roughly: half-octave levels from 28 Hz to 14 kHz in three stretches of the home
/// note, live, the mean difference in dB after level matching. A bin-by-bin distance would jump at the smallest change of a phase.
double apart(const Preset& a, const Preset& b) {
    constexpr std::size_t kFft = 32768, kBands = 18;
    constexpr std::array<double, 4> kEdges{0.0, 0.06, 0.18, 0.36};
    const auto levels = [&](const Preset& p) {
        const auto x = renderLive(effectiveOf(p), RenderQuality::Live, 30, 127, kBpm, 48000.0, 512);
        std::vector<double> out;
        for (std::size_t w = 0; w + 1 < kEdges.size(); ++w) {
            const auto from = static_cast<std::size_t>(kEdges[w] * 48000.0), n = static_cast<std::size_t>((kEdges[w + 1] - kEdges[w]) * 48000.0);
            std::vector<std::complex<double>> f(kFft);
            for (std::size_t i = 0; i < n && from + i < x.size(); ++i)
                f[i] = static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
            fftInPlace(f);
            std::vector<double> power(kBands, 0.0);
            for (std::size_t k = 1; k < kFft / 2; ++k) {
                const double band = 2.0 * std::log2(static_cast<double>(k) * 48000.0 / static_cast<double>(kFft) / 28.0);
                if (band >= 0.0 && band < static_cast<double>(kBands)) power[static_cast<std::size_t>(band)] += std::norm(f[k]);
            }
            const double top = *std::max_element(power.begin(), power.end());
            for (const double v : power) out.push_back(10.0 * std::log10(std::max(v, 1e-5 * top) + 1e-20)); // 50 dB deep
        }
        return out;
    };
    const auto x = levels(a), y = levels(b);
    double offset = 0.0, sum = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) offset += (x[i] - y[i]) / static_cast<double>(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) sum += std::abs(x[i] - y[i] - offset) / static_cast<double>(x.size());
    return sum;
}

// The plain rules, without an exception for any roll. Set before the seeds of this file were rendered.
constexpr double kMaxDc = 1.0;
constexpr double kMaxCents = 5.0;
constexpr double kMinPresence = 0.2;
constexpr double kMaxQuieterDb = 8.0, kMaxLouderDb = 4.0; ///< against the start preset

void checkUsable(const std::string& style, RenderQuality q, double sr, std::uint64_t from, std::uint64_t count) {
    const Reading start = read(effectiveOf(styleOf(style).start), q, sr, tailNotes(style));
    CHECK(start.dc < kMaxDc);
    CHECK(start.cents < kMaxCents);
    Reading worst;
    for (std::uint64_t seed = from; seed < from + count; ++seed) {
        const Reading r = read(effectiveOf(rolled(style, seed)), q, sr, tailNotes(style));
        INFO(style << ", seed " << seed << ", " << sr << " Hz: dc " << r.dc << ", " << r.cents << " cents, presence " << r.presence
                   << ", rms " << r.rmsLow << " to " << r.rmsHigh);
        CHECK(r.finite);
        CHECK(r.dc < kMaxDc);
        CHECK(r.cents < kMaxCents);
        CHECK(r.presence > kMinPresence);
        CHECK(r.rmsLow > start.rmsLow - kMaxQuieterDb);
        CHECK(r.rmsHigh < start.rmsHigh + kMaxLouderDb);
        worst.dc = std::max(worst.dc, r.dc);
        worst.cents = std::max(worst.cents, r.cents);
        worst.presence = std::min(worst.presence, r.presence);
        worst.rmsLow = std::min(worst.rmsLow, r.rmsLow - start.rmsLow);
        worst.rmsHigh = std::max(worst.rmsHigh, r.rmsHigh - start.rmsHigh);
    }
    std::printf("%s, %.0f Hz, %llu rolls: dc %.2f of the limit, tail %.2f cents, presence %.2f, rms %+.1f to %+.1f dB\n", style.c_str(), sr,
                static_cast<unsigned long long>(count), worst.dc, worst.cents, worst.presence, worst.rmsLow, worst.rmsHigh);
}

} // namespace

TEST_CASE("roll tables: every bundled table loads, for the styles with a clean start preset", "[p5-pre-002][roll]") {
    std::vector<std::string> ids;
    for (const auto& s : roller().styles()) ids.push_back(s.id);
    CHECK(ids == expectedStyles());
    for (const std::string& e : roller().errors()) FAIL_CHECK(e);
    for (const auto& s : roller().styles()) {
        INFO(s.id);
        CHECK(s.source == "hand-set"); // fitted data does not exist yet (P6-FIT-008)
        CHECK(s.start.meta.style == s.id);
        CHECK(s.draws.size() >= 10);
        std::set<std::size_t> seen;
        for (const auto& d : s.draws)
            for (const auto& m : d.moves) CHECK(seen.insert(m.param).second); // one draw moves a parameter
    }
}

TEST_CASE("1000 rolls per style all pass schema validation and stay inside parameter ranges", "[p5-pre-002][roll][acceptance]") {
    const auto& reg = ParamRegistry::instance();
    for (const std::string& style : expectedStyles()) {
        const Roller::Style& table = styleOf(style);
        std::map<std::size_t, const Roller::Move*> moves;
        for (const auto& d : table.draws)
            for (const auto& m : d.moves) moves[m.param] = &m;
        std::set<ParamId> driven;
        for (std::size_t m = 0; m < table.start.macros.count; ++m)
            for (std::size_t t = 0; t < table.start.macros.macros[m].targetCount; ++t) driven.insert(table.start.macros.macros[m].targets[t].param);
        std::set<std::vector<float>> sounds;
        for (std::uint64_t seed = 0; seed < kSeeds; ++seed) {
            INFO(style << ", seed " << seed);
            const Preset p = rolled(style, seed);
            const std::string text = savePreset(p);
            Preset back;
            const PresetResult load = loadPreset(text, back);
            REQUIRE(load.ok);
            REQUIRE(load.warnings.empty());
            REQUIRE(savePreset(back) == text);
            REQUIRE(validateMacros(p.macros).empty());
            std::string why;
            REQUIRE(validatePresetText(p, why));
            CHECK(!p.meta.verified);
            CHECK(p.meta.style == style);
            const ParamValues effective = effectiveOf(p);
            for (std::size_t i = 0; i < reg.size(); ++i) {
                const float v = p.values.at(i);
                if (!(v >= reg[i].min && v <= reg[i].max)) FAIL(reg[i].key << " is " << v);
                if (back.values.at(i) != v) FAIL(reg[i].key << " changed on the way through JSON");
                if (effective.at(i) != v) FAIL(reg[i].key << " is not what its knob says");
                if (const auto at = moves.find(i); at != moves.end()) {
                    const auto [lo, hi] = std::minmax_element(at->second->steps.begin(), at->second->steps.end());
                    const std::int64_t n = quantisedSteps(reg[i], v);
                    if (n < *lo || n > *hi) FAIL(reg[i].key << " is " << v << ", outside its table");
                } else if (driven.count(reg[i].id) == 0 && v != table.start.values.at(i)) {
                    FAIL(reg[i].key << " moved, and no draw names it");
                }
            }
            // Layouts the voice accepts: nothing refused that the start preset keeps.
            CHECK(describeGraph(effective.quantised(), p.curves).issues == 0);
            const ParamValues heard = effective.quantised();
            std::vector<float> values(reg.size());
            for (std::size_t i = 0; i < reg.size(); ++i) values[i] = heard.at(i);
            sounds.insert(std::move(values));
        }
        CHECK(sounds.size() == kSeeds); // no two alike, name and description aside
    }
}

TEST_CASE("Seeded rolls are reproducible", "[p5-pre-002][roll][acceptance][threads]") {
    for (const std::string& style : expectedStyles()) {
        const std::string first = savePreset(rolled(style, 7));
        (void)rolled(style, 8);
        CHECK(savePreset(rolled(style, 7)) == first);
        const Roller other(bundledRollTables(), bundledPresets());
        CHECK(savePreset(other.roll(style, 7).preset) == first);
        std::string a, b;
        std::thread ta([&] { a = savePreset(roller().roll(style, 7).preset); });
        std::thread tb([&] { b = savePreset(roller().roll(style, 7).preset); });
        ta.join();
        tb.join();
        CHECK(a == first);
        CHECK(b == first);
    }
}

TEST_CASE("a seed gives the same bytes on every platform", "[p5-pre-002][roll][acceptance]") {
    // FNV-1a over the JSON of seeds 0 to 99 and the two ends. A change of a table, a start preset or the format changes
    // them, and then the seeds people wrote down give other kicks: say so in docs/DECISIONS.md.
    const std::map<std::string, std::uint64_t> pinned{
        {"euphoric", 0x173e8105d45ee7a2ull}, {"frenchcore", 0x38b739b6ef827ea9ull}, {"gabber", 0xdd0496008062a1bdull},
        {"raw", 0x25d6864cf1501f91ull},      {"uptempo", 0x5e38f351b9d211afull},    {"zaag", 0x5aba93e1c7283f9aull},
    };
    for (const std::string& style : expectedStyles()) {
        std::string all;
        for (std::uint64_t seed = 0; seed < 100; ++seed) all += savePreset(rolled(style, seed));
        all += savePreset(rolled(style, std::numeric_limits<std::uint64_t>::max()));
        char hex[32];
        std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(fnv1a(all)));
        INFO(style << " reads " << hex);
        CHECK(fnv1a(all) == pinned.at(style));
    }
}

TEST_CASE("a style without a table is refused, never replaced", "[p5-pre-002][roll]") {
    for (const char* style : {"", "Zaag", "krach", "zaag_01", "init", "zaag ", "../zaag"}) {
        const RollResult r = roller().roll(style, 1);
        INFO(style);
        CHECK(!r.ok);
        CHECK(!r.error.empty());
    }
}

TEST_CASE("roll tables: a broken table is left out with a reason", "[p5-pre-002][roll]") {
    const auto refused = [](const std::string& id, const std::string& text) {
        const Roller r = withTable(id, text);
        INFO(text.substr(0, 300));
        CHECK(r.styles().empty());
        CHECK(r.errors().size() == 1);
        CHECK(!r.roll(id, 1).ok);
    };
    const std::string good = R"([[{"param": "tail.level", "by": [-3, 0]}]])";
    {
        const Roller r = withTable("euphoric", tableText(good, "euphoric_01", "euphoric"));
        CHECK(r.errors().empty());
        CHECK(r.styles().size() == 1);
    }
    refused("euphoric", "");
    refused("euphoric", "[]");
    refused("euphoric", tableText(good, "euphoric_01", "euphoric").substr(0, 90));
    refused("euphoric", tableText(good, "euphoric_99", "euphoric"));                                      // no such preset
    refused("euphoric", tableText(good, "raw_01", "euphoric"));                                           // of another style
    refused("raw", tableText(good, "euphoric_01", "euphoric"));                                           // file name and style differ
    refused("euphoric", R"({"format": "kicksmachine.roll_table", "version": 1, "style": "euphoric", "start": "euphoric_01", "draws": )" + good + "}"); // no source
    {
        const std::string text = tableText(good, "euphoric_01", "euphoric");
        const std::array<BundledPreset, 2> twice{BundledPreset{"euphoric", text}, BundledPreset{"euphoric", text}};
        const Roller r(twice, bundledPresets());
        CHECK(r.styles().size() == 1);
        CHECK(r.errors().size() == 1);
    }
    for (const char* draws : {
             R"([])",
             R"([[]])",
             R"("x")",
             R"([[{"param": "tail.nothing", "by": [0, 1]}]])",
             R"([[{"param": "tail.level"}]])",
             R"([[{"param": "tail.level", "by": [1]}]])",
             R"([[{"param": "tail.level", "by": [0, 1], "tiems": [1, 2]}]])",
             R"([[{"param": "tail.level", "by": ["a", "b"]}]])",
             R"([[{"param": "tail.level", "by": [0, 1], "times": [1, 2]}]])",
             R"([[{"param": "tail.level", "by": [0, 500]}]])",                                         // leaves the range
             R"([[{"param": "tail.level", "by": [0, 1]}], [{"param": "tail.level", "by": [0, 1]}]])",  // twice
             R"([[{"param": "tail.ampHold", "by": [0, 1]}]])",                                         // a knob drives it
             R"([[{"param": "tail.enabled", "by": [0, 1]}]])",                                         // not a continuous value
             R"([[{"param": "eq*.nothing", "by": [0, 1]}]])",
             R"([[{"param": "eq*.gain", "by": [0, 1]}, {"param": "tail.level", "by": [0, 1]}]])",      // the star shares a draw
             R"([[{"param": "eq*.gain", "by": [0, 1]}], [{"param": "eq*.gain", "by": [0, 1]}]])",
         })
        refused("euphoric", tableText(draws, "euphoric_01", "euphoric"));
}

TEST_CASE("roll tables: a start preset with a curved knob is refused", "[p5-pre-002][roll]") {
    const auto all = bundledPresets();
    const auto zaag = std::find_if(all.begin(), all.end(), [](const BundledPreset& b) { return b.id == "zaag_01"; });
    REQUIRE(zaag != all.end());
    Preset p;
    REQUIRE(loadPreset(zaag->json, p).ok);
    const std::string table = tableText(R"([[{"param": "punch.level", "by": [-3, 0]}]])");
    const BundledPreset one{"zaag", table};
    for (const float curve : {0.0f, 0.5f}) {
        p.macros.macros[0].targets[0].curve = curve;
        const std::string text = savePreset(p);
        const BundledPreset start{"zaag_01", text};
        CHECK(Roller({&one, 1}, {&start, 1}).styles().size() == (curve == 0.0f ? 1u : 0u));
    }
}

TEST_CASE("a draw follows its list of numbers, uniform or not", "[p5-pre-002][roll]") {
    const auto levels = [](const std::string& numbers) {
        const Roller r = withTable("zaag", tableText(R"([[{"param": "punch.level", "at": )" + numbers + "}]]"));
        REQUIRE(r.errors().empty());
        std::vector<double> v;
        const auto at = *ParamRegistry::instance().indexOf("punch.level");
        for (std::uint64_t seed = 0; seed < 4000; ++seed) v.push_back(static_cast<double>(r.roll("zaag", seed).preset.values.at(at)));
        std::sort(v.begin(), v.end());
        return v;
    };
    // Four standard errors of a quantile of 4000 uniform draws are 3.2 percent of the probability.
    const auto uniform = levels("[-12, 0]");
    for (const double p : {0.1, 0.25, 0.5, 0.75, 0.9}) CHECK(std::abs(uniform[static_cast<std::size_t>(p * 4000)] - (-12.0 + 12.0 * p)) < 12.0 * 0.032);
    CHECK(uniform.front() >= -12.0);
    CHECK(uniform.back() <= 0.0);
    CHECK(uniform.back() - uniform.front() > 11.9);
    const auto falling = levels("[0, -12]"); // the same range, mirrored
    CHECK(falling.front() >= -12.0);
    CHECK(falling.back() <= 0.0);
    CHECK(std::abs(falling[2000] + 6.0) < 12.0 * 0.032);
    const auto bent = levels("[-12, -2, -1, 0]"); // a fitted shape: a third of the draws below -2
    CHECK(std::abs(static_cast<double>(std::count_if(bent.begin(), bent.end(), [](double x) { return x < -2.0; })) / 4000.0 - 1.0 / 3.0) < 0.03);
    CHECK(std::abs(static_cast<double>(std::count_if(bent.begin(), bent.end(), [](double x) { return x < -1.0; })) / 4000.0 - 2.0 / 3.0) < 0.03);
}

TEST_CASE("draws are independent, moves of one draw go together", "[p5-pre-002][roll]") {
    const auto& reg = ParamRegistry::instance();
    const auto level = *reg.indexOf("punch.level"), tail = *reg.indexOf("tail.ampHold"), length = *reg.indexOf("voice.length");
    const std::string two = R"([{"param": "tail.ampHold", "by": [0, 80]}, {"param": "voice.length", "by": [0, 0.08]}])";
    const Roller one = withTable("zaag", tableText(R"([[{"param": "punch.level", "at": [-12, 0]}], )" + two + "]"));
    const Roller other = withTable("zaag", tableText("[" + two + R"(, [{"param": "punch.level", "at": [-12, 0]}]])"));
    const Roller alone = withTable("zaag", tableText(R"([[{"param": "punch.level", "at": [-12, 0]}]])"));
    double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
    const int n = 2000;
    for (int seed = 0; seed < n; ++seed) {
        const Preset p = one.roll("zaag", static_cast<std::uint64_t>(seed)).preset;
        CHECK(p.values.at(level) == other.roll("zaag", static_cast<std::uint64_t>(seed)).preset.values.at(level)); // the order of the table does not count
        CHECK(p.values.at(level) == alone.roll("zaag", static_cast<std::uint64_t>(seed)).preset.values.at(level)); // nor what else is in it
        const double x = static_cast<double>(p.values.at(level)), y = static_cast<double>(p.values.at(tail));
        CHECK(std::abs((y - 400.0) - 1000.0 * (static_cast<double>(p.values.at(length)) - 0.39)) < 1.1);
        sx += x; sy += y; sxx += x * x; syy += y * y; sxy += x * y;
    }
    const double r = (n * sxy - sx * sy) / std::sqrt((n * sxx - sx * sx) * (n * syy - sy * sy));
    CHECK(std::abs(r) < 0.09); // four standard errors
}

// Usable kicks. The fast cases read 20 rolls per style, the slow ones all 1000.
TEST_CASE("rolls are usable kicks: live, 20 per style", "[p5-pre-002][roll]") {
    for (const std::string& style : expectedStyles()) checkUsable(style, RenderQuality::Live, 48000.0, 0, 20);
}
TEST_CASE("rolls are usable kicks: stored render, 5 per style", "[p5-pre-002][roll]") {
    for (const std::string& style : expectedStyles()) checkUsable(style, RenderQuality::Reference, 48000.0, 0, 5);
}
TEST_CASE("rolls are usable kicks: 1000 live, euphoric", "[p5-pre-002][roll][slow]") { checkUsable("euphoric", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 1000 live, frenchcore", "[p5-pre-002][roll][slow]") { checkUsable("frenchcore", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 1000 live, gabber", "[p5-pre-002][roll][slow]") { checkUsable("gabber", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 1000 live, raw", "[p5-pre-002][roll][slow]") { checkUsable("raw", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 1000 live, uptempo", "[p5-pre-002][roll][slow]") { checkUsable("uptempo", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 1000 live, zaag", "[p5-pre-002][roll][slow]") { checkUsable("zaag", RenderQuality::Live, 48000.0, 0, kSeeds); }
TEST_CASE("rolls are usable kicks: 100 live at 44.1 and 96 kHz", "[p5-pre-002][roll][slow]") {
    for (const std::string& style : expectedStyles())
        for (const double sr : {44100.0, 96000.0}) checkUsable(style, RenderQuality::Live, sr, 0, 100);
}
TEST_CASE("rolls are usable kicks: 100 stored renders", "[p5-pre-002][roll][slow]") {
    for (const std::string& style : expectedStyles()) checkUsable(style, RenderQuality::Reference, 48000.0, 0, 100);
}

// Set from tuning seeds. The six start presets reach 4.9 times the DC limit with several knobs at their ends
// (plugin/presets/README.md). 300 frenchcore rolls first reached 5.1: the table was narrowed, not the cap.
constexpr double kMaxKnobDc = 4.9;
// The median distance of 300 tuning rolls is 1.9 to 3.2 dB, one small edit (1 percent of a pitch time, 0.1 semitone, 0.5 dB)
// reads at most 1.3. The median, because two draws may land side by side.
constexpr double kLeastMedianDb = 1.6;

void checkKnobs(const std::string& style, std::uint64_t count) {
    double worst = 0.0;
    for (std::uint64_t seed = 0; seed < count; ++seed) {
        INFO(style << ", seed " << seed);
        const double dc = worstKnobDc(rolled(style, seed));
        CHECK(dc >= 0.0);
        CHECK(dc <= kMaxKnobDc);
        worst = std::max(worst, dc);
    }
    std::printf("%s, %llu rolls: a knob at its end %.2f times the DC limit\n", style.c_str(), static_cast<unsigned long long>(count), worst);
}

TEST_CASE("the knobs of a roll may be turned to the ends: 2 per style", "[p5-pre-002][roll]") {
    for (const std::string& style : expectedStyles()) checkKnobs(style, 2);
}
TEST_CASE("the knobs of a roll may be turned to the ends: 50 per style", "[p5-pre-002][roll][slow]") {
    for (const std::string& style : expectedStyles()) checkKnobs(style, 50);
}
TEST_CASE("rolls differ from the start preset and from each other by more than a small edit", "[p5-pre-002][roll]") {
    for (const std::string& style : expectedStyles()) {
        const Preset& start = styleOf(style).start;
        std::vector<double> fromStart, pair;
        for (std::uint64_t seed = 0; seed < 60; ++seed) {
            const Preset p = rolled(style, seed);
            fromStart.push_back(apart(start, p));
            pair.push_back(apart(p, rolled(style, seed + 1)));
        }
        std::sort(fromStart.begin(), fromStart.end());
        std::sort(pair.begin(), pair.end());
        INFO(style << ": median " << fromStart[30] << " dB from the start preset, " << pair[30] << " dB between two rolls");
        CHECK(fromStart[30] > kLeastMedianDb);
        CHECK(pair[30] > kLeastMedianDb);
        std::printf("%s, 60 rolls: median %.2f dB from the start preset, %.2f dB to the next roll\n", style.c_str(), fromStart[30], pair[30]);
    }
}

// Not a test: writes rolls as presets, to hear them with render_cli.
//   KM_ROLL_STYLE=zaag KM_ROLL_SEED=1 KM_ROLL_OUT=renders/zaag_roll_1.json km_roll_tests "[.write]"
TEST_CASE("write one roll as a preset", "[.write]") {
    const char* style = std::getenv("KM_ROLL_STYLE");
    const char* seed = std::getenv("KM_ROLL_SEED");
    const char* out = std::getenv("KM_ROLL_OUT");
    REQUIRE((style != nullptr && seed != nullptr && out != nullptr));
    std::ofstream file(out, std::ios::binary);
    file << savePreset(rolled(style, std::strtoull(seed, nullptr, 10)));
    REQUIRE(file.good());
}

// Not a test: readings to set a table by, one line per roll with the values that moved.
//   KM_ROLL_STYLE=gabber KM_ROLL_COUNT=300 km_roll_tests "[.tune]"
TEST_CASE("readings of the tuning seeds", "[.tune]") {
    const char* style = std::getenv("KM_ROLL_STYLE");
    const char* count = std::getenv("KM_ROLL_COUNT");
    const std::uint64_t n = count ? std::strtoull(count, nullptr, 10) : 100;
    const auto& reg = ParamRegistry::instance();
    for (const std::string& s : expectedStyles()) {
        if (style != nullptr && s != style) continue;
        const auto line = [&](const char* what, const Preset& p) {
            const Reading r = read(effectiveOf(p), RenderQuality::Live, 48000.0, tailNotes(s));
            std::printf("%s,%s,dc=%.3f,cents=%.3f,presence=%.3f,rms=%.2f", s.c_str(), what, r.dc, r.cents, r.presence, r.rmsLow);
            for (const auto& d : styleOf(s).draws) std::printf(",%s=%g", reg[d.moves[0].param].key.c_str(), static_cast<double>(p.values.at(d.moves[0].param)));
            std::printf("\n");
        };
        line("start", styleOf(s).start);
        for (std::uint64_t seed = kFirstTuningSeed; seed < kFirstTuningSeed + n; ++seed) line("roll", rolled(s, seed));
    }
}

// One line per roll and knob end: KM_ROLL_STYLE=frenchcore KM_ROLL_COUNT=300 km_roll_tests "[.tune4]"
TEST_CASE("knob ends of the tuning seeds, one style", "[.tune4]") {
    const char* style = std::getenv("KM_ROLL_STYLE");
    const char* count = std::getenv("KM_ROLL_COUNT");
    REQUIRE(style != nullptr);
    const std::uint64_t n = count ? std::strtoull(count, nullptr, 10) : 100;
    const auto& reg = ParamRegistry::instance();
    for (std::uint64_t seed = kFirstTuningSeed; seed < kFirstTuningSeed + n; ++seed) {
        const Preset p = rolled(style, seed);
        std::printf("%s,roll", style);
        for (std::size_t m = 0; m < p.macros.count; ++m)
            for (const float end : {0.0f, 1.0f}) {
                Preset turned = p;
                turned.values.set(pid::macro(static_cast<std::uint32_t>(m)), end);
                std::printf(",knob%zu_%d=%.3f", m + 1, static_cast<int>(end), read(effectiveOf(turned), RenderQuality::Live, 48000.0, {}).dc);
            }
        for (const auto& d : styleOf(style).draws) std::printf(",%s=%g", reg[d.moves[0].param].key.c_str(), static_cast<double>(p.values.at(d.moves[0].param)));
        std::printf("\n");
    }
}

/// p99 over the 128-sample blocks of the kick on six notes, live at 48 kHz, in microseconds; each block at its fastest of five runs.
double blockCostUs(const Preset& p) {
    std::vector<double> all;
    for (const int note : {24, 29, 33, 36, 41, 47}) {
        std::vector<double> best;
        for (int run = 0; run < 5; ++run) {
            auto voice = makeVoice(effectiveOf(p), RenderQuality::Live, note, 127, kBpm, 48000.0);
            const auto blocks = static_cast<std::size_t>(voice->lengthSamples()) / 128;
            best.resize(blocks, 1e9);
            std::vector<float> x(128);
            for (std::size_t b = 0; b < blocks; ++b) {
                const auto t0 = std::chrono::steady_clock::now();
                voice->process(x.data(), x.size());
                best[b] = std::min(best[b], std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
            }
        }
        all.insert(all.end(), best.begin(), best.end());
    }
    std::sort(all.begin(), all.end());
    return all[all.size() * 99 / 100];
}

TEST_CASE("live cost of the tuning seeds", "[.tune3]") {
    for (const std::string& s : expectedStyles()) {
        std::vector<double> cost;
        for (std::uint64_t seed = kFirstTuningSeed; seed < kFirstTuningSeed + 100; ++seed) cost.push_back(blockCostUs(rolled(s, seed)));
        std::sort(cost.begin(), cost.end());
        const double start = blockCostUs(styleOf(s).start);
        std::printf("%s: start %.1f us, rolls median %.1f, max %.1f (%.2f times the start)\n", s.c_str(), start, cost[50], cost.back(), cost.back() / start);
    }
}

TEST_CASE("distances of the tuning seeds", "[.tune2]") {
    const auto& reg = ParamRegistry::instance();
    for (const std::string& s : expectedStyles()) {
        const Preset& start = styleOf(s).start;
        std::vector<double> fromStart, pair;
        for (std::uint64_t seed = kFirstTuningSeed; seed < kFirstTuningSeed + 300; ++seed) {
            const Preset p = rolled(s, seed);
            fromStart.push_back(apart(start, p));
            pair.push_back(apart(p, rolled(s, seed + 1)));
        }
        std::sort(fromStart.begin(), fromStart.end());
        std::sort(pair.begin(), pair.end());
        std::printf("%s: from start min %.2f median %.2f | between rolls min %.2f median %.2f | one small edit:", s.c_str(), fromStart.front(), fromStart[150], pair.front(), pair[150]);
        for (const auto& [key, times, plus] : {std::tuple{"tail.pitchTime", 1.01, 0.0}, {"punch.pitchStart", 1.0, 0.1}, {"tail.level", 1.0, 0.5}, {"punch.pitchTime", 1.01, 0.0}}) {
            Preset p = start;
            const auto at = *reg.indexOf(key);
            p.values.setAt(at, quantise(reg[at], static_cast<float>(static_cast<double>(p.values.at(at)) * times + plus)));
            std::printf(" %.2f", apart(start, p));
        }
        std::printf("\n");
    }
}
