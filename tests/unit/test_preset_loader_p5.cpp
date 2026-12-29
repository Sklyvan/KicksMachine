// P5-PLG-004 row 13 (docs/contracts/P5-PLG-004.md, D-486, D-551): preset files edited by hand. A key that
// stands twice is named, a broken macro entry keeps its knob, and no macro value is NaN or infinite.

#include "RetiredPresets.h"

#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"
#include "engine/PluginState.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

using namespace km::engine;

namespace {

std::size_t mentions(const std::vector<std::string>& list, std::string_view text) {
    return static_cast<std::size_t>(
        std::count_if(list.begin(), list.end(), [&](const std::string& s) { return s.find(text) != std::string::npos; }));
}

std::string joined(const std::vector<std::string>& list) {
    std::string out;
    for (const auto& s : list) out += s + "\n";
    return out;
}

/// A preset text with these members after the format.
std::string presetWith(const std::string& members) {
    return R"({"format": "kicksmachine.preset", "schema_version": 2, )" + members + "}";
}

float valueOf(const Preset& p, std::string_view key) {
    return p.values.at(*ParamRegistry::instance().indexOf(key));
}

constexpr const char* kTarget = R"({"param": "tail.level", "from": -20, "to": -10, "curve": 0})";

} // namespace

TEST_CASE("a key that stands twice is named and the last one counts", "[p5-plg-004][presets]") {
    struct Case {
        const char* members;
        const char* path;
        bool (*lastWins)(const Preset&);
    };
    const Case cases[] = {
        {R"("params": {"tail.level": -20, "punch.level": -3, "tail.level": -7})", "params.tail.level",
         [](const Preset& p) { return valueOf(p, "tail.level") == -7.0f && valueOf(p, "punch.level") == -3.0f; }},
        {R"("params": {}, "metadata": {"name": "A", "name": "B"})", "metadata.name",
         [](const Preset& p) { return p.meta.name == "B"; }},
        {R"("params": {}, "macros": [{"name": "M", "targets": [)"
         R"({"param": "punch.level", "from": -9, "to": -3}, {"param": "tail.level", "from": -20, "from": -15, "to": -10}]}])",
         "macros[0].targets[1].from",
         [](const Preset& p) { return p.macros.macros[0].targetCount == 2 && p.macros.macros[0].targets[1].from == -15.0f; }},
        {R"("params": {}, "curves": {"shpA": [[-1, -1, 0], [1, 1, 0]], "shpA": [[-1, 0, 0], [0, 0, 0], [1, 1, 0]]})",
         "curves.shpA", [](const Preset& p) { return p.curves.count[0] == 3; }},
        {R"("params": {"tail.level": -20}, "params": {"tail.level": -7})", "params",
         [](const Preset& p) { return valueOf(p, "tail.level") == -7.0f; }},
        {R"("params": {"tail.level": -20, "tail.level": -9, "tail\u002elevel": -7})", "params.tail.level", // spelled differently
         [](const Preset& p) { return valueOf(p, "tail.level") == -7.0f; }},
    };
    for (const Case& c : cases) {
        INFO(c.members);
        Preset p;
        const auto r = loadPreset(presetWith(c.members), p);
        REQUIRE(r.ok);
        INFO(joined(r.warnings));
        CHECK(c.lastWins(p));
        CHECK(mentions(r.warnings, "duplicate key") == 1u); // once per key, however often it stands there
        CHECK(mentions(r.warnings, "duplicate key '" + std::string(c.path) + "'") == 1u);

        // The same preset inside a plugin state.
        PluginState state;
        const auto s = loadState(R"({"format": "kicksmachine.state", "state_version": 2, "preset_id": "", "preset": )" +
                                     presetWith(c.members) + "}", state);
        REQUIRE(s.ok);
        CHECK(c.lastWins(state.preset));
        CHECK(mentions(s.warnings, "duplicate key") == 1u);
        CHECK(mentions(s.warnings, "duplicate key 'preset." + std::string(c.path) + "'") == 1u);
    }
    // One key in two objects is no duplicate, and what this project writes has none.
    Preset p;
    const auto twoTargets = presetWith(std::string(R"("params": {}, "macros": [{"name": "M", "targets": [)") + kTarget + ", " +
                                       kTarget + "]}]");
    CHECK(mentions(loadPreset(twoTargets, p).warnings, "duplicate") == 0u);
    for (const auto& bundled : km::test::testPresets()) {
        const auto r = loadPreset(bundled.json, p);
        REQUIRE(r.ok);
        INFO(joined(r.warnings));
        CHECK(r.warnings.empty());
        CHECK(loadPreset(savePreset(p), p).warnings.empty());
    }
}

