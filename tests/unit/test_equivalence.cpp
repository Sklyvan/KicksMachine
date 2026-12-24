// P4-ENG-002 with P4-HAR-001: live against reference inside the frozen
// tolerance. The thresholds come from the protected tolerances.json and nowhere
// else; no literal here (test_equivalence_freeze.py reads this file). Cases
// that need them fail until the freeze.
#include "Equivalence.h"
#include "engine/Json.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <fstream>

using namespace km::engine;
using namespace km::test;
using namespace km::test::equivalence;

namespace {

golden::EquivalenceTolerance frozen() {
    const auto f = frozenFrom(golden::loadTolerancesFile(std::filesystem::path(KM_GOLDEN_DIR) / "tolerances.json"));
    INFO(f.error);
    REQUIRE(f.error.empty());
    return f.value;
}

std::vector<const CorpusEntry*> presets() {
    const auto all = committedPresets();
    REQUIRE(all.size() >= 6);
    for (const auto* e : all) REQUIRE((e->load.ok && e->load.warnings.empty()));
    return all;
}

struct Reading {
    Distance heard;
    CleanPeaks clean;
    double levelDb = 0.0;
};
Reading read(const ParamValues& v, const Note& n, RenderQuality q = RenderQuality::Live) {
    const auto live = heardLive(v, n, q);
    const auto reference = heardReference(v, n);
    REQUIRE(reference.ok);
    return {logSpectralDistance(live, reference.x, n.rate), cleanPeaks(v, n, q), levelDifferenceDb(live, reference.x)};
}

constexpr int kNotes[] = {29, 33, 36, 43}; // F1, A1, C2, G2

} // namespace

TEST_CASE("the frozen thresholds come from tolerances.json", "[p4-eng-002][p4-har-001][engine]") {
    const auto t = frozen();
    CHECK(t.lsdDb <= kLsdCapDb);
    CHECK(t.peakAbs <= kPeakCap);
}

TEST_CASE("every preset at F1, A1, C2, G2 is inside the frozen tolerance", "[p4-eng-002][engine]") {
    const auto t = frozen();
    for (const auto* e : presets())
        for (const int note : kNotes) {
            const auto r = read(e->effective, Note{note});
            INFO(e->name << " note " << note << " on " << golden::platformTag() << ": " << r.heard.lsdDb
                         << " dB, clean peak " << r.clean.staged);
            CHECK(r.heard.ok());
            CHECK(r.heard.lsdDb <= t.lsdDb);
            CHECK(r.clean.staged <= t.peakAbs);
        }
}

TEST_CASE("the smallest defects are above the frozen tolerance by themselves", "[p4-eng-002][engine]") {
    // Against the live render without the defect: what live already differs by must not help.
    const auto t = frozen();
    for (const auto* e : presets()) {
        const auto live = heardLive(e->effective, Note{});
        const auto drive = e->effective.at(indexOf("busClip.drive"));
        const auto gain = static_cast<float>(std::pow(10.0, 1.5 / 20.0));
        auto louder = live;
        for (float& x : louder) x *= gain;
        INFO(e->name);
        CHECK(logSpectralDistance(louder, live, Note{}.rate).lsdDb > t.lsdDb);
        CHECK(logSpectralDistance(heardLive(with(e->effective, "busClip.drive", drive + 1.0f), Note{}), live, Note{}.rate).lsdDb > t.lsdDb);
    }
}

TEST_CASE("clean layers stay under -40 dBFS with the stage on both sides", "[p4-eng-002][engine]") {
    const auto t = frozen();
    for (const char* name : {"layer_tail_sine_beats", "layer_rumble_fixed_c1", "all_layers_default"}) {
        const auto* e = findEntry(name);
        REQUIRE(e != nullptr);
        const auto peaks = cleanPeaks(e->effective, Note{});
        INFO(name << ": " << peaks.staged << ", without the stage " << peaks.raw);
        CHECK(peaks.staged <= t.peakAbs);
    }
}

TEST_CASE("a note above fixed note + 12 on repitched presets", "[p4-eng-002][engine]") {
    const auto t = frozen();
    std::size_t tried = 0;
    for (const auto* e : presets()) {
        if (e->effective.at(indexOf("tail.repitch")) < 0.5f) continue;
        const auto r = read(e->effective, Note{60});
        INFO(e->name << ": " << r.heard.lsdDb << " dB, clean peak " << r.clean.staged);
        CHECK(r.heard.ok());
        CHECK(r.heard.lsdDb <= t.lsdDb);
        CHECK(r.clean.staged <= t.peakAbs);
        ++tried;
    }
    CHECK(tried > 0);
}

