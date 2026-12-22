// Evaluator acceptance checks for P3-PRE-001 and P3-PAR-003 over the real preset files (fresh-context
// evaluation, 2026-12-22). The existing round-trip test uses seeded random presets and the macro tests
// use the built-in style templates; these cases run the same acceptance lines over every file of the
// shared corpus (tests/fixtures/presets and plugin/presets, PresetCorpus.h), so a preset file added
// later is checked with no test edit.
//
// P3-PRE-001: "Load, save, load yields byte-identical canonical JSON" for every corpus file.
// P3-PAR-003: "Each style preset family declares macros; count between 4 and 8" and "Moving a macro
// changes at least one underlying parameter monotonically" for every shipped style preset.

#include "PresetCorpus.h"

#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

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
