// Evaluator acceptance checks for P3-PRE-001 and P3-PAR-003 over the real preset files (fresh-context
// evaluation, 2026-12-22). The existing round-trip test uses seeded random presets and the macro tests
// use the built-in style templates; these cases run the same acceptance lines over every file of the
// shared corpus (tests/fixtures/presets and plugin/presets, PresetCorpus.h), so a preset file added
// later is checked with no test edit.
//
// P3-PRE-001: "Load, save, load yields byte-identical canonical JSON" for every corpus file.
// P3-PAR-003: "Each style preset family declares macros; count between 4 and 8" and "Moving a macro
// changes at least one underlying parameter monotonically" for every shipped style preset.
// Contract zaag-bundled (D-592): a bundled Zaag preset keeps its attack over the play range.
// P5-PAR-004 (D-526): every named macro of a shipped preset is heard, and its whole range is usable.

#include "CaseParts.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "TestUtils.h"

#include "engine/Json.h"
#include "engine/LayerGraph.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace km::engine;

namespace {
std::string readText(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::size_t pluginPresetCount() {
    std::size_t n = 0;
    for (const auto& e : km::test::corpus()) n += e.fixture ? 0 : 1;
    return n;
}

constexpr double kRate = 48000.0;

/// The delivered kick of a preset at F#1 and 150 BPM with one knob moved.
std::vector<float> renderKnob(const Preset& p, std::size_t macro, float knob) {
    ParamValues in = p.values;
    in.set(pid::macro(static_cast<std::uint32_t>(macro)), knob);
    ParamValues out;
    applyMacros(p.macros, in, out);
    const auto d = km::test::renderReference(out, 30, 127, 150.0, kRate, true);
    REQUIRE(d.ok);
    return d.x;
}

/// Energy per sixth-octave band from 30 Hz to 14 kHz.
std::array<double, 54> bandEnergies(const std::vector<float>& x) {
    constexpr std::size_t kSize = 1u << 17;
    REQUIRE(x.size() <= kSize);
    std::vector<std::complex<double>> a(kSize);
    for (std::size_t i = 0; i < x.size(); ++i) a[i] = static_cast<double>(x[i]);
    km::test::fftInPlace(a);
    std::array<double, 54> bands{};
    for (std::size_t k = 1; k < kSize / 2; ++k) {
        const double f = static_cast<double>(k) * kRate / static_cast<double>(kSize);
        const double b = std::floor(6.0 * std::log2(f / 30.0) + 0.5);
        if (b >= 0.0 && b < 54.0) bands[static_cast<std::size_t>(b)] += std::norm(a[k]);
    }
    return bands;
}

/// RMS over the bands of the level change in dB. Bands more than 40 dB under the loudest are left out:
/// a change nobody hears there must not count. A NaN in either sound gives NaN.
double audibleChangeDb(const std::vector<float>& x, const std::vector<float>& y) {
    const auto a = bandEnergies(x), b = bandEnergies(y);
    double loudest = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) loudest = std::max({loudest, a[i], b[i]});
    double sum = 0.0;
    int n = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::max(a[i], b[i]) < loudest * 1e-4) continue;
        const double d = 10.0 * std::log10((b[i] + 1e-12) / (a[i] + 1e-12));
        sum += d * d;
        ++n;
    }
    return std::sqrt(sum / n);
}

/// Level of the first 10 ms between lo and hi Hz against the level of the whole kick, dB. Two Butterworth
/// biquads, causal, so nothing after the attack gets into it.
double attackDb(std::vector<float> x, double lo, double hi) {
    const double whole = km::test::inv::rmsDb(x);
    for (const bool low : {false, true}) {
        const double w = 2.0 * std::numbers::pi * (low ? hi : lo) / kRate, c = std::cos(w), alpha = std::sin(w) / std::numbers::sqrt2;
        const double b0 = (low ? 1.0 - c : 1.0 + c) / 2.0, b1 = low ? 1.0 - c : -(1.0 + c), a0 = 1.0 + alpha;
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        for (float& v : x) {
            const double in = static_cast<double>(v);
            const double y = (b0 * in + b1 * x1 + b0 * x2 + 2.0 * c * y1 - (1.0 - alpha) * y2) / a0;
            x2 = std::exchange(x1, in);
            y2 = std::exchange(y1, y);
            v = static_cast<float>(y);
        }
    }
    x.resize(std::min(x.size(), static_cast<std::size_t>(0.010 * kRate)));
    return km::test::inv::rmsDb(x) - whole;
}

