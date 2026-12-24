// P4-ENG-002: the distance of tests/Equivalence.h and what it must catch, without the frozen values
// (contract rows 1, 4, 8, 9 and 11). The gate itself is test_equivalence.cpp.
#include "Equivalence.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cstdio>
#include <numbers>
#include <fstream>
#include <random>

using namespace km::engine;
using namespace km::test;
using namespace km::test::equivalence;
using Catch::Matchers::WithinAbs;

namespace {

std::vector<float> noise(std::size_t n, unsigned seed) {
    std::mt19937 rng(seed);
    std::vector<float> x(n);
    for (float& v : x) v = static_cast<float>(rng() % 20001u) / 10000.0f - 1.0f;
    return x;
}

std::vector<float> scaled(std::vector<float> x, double db) {
    for (float& v : x) v *= static_cast<float>(std::pow(10.0, db / 20.0));
    return x;
}

std::vector<float> delayed(const std::vector<float>& x, std::size_t by) {
    std::vector<float> y(x.size(), 0.0f);
    std::copy(x.begin(), x.end() - static_cast<std::ptrdiff_t>(by), y.begin() + static_cast<std::ptrdiff_t>(by));
    return y;
}

} // namespace

TEST_CASE("the distance reads what it should", "[p4-eng-002][engine]") {
    constexpr double sr = 48000.0;
    const auto kick = syntheticKickFixture(sr, 0.5);
    const auto white = noise(24000, 1);
    const std::vector<float> silence(kick.size(), 0.0f);
    CHECK(logSpectralDistance(kick, kick, sr).lsdDb == 0.0);
    CHECK_THAT(logSpectralDistance(white, scaled(white, 1.5), sr).lsdDb, WithinAbs(1.5, 0.01));
    // A kick has bins that cross the floor, which a gain cannot move by its full amount.
    CHECK_THAT(logSpectralDistance(kick, scaled(kick, 1.5), sr).lsdDb, WithinAbs(1.5, 0.05));
    CHECK_THAT(logSpectralDistance(scaled(kick, -40.0), scaled(kick, -38.5), sr).lsdDb,
               WithinAbs(logSpectralDistance(kick, scaled(kick, 1.5), sr).lsdDb, 1e-3));

    const auto other = scaled(delayed(kick, 100), -2.0);
    CHECK_THAT(logSpectralDistance(kick, other, sr).lsdDb, WithinAbs(logSpectralDistance(other, kick, sr).lsdDb, 1e-9));
    CHECK(logSpectralDistance(silence, silence, sr).lsdDb == 0.0);
    CHECK_FALSE(logSpectralDistance(silence, kick, sr).ok());
    CHECK_FALSE(logSpectralDistance(kick, silence, sr).ok());
    CHECK_FALSE(logSpectralDistance({}, {}, sr).ok());
    auto broken = kick;
    broken[1000] = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE(logSpectralDistance(kick, broken, sr).ok());
    CHECK_FALSE(logSpectralDistance(kick, std::vector<float>(kick.begin(), kick.end() - 1), sr).ok());
    CHECK(std::isinf(logSpectralDistance(kick, broken, sr).lsdDb)); // and never passes a threshold
    for (const std::size_t size : kSizes) CHECK(logSpectralDistance(white, delayed(white, size / 4), sr).lsdDb > 4.0 * kLsdCapDb);

    // A defect in one place is read there and is not thinned out by the rest.
    for (std::size_t region = 0; region < 3; ++region) {
        INFO(kRegions[region]);
        const std::size_t from = region == 0 ? 0 : region == 1 ? 2400 : 9600, to = region == 0 ? 480 : region == 1 ? 4800 : 24000;
        auto x = white;
        for (std::size_t i = from; i < to; ++i) x[i] *= 1.5f;
        const auto d = logSpectralDistance(white, x, sr);
        CHECK(d.lsdDb > kLsdCapDb);
        double inside = 0.0;
        for (const auto& row : d.cells) inside = std::max(inside, std::isnan(row[region]) ? 0.0 : row[region]);
        CHECK(inside == d.lsdDb);
    }
    // Sound where the reference has none.
    auto ghost = kick;
    std::fill(ghost.begin() + 12000, ghost.end(), 0.0f);
    CHECK(logSpectralDistance(kick, ghost, sr).lsdDb > 4.0 * kLsdCapDb);
    CHECK(logSpectralDistance(ghost, kick, sr).lsdDb > 4.0 * kLsdCapDb);
}

