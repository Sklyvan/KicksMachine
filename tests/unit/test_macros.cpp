// P3-PAR-003: 4 to 8 macros per style. Mechanism, mapping format and per-style starter templates
// (data-driven mappings from the fitted sensitivities follow in Phase 6).
#include "engine/Macros.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

using namespace km::engine;

TEST_CASE("every style family declares between 4 and 8 macros", "[macros]") {
    const auto all = styles();
    CHECK(all.size() >= 37);
    std::set<std::string> ids;
    for (const auto& s : all) {
        INFO(s.id);
        CHECK(ids.insert(s.id).second);
        const auto set = styleMacros(s.id);
        CHECK(set.count >= kMinStyleMacros);
        CHECK(set.count <= kMaxMacros);
        CHECK(validateMacros(set).empty());
        std::set<std::string> names;
        for (std::size_t m = 0; m < set.count; ++m) {
            CHECK_FALSE(set.macros[m].name().empty());
            CHECK(names.insert(std::string(set.macros[m].name())).second);
            CHECK(set.macros[m].targetCount >= 1);
        }
    }
    CHECK(findStyle("zaag") != nullptr);
    CHECK(findStyle("downtempo") != nullptr);
    CHECK(findStyle("no-such-style") == nullptr);
}

TEST_CASE("macro targets are existing automatable parameters, never macros themselves", "[macros]") {
    const auto& reg = ParamRegistry::instance();
    for (const auto& s : styles()) {
        const auto set = styleMacros(s.id);
        for (std::size_t m = 0; m < set.count; ++m)
            for (std::size_t t = 0; t < set.macros[m].targetCount; ++t) {
                const auto& tg = set.macros[m].targets[t];
                const auto* spec = reg.find(tg.param);
                INFO(s.id << " macro " << m << " target " << tg.param);
                REQUIRE(spec != nullptr);
                CHECK(spec->automatable);
                CHECK(spec->group != "macro");
                CHECK(tg.from >= spec->min);
                CHECK(tg.to <= spec->max);
                CHECK(tg.to >= spec->min);
                CHECK(tg.from <= spec->max);
            }
    }
}

TEST_CASE("moving a macro changes at least one underlying parameter monotonically", "[macros]") {
    for (const auto& s : styles()) {
        const auto set = styleMacros(s.id);
        for (std::size_t m = 0; m < set.count; ++m) {
            INFO(s.id << " " << set.macros[m].name());
            ParamValues base;
            std::array<float, kMaxMacroTargets> prev{};
            bool moved = false, monotonic = true;
            for (int step = 0; step <= 20; ++step) {
                ParamValues in = base;
                in.set(pid::macro(static_cast<std::uint32_t>(m)), static_cast<float>(step) / 20.0f);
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

TEST_CASE("macro mapping semantics: from, to, curve and additive stacking", "[macros]") {
    MacroTarget t{pid::bell(1, pid::BellSlot::Freq), 300.0f, 900.0f, 0.0f};
    CHECK(macroTargetValue(t, 0.0f) == 300.0f);
    CHECK(macroTargetValue(t, 1.0f) == 900.0f);
    CHECK(macroTargetValue(t, 0.5f) == 600.0f);
    t.curve = 0.5f; // fast start
    CHECK(macroTargetValue(t, 0.5f) > 600.0f);

    MacroSet set;
    Macro growl("Growl");
    REQUIRE(growl.addTarget(t));
    Macro tilt("Tilt");
    REQUIRE(tilt.addTarget({pid::bell(1, pid::BellSlot::Freq), 0.0f, 100.0f, 0.0f}));
    REQUIRE(set.add(growl));
    REQUIRE(set.add(tilt));
    ParamValues in;
    in.set(pid::macro(0), 1.0f);
    in.set(pid::macro(1), 1.0f);
    ParamValues out;
    applyMacros(set, in, out);
    // The first mapping sets the value, later mappings to the same parameter add their offset.
    CHECK(out.get(pid::bell(1, pid::BellSlot::Freq)) == 1000.0f);
    // Unmapped parameters pass through.
    CHECK(out.get(pid::kMasterGain) == in.get(pid::kMasterGain));
}

TEST_CASE("macro set validation enforces counts and targets", "[macros]") {
    MacroSet set;
    for (int i = 0; i < 8; ++i) {
        Macro m(("M" + std::to_string(i)).c_str());
        REQUIRE(m.addTarget({pid::layer(pid::Layer::Tail, pid::LayerSlot::Level), -12.0f, 0.0f, 0.0f}));
        REQUIRE(set.add(m));
    }
    CHECK_FALSE(set.add(Macro("Ninth")));
    CHECK(validateMacros(set).empty());
    MacroSet bad;
    Macro m("Bad");
    REQUIRE(m.addTarget({pid::macro(2), 0.0f, 1.0f, 0.0f})); // a macro cannot drive a macro
    REQUIRE(bad.add(m));
    CHECK_FALSE(validateMacros(bad).empty());
}

TEST_CASE("presets without macros inherit the style template", "[macros][presets]") {
    Preset p;
    const auto r = loadPreset(R"({"format": "kicksmachine.preset", "schema_version": 1,
        "metadata": {"name": "Growler", "style": "raw", "family": "rawstyle", "verified": false}, "params": {}})",
                              p);
    REQUIRE(r.ok);
    const auto expected = styleMacros("raw");
    REQUIRE(p.macros.count == expected.count);
    bool hasGrowl = false;
    for (std::size_t m = 0; m < p.macros.count; ++m) hasGrowl = hasGrowl || p.macros.macros[m].name() == "Growl";
    CHECK(hasGrowl);
}