/// How far a preset's attack moves from its own median over the notes.
struct AttackSpread {
    double below = 0.0, above = 0.0;
};
double medianOf(std::vector<double> db) {
    REQUIRE_FALSE(db.empty());
    std::sort(db.begin(), db.end());
    return 0.5 * (db[(db.size() - 1) / 2] + db[db.size() / 2]);
}
AttackSpread spreadOf(const std::vector<double>& db) {
    const double median = medianOf(db);
    const auto [low, high] = std::minmax_element(db.begin(), db.end());
    return {median - *low, *high - median};
}
constexpr double kBodyDb = 3.0;  ///< 150 Hz to 1 kHz, either way
constexpr double kMidsDb = 4.0;  ///< 1 to 4 kHz, downwards
bool keepsBody(const AttackSpread& s) { return s.below <= kBodyDb && s.above <= kBodyDb; }
} // namespace

TEST_CASE("every corpus preset file: load, save, load yields byte-identical canonical JSON", "[p3-pre-001][presets][corpus]") {
    const auto& all = km::test::corpus();
    REQUIRE(all.size() >= km::test::kExpectedFixtureCount + 6);
    for (const auto& e : all) {
        INFO(e.name << ": " << e.load.error);
        REQUIRE(e.load.ok);
        const auto first = savePreset(e.preset);
        Preset reloaded;
        const auto r = loadPreset(first, reloaded);
        INFO(r.error);
        REQUIRE(r.ok);
        CHECK(r.warnings.empty());
        const auto second = savePreset(reloaded);
        CHECK(first == second);
        // Every parameter and the metadata survive the trip.
        CHECK(reloaded.values == e.preset.values);
        CHECK(reloaded.meta.name == e.preset.meta.name);
        CHECK(reloaded.meta.style == e.preset.meta.style);
        CHECK(reloaded.meta.family == e.preset.meta.family);
        CHECK(reloaded.meta.verified == e.preset.meta.verified);
        CHECK(reloaded.meta.author == e.preset.meta.author);
        CHECK(reloaded.meta.description == e.preset.meta.description);
        CHECK(reloaded.meta.tags == e.preset.meta.tags);
        CHECK(reloaded.macros.count == e.preset.macros.count);
        Preset third;
        REQUIRE(loadPreset(second, third).ok);
        CHECK(savePreset(third) == second);
    }
}

TEST_CASE("every shipped style preset declares 4 to 8 valid macros", "[p3-par-003][macros][corpus]") {
    REQUIRE(pluginPresetCount() >= 6);
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        INFO(e.name);
        REQUIRE(e.load.ok);
        CHECK(e.load.warnings.empty());
        CHECK(findStyle(e.preset.meta.style) != nullptr);
        // Declared in the file, not inherited from the style template at load time.
        json::Value root;
        REQUIRE(json::parse(readText(e.path), root).ok);
        const auto* macros = root.get("macros");
        REQUIRE(macros != nullptr);
        REQUIRE(macros->isArray());
        CHECK(macros->size() >= kMinStyleMacros);
        CHECK(macros->size() <= kMaxMacros);
        CHECK(e.preset.macros.count == macros->size());
        CHECK(validateMacros(e.preset.macros).empty());
        for (std::size_t m = 0; m < e.preset.macros.count; ++m) CHECK(e.preset.macros.macros[m].targetCount >= 1);
    }
}