TEST_CASE("the distance leaves out what is below the band", "[p4-eng-002][engine]") {
    // D-549: a slow wave no one hears, as the live bus clipper leaves one behind.
    constexpr double sr = 48000.0;
    const auto kick = heardLive(committedPresets().front()->effective, Note{});
    REQUIRE(kick.size() > 9600);
    auto wave = [&](double hz) {
        auto x = kick;
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] += static_cast<float>(0.05 * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
        return x;
    };
    const double below = heardDistance(kick, wave(5.0), sr).lsdDb, inside = heardDistance(kick, wave(60.0), sr).lsdDb;
    INFO(below << " and " << inside << " dB, without the stage " << logSpectralDistance(kick, wave(5.0), sr).lsdDb);
    CHECK(below < 0.5 * logSpectralDistance(kick, wave(5.0), sr).lsdDb);
    CHECK(inside > kLsdCapDb);
    std::printf("5 Hz %.3f (without the stage %.3f), 60 Hz %.3f\n", below, logSpectralDistance(kick, wave(5.0), sr).lsdDb, inside);
    // The stage takes nothing else away and hides no broken signal.
    CHECK(heardDistance(kick, kick, sr).lsdDb == 0.0);
    CHECK(std::abs(heardDistance(kick, scaled(kick, 1.5), sr).lsdDb - 1.5) < 0.05);
    CHECK_FALSE(heardDistance(kick, {}, sr).ok());
    CHECK_FALSE(heardDistance({}, {}, sr).ok());
    auto broken = kick;
    broken[1000] = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE(heardDistance(kick, broken, sr).ok());
}

TEST_CASE("defects the gate must catch", "[p4-eng-002][engine]") {
    // Read against the cap: what the frozen threshold can be at most.
    const auto presets = committedPresets();
    REQUIRE(presets.size() >= 6);
    for (const auto* e : presets) {
        const Note f1{};
        const ParamValues& v = e->effective;
        const auto reference = heardReference(v, f1);
        REQUIRE(reference.ok);
        const auto live = heardLive(v, f1);
        // Against the live render without the defect too: where live is over the cap by itself, the
        // distance to the reference alone would pass with nothing planted.
        std::printf("%-14s %-42s %6.3f dB\n", e->name.c_str(), "no defect", heardDistance(live, reference.x, f1.rate).lsdDb);
        auto check = [&](const char* what, const std::vector<float>& planted, const std::vector<float>& against) {
            const auto d = heardDistance(planted, against, f1.rate);
            const auto own = heardDistance(planted, live, f1.rate);
            INFO(e->name << ", " << what << ": " << d.lsdDb << " dB");
            CHECK(d.ok());
            CHECK(d.lsdDb > kLsdCapDb);
            CHECK(own.ok());
            CHECK(own.lsdDb > kStopRuleDb); // the gate asks for more than the frozen value
            std::printf("%-14s %-42s %6.3f dB, by itself %6.3f\n", e->name.c_str(), what, d.lsdDb, own.lsdDb);
        };
        check("tail 10 cents sharp", heardLive(with(v, "tail.fine", v.at(indexOf("tail.fine")) + 10.0f), f1), reference.x);
        const char* attack = v.at(indexOf("punch.enabled")) > 0.5f ? "punch.enabled" : "tok.enabled";
        if (v.at(indexOf(attack)) > 0.5f) check(attack, heardLive(with(v, attack, 0.0f), f1), reference.x);
        check("bus drive +1 dB", heardLive(with(v, "busClip.drive", v.at(indexOf("busClip.drive")) + 1.0f), f1), reference.x);
        check("1 ms late", delayed(live, 48), reference.x);
        check("+1.5 dB", scaled(live, 1.5), reference.x);
        const auto& routes = ParamRegistry::instance()[indexOf("disperser.route")].choices;
        // On the bus: the tail chain of zaag_01 is full, a block more is dropped.
        const auto bus = static_cast<float>(std::find(routes.begin(), routes.end(), "bus") - routes.begin());
        const ParamValues dispersed =
            with(with(with(v, "disperser.enabled", 1.0f), "disperser.stages", 128.0f), "disperser.route", bus);
        const auto graph = describeGraph(dispersed, CurveSet{});
        REQUIRE((graph.warnings & kWarnLiveStagesReduced) != 0u);
        REQUIRE((graph.issues & kIssueChainTooLong) == 0u);
        const auto all = heardReference(dispersed, f1);
        REQUIRE(all.ok);
        check("disperser at 128 stages, live runs 32", heardLive(dispersed, f1), all.x);
    }
}

