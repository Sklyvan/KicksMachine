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
    SECTION("no longer automatable") {
        auto specs = currentSpecs();
        for (auto& p : specs)
            if (p.key == "shpA.drive") p.automatable = false;
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
    SECTION("choice order") {
        auto specs = currentSpecs();
        for (auto& p : specs)
            if (p.key == "tail.waveform") std::swap(p.choices[0], p.choices[1]);
        CHECK_FALSE(checkSchemaCompatible(frozenSnapshot(), ParamRegistry::fromSpecs(std::move(specs))).empty());
    }
}

namespace {
std::string goldenFile(const char* name) { return readFile(std::string(KM_GOLDEN_DIR) + "/" + name); }

/// Every frozen snapshot this build must stay compatible with.
std::vector<std::string> frozenSnapshots() {
    return {goldenFile("param_schema_v1.json"), goldenFile("param_schema_v2.json"), goldenFile("param_schema_v3.json")};
}

std::vector<std::string> allViolations(const ParamRegistry& reg) {
    std::vector<std::string> errors;
    for (const auto& snap : frozenSnapshots()) {
        auto e = checkSchemaCompatible(snap, reg);
        errors.insert(errors.end(), e.begin(), e.end());
    }
    auto e = checkFrozenAttributes(goldenFile("param_schema_v1_attrs.json"), reg);
    errors.insert(errors.end(), e.begin(), e.end());
    return errors;
}

template <typename F>
std::vector<std::string> violationsAfter(F&& mutate) {
    auto specs = currentSpecs();
    mutate(specs);
    return allViolations(ParamRegistry::fromSpecs(std::move(specs)));
}
} // namespace

TEST_CASE("current registry passes every frozen snapshot and the v1 attribute pin", "[params][schema]") {
    for (const auto& snap : frozenSnapshots()) REQUIRE_FALSE(snap.empty());
    REQUIRE_FALSE(goldenFile("param_schema_v1_attrs.json").empty());
    const auto errors = allViolations(ParamRegistry::instance());
    INFO(joined(errors));
    CHECK(errors.empty());
    json::Value v2;
    REQUIRE(json::parse(goldenFile("param_schema_v2.json"), v2).ok);
    CHECK(static_cast<int>(v2.get("schema_version")->asNumber()) == 2);
    json::Value v3;
    REQUIRE(json::parse(goldenFile("param_schema_v3.json"), v3).ok);
    CHECK(static_cast<int>(v3.get("schema_version")->asNumber()) == 3);
    CHECK(schemaSnapshotJson(ParamRegistry::instance()) == goldenFile("param_schema_v3.json")); // while 3 is current
    CHECK(kParamSchemaVersion == 3);
}

TEST_CASE("the freeze pins scale, since and the step of automatable parameters", "[params][schema]") {
    // Review finding 4: these changes used to pass the freeze check.
    CHECK_FALSE(violationsAfter([](auto& s) {
                    for (auto& p : s)
                        if (p.key == "eq07.freq") p.scale = ParamScale::Linear;
                }).empty());
    CHECK_FALSE(violationsAfter([](auto& s) {
                    for (auto& p : s)
                        if (p.key == "tail.level") p.step = 1.0f;
                }).empty());
    CHECK_FALSE(violationsAfter([](auto& s) {
                    for (auto& p : s)
                        if (p.key == "tail.level") p.since = 2;
                }).empty());
    CHECK_FALSE(violationsAfter([](auto& s) {
                    for (auto& p : s)
                        if (p.key == "flanger.position") p.since = 3;
                }).empty());
    // The step of an internal parameter may change (display resolution only).
    CHECK(violationsAfter([](auto& s) {
              for (auto& p : s)
                  if (p.key == "lane1.p1.time") p.step = 0.01f;
          }).empty());
}

TEST_CASE("a duplicate ID is rejected", "[params][schema]") {
    CHECK_FALSE(violationsAfter([](auto& s) {
                    ParamSpec extra = s[10];
                    extra.key = "dup.key";
                    extra.since = kParamSchemaVersion;
                    s.push_back(extra);
                }).empty());
}

TEST_CASE("schema v2 appends a chain position for every routable effect", "[params][schema]") {
    // Review finding 5: effects had a route but no order inside the chain.
    const auto& reg = ParamRegistry::instance();
    for (const char* fx : {"flanger", "ring", "disperser", "phaser", "resonator", "vocoder", "formant", "revA", "revB",
                           "mb", "transient"}) {
        INFO(fx);
        const auto* route = reg.find(std::string(fx) + ".route");
        const auto* pos = reg.find(std::string(fx) + ".position");
        REQUIRE(route != nullptr);
        REQUIRE(pos != nullptr);
        CHECK(pos->since == 2);
        CHECK_FALSE(pos->automatable);
        CHECK(pos->type == ParamType::Int);
        CHECK(pos->min == 0.0f);
        CHECK(pos->max == 7.0f);
        CHECK(pos->id == route->id + 19); // slot 20 of the effect's section
    }
    // Shaper groups and EQ bells already had positions in v1.
    CHECK(reg.find("shpA.position")->since == 1);
    CHECK(reg.find("eq01.position")->since == 1);
}

TEST_CASE("adding a parameter appends a new ID only", "[params][schema]") {
    ParamSpec added;
    added.id = pid::fx(pid::Fx::Flanger, 30); // a free slot in the flanger section (20 is flanger.position)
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
        // Against v1 the only rule that may fire is 'since above kParamSchemaVersion'.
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
