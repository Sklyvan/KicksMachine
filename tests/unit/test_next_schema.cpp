// P5-PAR-005 row 3, second half (D-555): what is saved now gives the same host
// values in a later release that has more parameters. This program is that
// release: its ParamRegistry.cpp is compiled with KM_NEXT_SCHEMA_PARAMS, which
// adds the parameters below to the process-wide registry everything reads. They
// stand before, between and after the present ones, so every dense index and
// host slot moves.

#include "RetiredPresets.h"

#include "engine/HostParams.h"
#include "engine/Json.h"
#include "engine/ParamRegistry.h"
#include "engine/PluginState.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace km::engine;

namespace km::engine {
void addNextSchemaParams(std::vector<ParamSpec>& specs) {
    auto add = [&](ParamId id, const char* key, float def, bool automatable) {
        ParamSpec p;
        p.id = id;
        p.key = p.name = key;
        p.group = "next";
        p.min = -2.0f;
        p.max = 2.0f;
        p.def = def;
        p.automatable = automatable;
        p.since = 4;
        specs.push_back(p);
    };
    add(8, "next.first", 0.25f, true);
    add(1399, "next.inner", -1.5f, false);
    add(3999, "next.middle", 1.75f, true);
    add(7009, "next.last", -0.5f, true);
}
} // namespace km::engine

namespace {

std::string bytesOf(const std::filesystem::path& path) {
    INFO("cannot read " << path.filename().string());
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

using HostValues = std::map<std::string, float>;

/// Host parameter to plain value, as a restore writes them.
HostValues hostValues(const PluginState& state) {
    const LoadPlan plan = Session::planOf(state.preset);
    REQUIRE(plan.hostValues.size() == hostParams().size());
    HostValues out;
    for (std::size_t i = 0; i < plan.hostValues.size(); ++i) out[hostParams()[i].id] = plan.hostValues[i];
    return out;
}

struct Saved {
    std::string name, bytes;
    std::map<std::string, float> expected;
};

/// The states of earlier releases, and every bundled preset as a state of the
/// present format.
std::vector<Saved> savedStates() {
    std::vector<Saved> all;
    for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(KM_FROZEN_DIR) / "state")) {
        const std::string name = file.path().filename().string();
        if (name.ends_with(".expected.json")) continue;
        auto beside = file.path();
        json::Value expected;
        REQUIRE(json::parse(bytesOf(beside.replace_extension(".expected.json")), expected).ok);
        Saved s{name, bytesOf(file.path()), {}};
        for (std::size_t i = 0; i < expected.size(); ++i)
            s.expected[expected.keyAt(i)] = static_cast<float>(expected.valueAt(i).asNumber());
        all.push_back(std::move(s));
    }
    REQUIRE(all.size() >= 2u);
    for (const auto& bundled : km::test::testPresets()) {
        const std::string id(bundled.id), text(bundled.json);
        Saved s{id,
                R"({"format": "kicksmachine.state", "state_version": 2, "preset_id": ")" + id + R"(", "preset": )" +
                    text + "}",
                {}};
        json::Value preset;
        REQUIRE(json::parse(text, preset).ok);
        const json::Value& params = *preset.get("params");
        for (std::size_t i = 0; i < params.size(); ++i)
            if (params.valueAt(i).isNumber())
                s.expected[params.keyAt(i)] = static_cast<float>(params.valueAt(i).asNumber());
        all.push_back(std::move(s));
    }
    return all;
}

} // namespace

TEST_CASE("the next schema has parameters in new places", "[p5-par-005][params][schema]") {
    const auto& reg = ParamRegistry::instance();
    std::size_t added = 0, addedHost = 0;
    for (const auto& p : reg.all()) added += p.group == "next" ? 1u : 0u;
    for (const auto& p : hostParams()) addedHost += reg[p.index].group == "next" ? 1u : 0u;
    CHECK(added == 4u);
    CHECK(addedHost == 3u);
    CHECK(hostParams()[4].id == "next.first");
    CHECK(hostParams().back().id == "next.last");
}

TEST_CASE("a state saved now gives the same host values in the next schema", "[p5-par-005][params][schema]") {
    const auto& reg = ParamRegistry::instance();
    for (const Saved& saved : savedStates()) {
        INFO(saved.name);
        PluginState state;
        const auto result = loadState(saved.bytes, state);
        REQUIRE(result.ok);
        for (const auto& w : result.warnings) UNSCOPED_INFO(w);
        CHECK(result.warnings.empty());

        const HostValues host = hostValues(state);
        std::size_t compared = 0;
        for (const auto& [key, want] : saved.expected) {
            INFO(key);
            const auto index = reg.indexOf(std::string_view(key));
            REQUIRE(index);
            const ParamSpec& spec = reg[*index];
            CHECK(quantisedSteps(spec, state.preset.values.at(*index)) == quantisedSteps(spec, want));
            if (!spec.automatable) continue;
            ++compared;
            CHECK(quantisedSteps(spec, host.at(key)) == quantisedSteps(spec, want));
        }
        CHECK(compared >= 100u);
        CHECK(host.at("next.first") == 0.25f);
        CHECK(host.at("next.middle") == 1.75f);
        CHECK(host.at("next.last") == -0.5f);

        // Saved by that release and opened again: the new parameters are in it,
        // nothing else moved.
        state.preset.values.set(3999, -1.25f);
        const std::string newer = saveState(state);
        PluginState again;
        REQUIRE(loadState(newer, again).ok);
        HostValues changed = host;
        changed["next.middle"] = -1.25f;
        CHECK(hostValues(again) == changed);
        CHECK(saveState(again) == newer);
    }
}