TEST_CASE("moving a shipped preset's macro changes at least one parameter monotonically", "[p3-par-003][macros][corpus]") {
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        const auto& set = e.preset.macros;
        for (std::size_t m = 0; m < set.count; ++m) {
            INFO(e.name << " macro " << set.macros[m].name());
            std::array<float, kMaxMacroTargets> prev{};
            bool moved = false, monotonic = true;
            for (int step = 0; step <= 40; ++step) {
                ParamValues in = e.preset.values; // the other knobs stay where the preset saved them
                in.set(pid::macro(static_cast<std::uint32_t>(m)), static_cast<float>(step) / 40.0f);
                ParamValues out;
                applyMacros(set, in, out);
                for (std::size_t t = 0; t < set.macros[m].targetCount; ++t) {
                    const auto& tg = set.macros[m].targets[t];
                    const float v = out.get(tg.param);
                    if (step > 0) {
                        const float d = v - prev[t];
                        const float dir = tg.to >= tg.from ? 1.0f : -1.0f;
                        monotonic = monotonic && d * dir >= 0.0f;
                        moved = moved || d != 0.0f;
                    }
                    prev[t] = v;
                }
            }
            CHECK(moved);
            CHECK(monotonic);
        }
    }
}

TEST_CASE("every named macro of a shipped preset is heard between 0 and 1", "[p5-par-004][macros][corpus]") {
    // The quietest good macro, Boost of euphoric_01, reads about 0.76 dB. The two of zaag_01 that nobody
    // could hear (D-526) read 0.17 and 0.02 dB.
    constexpr double kAudibleDb = 0.4;
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        for (std::size_t m = 0; m < e.preset.macros.count; ++m) {
            const double change = audibleChangeDb(renderKnob(e.preset, m, 0.0f), renderKnob(e.preset, m, 1.0f));
            INFO(e.name << " macro " << e.preset.macros.macros[m].name() << ": " << change << " dB");
            CHECK(change >= kAudibleDb); // false for NaN
        }
    }
}

TEST_CASE("the audibility meter can fail (controls)", "[p5-par-004][macros][corpus]") {
    const auto x = km::test::sine(1000.0, kRate, 24000, 0.5);
    CHECK(audibleChangeDb(x, x) == 0.0);
    auto louder = x;
    for (auto& v : louder) v *= 2.0f;
    CHECK(std::abs(audibleChangeDb(x, louder) - 6.02) < 0.05);
    auto broken = x;
    broken[100] = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE(audibleChangeDb(x, broken) >= 0.4);
    CHECK_FALSE(audibleChangeDb(broken, broken) >= 0.4);
}

namespace {

void checkMacroRange(const km::test::Part& part) {
    std::size_t index = 0;
    for (const auto& e : km::test::corpus()) {
        if (e.fixture || !part.has(index++)) continue;
        for (std::size_t m = 0; m < e.preset.macros.count; ++m)
            for (const float knob : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
                const auto x = renderKnob(e.preset, m, knob);
                const double level = km::test::inv::rmsDb(x), dc = km::test::inv::dcAfter100ms(x, kRate);
                const double peak = km::test::truePeakDb4x(x, kRate);
                INFO(e.name << " macro " << e.preset.macros.macros[m].name() << " at " << knob << ": rms " << level
                            << " dBFS, true peak " << peak << " dBTP, dc " << dc);
                CHECK(km::test::inv::allFinite(x));
                CHECK(level > -30.0);
                CHECK(peak <= -0.1 + 1e-3); // the ceiling every reference render is delivered under
                CHECK(dc < km::test::inv::kDcLimit);
            }
    }
}

} // namespace

TEST_CASE("a shipped preset's macros are usable over their whole range, part 1 of 2", "[p5-par-004][macros][corpus]") { checkMacroRange(km::test::thisPart()); }
TEST_CASE("a shipped preset's macros are usable over their whole range, part 2 of 2", "[p5-par-004][macros][corpus]") { checkMacroRange(km::test::thisPart()); }