TEST_CASE("a flood of duplicates gives a short list", "[p5-plg-004][presets]") {
    std::string members;
    for (int round = 0; round < 2; ++round)
        for (int i = 0; i < 100000; ++i) members += (members.empty() ? "\"" : ",\"") + std::to_string(i) + "\":" + std::to_string(round);
    json::Value v;
    const auto parsed = json::parse("{" + members + "}", v);
    REQUIRE(parsed.ok);
    CHECK(v.size() == 100000u);
    CHECK(v.valueAt(99999).asNumber() == 1.0);
    CHECK(parsed.duplicateKeys.size() == json::kMaxDuplicateReports);
    CHECK(parsed.moreDuplicateKeys);

    // As many as fit in a preset: 40 keys, and one key 100000 times.
    std::string some = "\"x\": {", same = "\"y\": {\"a\":0";
    for (int i = 0; i < 80; ++i) some += (i ? ",\"" : "\"") + std::to_string(i % 40) + "\":0";
    for (int i = 0; i < 100000; ++i) same += ",\"a\":0";
    Preset p;
    const auto r = loadPreset(presetWith("\"params\": {}, " + some + "}, " + same + "}"), p);
    REQUIRE(r.ok);
    CHECK(mentions(r.warnings, "duplicate key") == json::kMaxDuplicateReports + 1); // the last one: there are more
    const auto one = loadPreset(presetWith("\"params\": {}, " + same + "}"), p);
    REQUIRE(one.ok);
    CHECK(mentions(one.warnings, "duplicate key") == 1u);

    // Long keys stay short in the list, nested ones too, and are not cut inside a character.
    std::string wide = std::string(63, 'k');
    for (int i = 0; i < 20000; ++i) wide += "\xC3\xA9";
    std::string nested = "{\"a\":0,\"a\":0}";
    for (int i = 0; i < 10; ++i) nested = "{\"" + wide + "\":" + nested + "}";
    const auto deep = json::parse(nested, v);
    REQUIRE(deep.ok);
    REQUIRE(deep.duplicateKeys.size() == 1u);
    CHECK(deep.duplicateKeys[0].size() < 1000u);
    CHECK(json::parse("[\"" + deep.duplicateKeys[0] + "\"]", v).ok);
}

TEST_CASE("a refused document reports no duplicates", "[p5-plg-004][presets]") {
    json::Value v;
    const auto broken = json::parse(R"({"a": 1, "a": 2, )", v);
    CHECK_FALSE(broken.ok);
    const auto strict = json::parse(R"({"a": 1, "a": 2})", v, json::ParseOptions{.rejectDuplicateKeys = true});
    CHECK_FALSE(strict.ok); // strict files stay strict
    CHECK(broken.duplicateKeys.empty());
    CHECK(strict.duplicateKeys.empty());
}

TEST_CASE("a broken macro entry keeps its knob", "[p5-plg-004][presets]") {
    struct Case {
        const char* second;
        const char* warning;
    };
    const Case cases[] = {
        {R"({"name": "Two", "targets": []})", "has no targets"},
        {R"({"name": "Two", "targets": [{"param": "no.such"}, {"param": "macro1"}, 5]})", "has no targets"},
        {R"({"name": "Two"})", "has no targets"},
        {R"({"name": "Two", "targets": 7})", "has no targets"},
        {"null", "is not an object"},
        {"\"Two\"", "is not an object"},
        {"[]", "is not an object"},
    };
    for (const Case& c : cases) {
        INFO(c.second);
        Preset p;
        const auto r = loadPreset(
            presetWith(std::string(R"("params": {}, "macros": [{"name": "One", "targets": [{"param": "punch.level", "from": -9, "to": -3}]}, )") +
                       c.second + R"(, {"name": "Three", "targets": [)" + kTarget +
                       R"(]}, {"name": "Four", "targets": [{"param": "tok.level", "from": -30, "to": -12}]}])"),
            p);
        REQUIRE(r.ok);
        INFO(joined(r.warnings));
        CHECK(mentions(r.warnings, c.warning) == 1u);
        CHECK(mentions(r.warnings, "has no targets") + mentions(r.warnings, "is not an object") == 1u);
        REQUIRE(p.macros.count == 4);
        CHECK(p.macros.macros[1].targetCount == 0);
        CHECK(p.macros.macros[2].name() == "Three");
        ParamValues base = p.values, low, high;
        base.set(pid::macro(2), 0.0f);
        applyMacros(p.macros, base, low);
        base.set(pid::macro(2), 1.0f);
        applyMacros(p.macros, base, high);
        const auto tail = *ParamRegistry::instance().indexOf("tail.level");
        CHECK(low.at(tail) == -20.0f);
        CHECK(high.at(tail) == -10.0f);
        // Saved and loaded again it is the same preset.
        const std::string saved = savePreset(p);
        Preset again;
        REQUIRE(loadPreset(saved, again).ok);
        CHECK(again.macros.count == 4);
        CHECK(savePreset(again) == saved);
    }
    // Entries that are no objects count towards the eight knobs.
    Preset p;
    std::string many = R"("params": {}, "macros": [)";
    for (int i = 0; i < 9; ++i) many += i ? ", 1" : "1";
    const auto r = loadPreset(presetWith(many + "]"), p);
    REQUIRE(r.ok);
    CHECK(p.macros.count == kMaxMacros);
    CHECK(mentions(r.warnings, "more than 8 macros") == 1u);
}