TEST_CASE("every committed preset is inside the equivalence domain", "[p4-eng-002][engine]") {
    // D-474: nothing the live path must reduce, whichever single macro is at
    // whichever end.
    for (const auto* e : presets()) {
        std::vector<std::pair<std::string, ParamValues>> settings{{"as saved", e->effective}};
        for (std::uint32_t m = 0; m < e->preset.macros.count; ++m)
            for (const float at : {0.0f, 1.0f}) {
                ParamValues values = e->preset.values, effective;
                values.setAt(indexOf("macro" + std::to_string(m + 1)), at);
                applyMacros(e->preset.macros, values, effective);
                settings.emplace_back("macro " + std::to_string(m + 1) + " at " + std::to_string(at), effective);
            }
        for (const auto& [what, v] : settings) {
            INFO(e->name << ", " << what);
            CHECK(describeGraph(v, e->preset.curves).warnings == kWarnNone);
            CHECK((v.at(indexOf("disperser.enabled")) < 0.5f || v.at(indexOf("disperser.stages")) <= 32.0f));
            CHECK(v.at(indexOf("out.normalise")) < 0.5f);
        }
    }
}

// ctest runs no hidden case: km_equivalence_tests "[calibrate]". Writes
// KM_CALIBRATION_FILE, or the path in the environment variable of that name;
// the drafts of docs/drafts/presets are read too and marked.
TEST_CASE("calibration readings", "[.calibrate]") {
    const std::string other = envValue("KM_CALIBRATION_FILE");
    const std::filesystem::path out(other.empty() ? std::string(KM_CALIBRATION_FILE) : other);
    REQUIRE_FALSE(insideGolden(out, KM_GOLDEN_DIR));
    std::vector<CorpusEntry> entries;
    for (const auto* e : presets()) entries.push_back(*e);
    const std::size_t bundled = entries.size();
    for (const auto& path : listJson(KM_PRESET_DRAFT_DIR)) entries.push_back(loadCorpusEntry(path, false));

    json::Value rows = json::Value::array();
    auto number = [](double x) { return std::isfinite(x) ? json::Value(x) : json::Value(); };
    auto add = [&](const CorpusEntry& e, bool draft, const Note& n, RenderQuality q) {
        INFO(e.name);
        REQUIRE((e.load.ok && e.load.warnings.empty()));
        const auto r = read(e.effective, n, q);
        json::Value row = json::Value::object();
        row.set("preset", e.name);
        row.set("draft", draft);
        row.set("note", static_cast<double>(n.note));
        row.set("rate", n.rate);
        row.set("quality", qualityName(q));
        json::Value cells = json::Value::array();
        for (const auto& size : r.heard.cells)
            for (const double cell : size) cells.push(number(cell));
        row.set("cells", std::move(cells));
        row.set("lsd_db", number(r.heard.lsdDb));
        row.set("level_db", number(r.levelDb));
        row.set("peak_abs", number(r.clean.staged));
        row.set("raw_peak", number(r.clean.raw));
        rows.push(std::move(row));
        std::printf("%-22s %3d %6.0f %-6s lsd %6.3f level %+6.3f peak %.5f raw %.5f |", e.name.c_str(), n.note, n.rate,
                    qualityName(q), r.heard.lsdDb, r.levelDb, r.clean.staged, r.clean.raw);
        for (const auto& size : r.heard.cells)
            for (const double cell : size) std::printf(" %6.3f", cell);
        std::printf("\n");
    };
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const bool draft = i >= bundled;
        std::vector<int> notes(std::begin(kNotes), std::end(kNotes));
        if (e.name.starts_with("uptempo")) notes.insert(notes.end(), {38, 42, 46}); // D2 to A#2, where it is played
        for (const int note : notes) add(e, draft, Note{note}, RenderQuality::Live);
        for (const auto q : {RenderQuality::Eco, RenderQuality::LiveHq}) add(e, draft, Note{}, q);
        for (const double rate : {44100.0, 96000.0}) add(e, draft, Note{29, rate}, RenderQuality::Live);
        add(e, draft, Note{60}, RenderQuality::Live);
    }
    json::Value root = json::Value::object();
    root.set("format", "kicksmachine.equivalence_calibration");
    root.set("platform", golden::platformTag());
    root.set("dsp_version", static_cast<double>(KM_DSP_VERSION));
    root.set("readings", std::move(rows));
    std::ofstream(out, std::ios::binary) << json::write(root) << "\n";
    std::printf("written: %s\n", out.filename().string().c_str());
}