TEST_CASE("a shipped preset's macros stand where its parameters are", "[p5-par-004][macros][corpus]") {
    // The file holds both the knob and the parameter it sets. They must say the same, or the preset
    // sounds different from the values written in it.
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        for (std::size_t m = 0; m < e.preset.macros.count; ++m)
            for (std::size_t t = 0; t < e.preset.macros.macros[m].targetCount; ++t) {
                const auto id = e.preset.macros.macros[m].targets[t].param;
                const float written = e.preset.values.get(id), mapped = e.effective.get(id);
                INFO(e.name << " macro " << e.preset.macros.macros[m].name() << " target " << t << ": " << written
                            << " in the file, " << mapped << " from the knob");
                CHECK(std::abs(mapped - written) <= 1e-5f * std::max(1.0f, std::abs(written)));
            }
    }
}

namespace {

/// The presets made from an accepted reference kick, the note they were accepted on, and the lowest note from which they keep
/// their attack up to 47 (contracts zaag-bundled and uptempo-bundled).
struct Fitted {
    std::string_view name;
    int home, attackFrom;
};
constexpr std::array<Fitted, 12> kFitted{{
    {"zaag_02", 32, 24},
    {"zaag_03", 29, 24},
    {"uptempo_02", 29, 24},
    {"uptempo_03", 29, 24},
    {"uptempo_04", 29, 27}, // its click thins out below, kThinMids (D-661)
    {"uptempo_05", 29, 24},
    {"uptempo_06", 29, 24},
    {"uptempo_07", 28, 24},
    {"uptempo_08", 28, 24},
    {"uptempo_09", 30, 24},
    {"uptempo_10", 30, 24},
    {"uptempo_11", 30, 24},
}};

/// uptempo_04 on notes 24 to 26: mids of the attack against the median, dB. Accepted as they read (D-661), not lower.
constexpr std::array<double, 3> kThinMids{-7.67, -5.77, -4.13};
constexpr double kThinMargin = 0.4;

/// 0 for a preset that is not in the list.
int homeNote(std::string_view name) {
    const auto f = std::find_if(kFitted.begin(), kFitted.end(), [&](const Fitted& p) { return p.name == name; });
    return f == kFitted.end() ? 0 : f->home;
}

} // namespace

TEST_CASE("no macro end of a shipped preset has a graph issue, and the fitted presets keep their level", "[p5-par-004][macros][corpus]") {
    std::size_t levels = 0;
    for (const auto& e : km::test::corpus()) {
        if (e.fixture) continue;
        const int home = homeNote(e.name); // the level rule is for the presets with one
        auto level = [&](const ParamValues& v) {
            const auto d = km::test::renderReference(v, home, 127, 150.0, kRate, true);
            REQUIRE(d.ok);
            return km::test::inv::rmsDb(d.x);
        };
        const double saved = home > 0 ? level(e.effective) : 0.0;
        for (std::size_t m = 0; m < e.preset.macros.count; ++m)
            for (const float knob : {0.0f, 1.0f}) {
                ParamValues in = e.preset.values, out;
                in.set(pid::macro(static_cast<std::uint32_t>(m)), knob);
                applyMacros(e.preset.macros, in, out);
                INFO(e.name << " macro " << e.preset.macros.macros[m].name() << " at " << knob);
                CHECK(describeGraph(out.quantised(), CurveSet{}).issues == 0);
                if (home == 0) continue;
                ++levels;
                const double change = level(out) - saved;
                INFO("level " << change << " dB from the saved kick");
                CHECK(std::abs(change) <= 4.0);
            }
    }
    CHECK(levels == 12 * 8);
}