TEST_CASE("a macro range of the wrong type is named with its path", "[p5-par-005][presets]") {
    const auto& level = *ParamRegistry::instance().find("tail.level");
    // Behind a good macro and a good target, so that no number in the path is 0.
    auto load = [&](const std::string& target, Preset& p) {
        return loadPreset(presetWith(std::string(R"("params": {}, "macros": [{"name": "One", "targets": [)") + kTarget +
                                     R"(]}, {"name": "Two", "targets": [)" + kTarget + ", " + target + "]}]"),
                          p);
    };
    for (const char* wrong : {"\"-20\"", "null", "true", "[]", "{}"})
        for (const std::string field : {"from", "to", "curve"}) {
            INFO(field << " = " << wrong);
            std::string target = R"({"param": "tail.level")";
            if (field != "from") target += R"(, "from": -20)";
            if (field != "to") target += R"(, "to": -10)";
            if (field != "curve") target += R"(, "curve": 0.5)";
            Preset p, without;
            const auto r = load(target + ", \"" + field + "\": " + wrong + "}", p);
            REQUIRE(r.ok);
            INFO(joined(r.warnings));
            CHECK(r.warnings.size() == 1u);
            CHECK(mentions(r.warnings, "macros[1].targets[1]." + field + " is not a number") == 1u);
            // The value is the one a missing field has, and a missing one is no fault.
            REQUIRE(p.macros.macros[1].targetCount == 2);
            const MacroTarget& t = p.macros.macros[1].targets[1];
            CHECK(t.from == (field == "from" ? level.min : -20.0f));
            CHECK(t.to == (field == "to" ? level.max : -10.0f));
            CHECK(t.curve == (field == "curve" ? 0.0f : 0.5f));
            const auto missing = load(target + "}", without);
            REQUIRE(missing.ok);
            CHECK(missing.warnings.empty());
            CHECK(savePreset(without) == savePreset(p));
        }
}

TEST_CASE("NaN and infinity in a macro are refused and reported", "[p5-plg-004][presets]") {
    const ParamId tail = ParamRegistry::instance().find("tail.level")->id;
    const float bad[] = {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                         -std::numeric_limits<float>::infinity()};
    struct Field {
        const char* name;
        float MacroTarget::*member;
    };
    const Field fields[] = {{"from", &MacroTarget::from}, {"to", &MacroTarget::to}, {"curve", &MacroTarget::curve}};
    for (const Field& f : fields)
        for (const float x : bad) {
            INFO(f.name << " = " << x);
            MacroTarget t{tail, -20.0f, -10.0f, 0.0f};
            t.*f.member = x;
            Macro m("Growl");
            CHECK_FALSE(m.addTarget(t));
            CHECK(m.targetCount == 0);

            MacroSet set;
            REQUIRE(m.addTarget({tail, -20.0f, -10.0f, 0.0f}));
            set.add(m);
            REQUIRE(validateMacros(set).empty());
            set.macros[0].targets[0] = t; // past addTarget()
            const auto errors = validateMacros(set);
            INFO(joined(errors));
            REQUIRE(errors.size() == 1u);
            CHECK(errors[0].find("'Growl'") != std::string::npos);
            CHECK(errors[0].find(" " + std::string(f.name) + " ") != std::string::npos);

            // Played all the same, such a mapping does nothing.
            ParamValues base, effective;
            base.set(tail, -17.0f);
            applyMacros(set, base, effective);
            CHECK(effective == base);
        }
}

TEST_CASE("macros of random bits give values in range", "[p5-plg-004][presets]") {
    static_assert(std::is_trivially_copyable_v<MacroSet>);
    const auto& reg = ParamRegistry::instance();
    std::mt19937 random(20261224);
    std::size_t moved = 0;
    for (int round = 0; round < 10000; ++round) {
        std::array<unsigned char, sizeof(MacroSet)> bits{};
        for (auto& b : bits) b = static_cast<unsigned char>(random());
        MacroSet set;
        std::memcpy(static_cast<void*>(&set), bits.data(), sizeof(set));
        if (round % 2 == 1) // a random id is almost never one of a parameter
            for (auto& m : set.macros)
                for (auto& t : m.targets) t.param = reg[random() % reg.size()].id;
        ParamValues base, effective;
        for (std::uint32_t k = 0; k < pid::kNumMacros; ++k) base.set(pid::macro(k), static_cast<float>(random() % 1001) / 1000.0f);
        applyMacros(set, base, effective);
        moved += effective == base ? 0u : 1u;
        for (std::size_t i = 0; i < reg.size(); ++i)
            if (const float v = effective.at(i); !(v >= reg[i].min && v <= reg[i].max)) FAIL("round " << round << ": " << reg[i].key << " = " << v);
        if (round % 100 == 0) CHECK_FALSE(validateMacros(set).empty()); // reads names without an end, too
    }
    CHECK(moved > 1000u);
}
