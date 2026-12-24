// P5-PAR-005 row 1 (docs/contracts/P5-PAR-005.md): a state captured when schema
// 2 was frozen keeps loading. The two files come from
// scripts/make_frozen_files.py, not from the saver tested here, and never
// change. Every check walks what is in the files, not the registry: a parameter
// of a later schema takes its default and is none of this test's business.

#include "engine/Json.h"
#include "engine/ParamRegistry.h"
#include "engine/PluginState.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace km::engine;

namespace {

std::string frozen(const char* name) {
    const auto path = std::filesystem::path(KM_FROZEN_DIR) / "state" / name;
    INFO("a frozen file is missing or empty (scripts/make_frozen_files.py): " << path.filename().string());
    std::ifstream f(path, std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    REQUIRE_FALSE(bytes.empty());
    return bytes;
}

float at(const json::Value& object, const char* key) {
    const auto* v = object.get(key);
    REQUIRE(v != nullptr);
    return static_cast<float>(v->asNumber());
}

} // namespace

TEST_CASE("the state captured at schema v2 keeps loading", "[p5-par-005][params][schema]") {
    const std::string saved = frozen("state_v2_schema2_full.json");
    json::Value file, expected;
    REQUIRE(json::parse(saved, file).ok);
    REQUIRE(json::parse(frozen("state_v2_schema2_full.expected.json"), expected).ok);
    const json::Value& preset = *file.get("preset");

    PluginState state;
    const auto result = loadState(saved, state);
    REQUIRE(result.ok);
    for (const auto& w : result.warnings) UNSCOPED_INFO(w);
    CHECK(result.warnings.empty());
    CHECK(result.version == 2);
    CHECK(state.presetId == file.get("preset_id")->asString());
    CHECK(state.preset.meta.name == preset.get("metadata")->get("name")->asString());

    // Every parameter of schema 2, zero display steps off.
    const auto& reg = ParamRegistry::instance();
    REQUIRE(expected.size() == 580u);
    CHECK(preset.get("params")->size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        INFO(expected.keyAt(i));
        const auto index = reg.indexOf(std::string_view(expected.keyAt(i)));
        REQUIRE(index);
        const auto want = static_cast<float>(expected.valueAt(i).asNumber());
        CHECK(quantisedSteps(reg[*index], state.preset.values.at(*index)) == quantisedSteps(reg[*index], want));
        CHECK(state.preset.values.at(*index) == want); // a range that shrank would clamp both of the above
    }

    // The values before the user moved two knobs.
    REQUIRE(state.loaded);
    const json::Value& moved = *file.get("moved");
    REQUIRE(moved.size() == 2u);
    for (std::size_t i = 0; i < moved.size(); ++i) {
        const auto index = reg.indexOf(std::string_view(moved.keyAt(i)));
        REQUIRE(index);
        CHECK(state.loaded->at(*index) == static_cast<float>(moved.valueAt(i).asNumber()));
        CHECK(state.loaded->at(*index) != state.preset.values.at(*index));
    }

    const json::Value& macros = *preset.get("macros");
    REQUIRE(macros.size() == kMaxMacros);
    REQUIRE(state.preset.macros.count == kMaxMacros);
    for (std::size_t m = 0; m < macros.size(); ++m) {
        INFO("macro " << m + 1);
        const Macro& macro = state.preset.macros.macros[m];
        const json::Value& targets = *macros.at(m).get("targets");
        CHECK(macro.name() == macros.at(m).get("name")->asString());
        REQUIRE(macro.targetCount == targets.size());
        for (std::size_t t = 0; t < targets.size(); ++t) {
            CHECK(reg.find(macro.targets[t].param)->key == targets.at(t).get("param")->asString());
            CHECK(macro.targets[t].from == at(targets.at(t), "from"));
            CHECK(macro.targets[t].to == at(targets.at(t), "to"));
            CHECK(macro.targets[t].curve == at(targets.at(t), "curve"));
        }
    }

    struct Group {
        std::size_t index;
        const char* name;
    };
    const Group groups[] = {{0, "shpA"}, {2, "shpC"}};
    const json::Value& curves = *preset.get("curves");
    REQUIRE(curves.size() == 2u);
    for (const Group& group : groups) {
        INFO(group.name);
        const json::Value& points = *curves.get(group.name);
        const auto curve = state.preset.curves.curve(group.index);
        REQUIRE(curve.size() == points.size());
        for (std::size_t p = 0; p < curve.size(); ++p) {
            CHECK(curve[p].x == static_cast<float>(points.at(p).at(0).asNumber()));
            CHECK(curve[p].y == static_cast<float>(points.at(p).at(1).asNumber()));
            CHECK(curve[p].tension == static_cast<float>(points.at(p).at(2).asNumber()));
        }
    }
    CHECK(state.preset.curves.count[1] == 0);
    CHECK(state.preset.curves.count[3] == 0);

    // While schema 2 is current the file is, member for member, what this build
    // saves. A later one saves more.
    if constexpr (kParamSchemaVersion == 2 && kStateVersion == 2) CHECK(saveState(state) == json::write(file));
}