TEST_CASE("a bundled Zaag preset keeps its attack over the play range", "[presets][corpus][attack]") {
    // A draft of zaag_02 lost its transient towards the high notes: 4.9 dB under its median (D-592).
    std::size_t kicks = 0;
    for (const auto& e : km::test::corpus()) {
        if (e.fixture || e.preset.meta.style != "zaag") continue;
        ++kicks;
        std::vector<double> body, mids;
        for (int note = 24; note <= 47; ++note) {
            const auto d = km::test::renderReference(e.effective, note, 127, 150.0, kRate, true);
            REQUIRE(d.ok);
            body.push_back(attackDb(d.x, 150.0, 1000.0));
            mids.push_back(attackDb(d.x, 1000.0, 4000.0));
        }
        const AttackSpread b = spreadOf(body), m = spreadOf(mids);
        std::printf("attack | %s | body -%.2f +%.2f dB | mids -%.2f +%.2f dB\n", e.name.c_str(), b.below, b.above, m.below, m.above);
        INFO(e.name << ": body " << b.below << " dB under and " << b.above << " dB over its median, mids " << m.below << " under");
        CHECK(keepsBody(b));
        CHECK(m.below <= kMidsDb);
    }
    CHECK(kicks >= 3);
}

TEST_CASE("a bundled Uptempo preset keeps its attack over its range", "[presets][corpus][attack]") {
    std::size_t kicks = 0;
    for (const Fitted& f : kFitted) {
        if (!f.name.starts_with("uptempo")) continue;
        const km::test::CorpusEntry* e = km::test::findEntry(f.name);
        REQUIRE(e != nullptr);
        ++kicks;
        std::vector<double> body, mids;
        for (int note = 24; note <= 47; ++note) {
            const auto d = km::test::renderReference(e->effective, note, 127, 150.0, kRate, true);
            REQUIRE(d.ok);
            body.push_back(attackDb(d.x, 150.0, 1000.0));
            mids.push_back(attackDb(d.x, 1000.0, 4000.0));
        }
        // Against the median of all 24 notes, so that the notes left out can not move it.
        const double bodyMedian = medianOf(body), midsMedian = medianOf(mids);
        for (int note = 24; note <= 47; ++note) {
            const auto i = static_cast<std::size_t>(note - 24);
            const double b = body[i] - bodyMedian, m = mids[i] - midsMedian;
            const bool keeps = keepsBody({std::max(-b, 0.0), std::max(b, 0.0)}) && -m <= kMidsDb;
            INFO(f.name << " note " << note << ": body " << b << " dB, mids " << m << " dB from the median");
            if (note >= f.attackFrom) CHECK(keeps);
            if (note >= f.attackFrom) continue;
            REQUIRE(f.name == "uptempo_04"); // the only one with an exception
            CHECK(keepsBody({std::max(-b, 0.0), std::max(b, 0.0)}));
            CHECK(m >= kThinMids[i] - kThinMargin);
            if (note == 24) CHECK_FALSE(keeps); // else take the exception out
        }
    }
    CHECK(kicks == 10);
}

TEST_CASE("the attack meter can fail (controls)", "[presets][corpus][attack]") {
    // A steady sub an octave down with a 400 Hz hit in the first 10 ms, over the play range; the hit loses 4 dB on six notes.
    auto kick = [](int note, double hitDb) {
        const double f0 = 440.0 * std::exp2((note - 69) / 12.0), hit = 0.3 * std::pow(10.0, hitDb / 20.0);
        std::vector<float> x(static_cast<std::size_t>(0.4 * kRate));
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / kRate;
            const double sub = 0.3 * std::sin(std::numbers::pi * f0 * t);
            x[i] = static_cast<float>(sub + (t < 0.010 ? hit * std::sin(2.0 * std::numbers::pi * 400.0 * t) : 0.0));
        }
        return x;
    };
    std::vector<double> even, loses;
    for (int note = 24; note <= 47; ++note) {
        even.push_back(attackDb(kick(note, 0.0), 150.0, 1000.0));
        loses.push_back(attackDb(kick(note, note >= 42 ? -4.0 : 0.0), 150.0, 1000.0));
    }
    CHECK(keepsBody(spreadOf(even)));
    CHECK_FALSE(keepsBody(spreadOf(loses)));
    const double lost = attackDb(kick(36, 0.0), 150.0, 1000.0) - attackDb(kick(36, -4.0), 150.0, 1000.0);
    INFO("4 dB less hit reads " << lost << " dB");
    CHECK(std::abs(lost - 4.0) < 0.5);
}