TEST_CASE("the test applies the renderer's subsonic stage, not a look-alike", "[p4-eng-002][engine]") {
    std::size_t compared = 0;
    for (const auto& e : corpus()) {
        INFO(e.name);
        const Note f1{};
        const auto product = heardReference(e.effective, f1);
        REQUIRE(product.ok);
        if (product.report.maxGainReductionDb > 0.0 || product.report.normalised || e.silentByDesign()) continue;
        auto mine = timbre(e.effective, RenderQuality::Reference, f1);
        subsonicStage(mine, f1.rate);
        CHECK(firstDifference(mine, product.x) == -1);
        ++compared;
    }
    CHECK(compared >= 3);
}

TEST_CASE("the equivalence section of tolerances.json is read strictly", "[p4-eng-002][p4-har-001]") {
    auto read = [](const std::string& section) {
        return golden::parseTolerances(R"({"format":"kicksmachine.golden_tolerances","version":1,"default":{"max_abs":1e-4})" +
                                       (section.empty() ? "" : ",\"equivalence\":" + section) + "}");
    };
    const auto none = read("");
    REQUIRE(none.ok);
    CHECK_FALSE(none.equivalence.has_value());
    CHECK_FALSE(frozenFrom(none).error.empty());

    const auto good = read(R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"D-475","dsp_version":7})");
    REQUIRE(good.ok);
    const auto frozen = frozenFrom(good);
    CHECK(frozen.error.empty());
    CHECK(frozen.value.lsdDb == 0.5);
    CHECK(frozen.value.peakAbs == 0.01);
    CHECK(frozen.value.decision == "D-475");
    CHECK(frozen.value.dspVersion == 7);

    for (const char* bad : {
             "3", "{}", R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"D-475"})",
             R"({"lsd_db":0,"peak_abs":0.01,"decision":"D-475","dsp_version":7})",
             R"({"lsd_db":-1,"peak_abs":0.01,"decision":"D-475","dsp_version":7})",
             R"({"lsd_db":"0.5","peak_abs":0.01,"decision":"D-475","dsp_version":7})",
             R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"later","dsp_version":7})",
             R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"D-","dsp_version":7})",
             R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"D-475","dsp_version":7.5})",
             R"({"lsd_db":0.5,"peak_abs":0.01,"decision":"D-475","dsp_version":7,"note":1})",
             R"({"lsd_db":0.5,"lsd_db":0.6,"peak_abs":0.01,"decision":"D-475","dsp_version":7})",
         }) {
        INFO(bad);
        CHECK_FALSE(read(bad).ok);
    }
    for (const char* over : {R"({"lsd_db":1.01,"peak_abs":0.01,"decision":"D-475","dsp_version":7})",
                             R"({"lsd_db":0.5,"peak_abs":0.0101,"decision":"D-475","dsp_version":7})"}) {
        INFO(over);
        CHECK_FALSE(frozenFrom(read(over)).error.empty());
    }
}

TEST_CASE("the calibration run refuses to write into the protected folder", "[p4-eng-002][p4-har-001]") {
    const std::filesystem::path guarded(KM_GOLDEN_DIR);
    CHECK(insideGolden(guarded / "tolerances.json", guarded));
    CHECK(insideGolden(guarded / "new" / "x.json", guarded));
    CHECK(insideGolden(guarded / ".." / guarded.filename() / "x.json", guarded));
    CHECK_FALSE(insideGolden(guarded / ".." / "x.json", guarded));
    CHECK_FALSE(insideGolden(KM_CALIBRATION_FILE, guarded));

    // Links from outside, on a folder of its own. Where the system refuses to make one, there is none to follow.
    const auto base = std::filesystem::temp_directory_path() / ("km_guarded_" + std::to_string(std::random_device{}()));
    const auto kept = base / "kept";
    std::filesystem::create_directories(kept);
    std::ofstream(kept / "old.json") << "{}";
    std::error_code ec;
    std::filesystem::create_symlink(kept / "new.json", base / "dangling.json", ec);
    if (!ec) CHECK(insideGolden(base / "dangling.json", kept));
    std::filesystem::create_hard_link(kept / "old.json", base / "hard.json", ec);
    if (!ec) CHECK(insideGolden(base / "hard.json", kept));
    CHECK_FALSE(insideGolden(base / "plain.json", kept));
    std::filesystem::remove_all(base);
}
