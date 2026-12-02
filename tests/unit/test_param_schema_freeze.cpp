// P3-PAR-002: parameter schema freeze point. The frozen snapshot of every ID lives in the protected
// golden file tests/golden/param_schema_v1.json; renumbering, removing or re-keying a parameter fails
// here, and new parameters must be appended with a new ID and a higher `since` version.
#include "engine/Json.h"
#include "engine/ParamRegistry.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string>

using namespace km::engine;

namespace {
std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string frozenSnapshot() { return readFile(std::string(KM_GOLDEN_DIR) + "/param_schema_v1.json"); }

std::vector<ParamSpec> currentSpecs() {
    const auto all = ParamRegistry::instance().all();
    return {all.begin(), all.end()};
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& e : v) s += e + "\n";
    return s;
}
} // namespace

TEST_CASE("schema version tag matches the frozen snapshot", "[params][schema]") {
    const auto text = frozenSnapshot();
    REQUIRE_FALSE(text.empty());
    json::Value root;
    REQUIRE(json::parse(text, root).ok);
    REQUIRE(root.get("schema_version") != nullptr);
    CHECK(static_cast<int>(root.get("schema_version")->asNumber()) == 1);
    CHECK(kParamSchemaVersion >= 1);
    REQUIRE(root.get("params") != nullptr);
    CHECK(root.get("params")->size() >= 128);
}

TEST_CASE("current registry is compatible with the frozen ID snapshot", "[params][schema]") {
    const auto errors = checkSchemaCompatible(frozenSnapshot(), ParamRegistry::instance());
    INFO(joined(errors));
    CHECK(errors.empty());
}

TEST_CASE("schema snapshot export parses and lists every parameter", "[params][schema]") {
    json::Value root;
    REQUIRE(json::parse(schemaSnapshotJson(ParamRegistry::instance()), root).ok);
    CHECK(root.get("params")->size() == ParamRegistry::instance().size());
    CHECK(static_cast<std::size_t>(root.get("automatable")->asNumber()) ==
          ParamRegistry::instance().automatable().size());
}

TEST_CASE("renumbering a parameter fails the freeze check", "[params][schema]") {
    auto specs = currentSpecs();
    for (auto& p : specs)
        if (p.key == "tail.level") p.id = 1999;
    const auto errors = checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs)));
    CHECK_FALSE(errors.empty());
}

TEST_CASE("removing a parameter fails the freeze check", "[params][schema]") {
    auto specs = currentSpecs();
    std::erase_if(specs, [](const ParamSpec& p) { return p.key == "eq07.q"; });
    CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
}

TEST_CASE("re-keying or retyping a parameter fails the freeze check", "[params][schema]") {
    SECTION("key") {
        auto specs = currentSpecs();
        for (auto& p : specs)
            if (p.key == "punch.pitchStart") p.key = "punch.pitchFrom";
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
    SECTION("automatable range") {
        auto specs = currentSpecs();
        for (auto& p : specs)
            if (p.key == "shpA.drive") p.max = 60.0f;
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
    SECTION("choice order") {
        auto specs = currentSpecs();
        for (auto& p : specs)
            if (p.key == "tail.waveform") std::swap(p.choices[0], p.choices[1]);
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
}

TEST_CASE("adding a parameter appends a new ID only", "[params][schema]") {
    ParamSpec added;
    added.id = pid::fx(pid::Fx::Flanger, 20); // a free slot in the flanger section
    added.key = "flanger.spread";
    added.name = "Flanger Spread";
    added.group = "fx.flanger";
    added.min = 0.0f;
    added.max = 1.0f;
    added.def = 0.0f;
    added.step = 0.001f;
    added.automatable = true;

    SECTION("new ID with a newer since version is accepted") {
        auto specs = currentSpecs();
        added.since = 2;
        specs.push_back(added);
        // kParamSchemaVersion is still 1 in this build, so only the 'since above current' rule fires.
        const auto errors = checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs)));
        for (const auto& e : errors) CHECK(e.find("above kParamSchemaVersion") != std::string::npos);
    }
    SECTION("new ID without bumping since is rejected") {
        auto specs = currentSpecs();
        added.since = 1;
        specs.push_back(added);
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
    SECTION("a frozen key cannot move to a new ID") {
        auto specs = currentSpecs();
        added.since = 2;
        added.key = "tail.level";
        specs.push_back(added);
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
}
