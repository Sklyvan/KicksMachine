// P1-PRE-001: the preset schema file equals the engine, and what the plugin saves is writable for the
// validator (contract docs/contracts/P1-PRE-001.md, D-287). Written before the implementation (D-226):
// tools/config/preset.schema.json does not exist yet, so the schema cases fail at their first line.
//
// Sync: the style table of the schema (x-style-families) equals styles(); the macro limits equal
// kMaxMacros, kMaxMacroTargets and kMacroNameLength; the curve limits equal kMinCurvePoints and
// kMaxCurvePoints; the schema version bound is the engine's kParamSchemaVersion. A limit changed in
// only one place fails here.
//
// Canonical: savePreset output for default values, a full preset (8 macros x 8 targets, 4 curves of 64
// points, a unicode name) and the starter mapping of every style is written to KM_PRESET_CANONICAL_DIR
// (the build tree), where the ctest `preset_canonical_valid` runs scripts/validate_presets.py over it.
// What the plugin writes must be valid, or the validator and the plugin disagree about the format.

#include "TestScratch.h"

#include "engine/Curves.h"
#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#ifndef KM_PRESET_SCHEMA_PATH
#error "KM_PRESET_SCHEMA_PATH is defined by tests/CMakeLists.txt"
#endif
#ifndef KM_PRESET_CANONICAL_DIR
#error "KM_PRESET_CANONICAL_DIR is defined by tests/CMakeLists.txt"
#endif

namespace fs = std::filesystem;
namespace json = km::engine::json;
using namespace km::engine;

namespace {

const json::Value& schemaRoot() {
    static const json::Value root = [] {
        const fs::path path(KM_PRESET_SCHEMA_PATH);
        INFO("tools/config/preset.schema.json must exist (P1-PRE-001): " << path.string());
        REQUIRE(fs::is_regular_file(path));
        json::Value v;
        const auto r = json::parse(km::test::readFileBytes(path), v);
        INFO("parse error: " << r.error);
        REQUIRE(r.ok);
        return v;
    }();
    return root;
}

/// Follows a local "$ref" ("#/$defs/name") until the node is a schema, not a reference.
const json::Value& deref(const json::Value& node) {
    const json::Value* cur = &node;
    for (int hops = 0; cur->isObject() && cur->get("$ref") && hops < 10; ++hops) {
        const std::string ref = cur->get("$ref")->asString();
        REQUIRE(ref.rfind("#/", 0) == 0);
        const json::Value* next = &schemaRoot();
        std::size_t from = 2;
        while (from <= ref.size()) {
            std::size_t to = ref.find('/', from);
            if (to == std::string::npos) to = ref.size();
            std::string part = ref.substr(from, to - from);
            for (std::size_t p; (p = part.find("~1")) != std::string::npos;) part.replace(p, 2, "/");
            for (std::size_t p; (p = part.find("~0")) != std::string::npos;) part.replace(p, 2, "~");
            next = next->get(part);
            INFO("reference " << ref << " at '" << part << "'");
            REQUIRE(next != nullptr);
            from = to + 1;
        }
        cur = next;
    }
    return *cur;
}

/// root.properties.<a>.properties.<b>... resolved through references.
const json::Value& prop(const json::Value& schema, const std::string& name) {
    const json::Value& s = deref(schema);
    const json::Value* props = s.get("properties");
    INFO("schema node has no 'properties' (looking for " << name << ")");
    REQUIRE(props != nullptr);
    const json::Value* p = props->get(name);
    INFO("property '" << name << "' is missing from the schema");
    REQUIRE(p != nullptr);
    return deref(*p);
}

std::int64_t integer(const json::Value& node, const char* key) {
    const json::Value* v = node.get(key);
    INFO("'" << key << "' is missing from the schema node");
    REQUIRE(v != nullptr);
    REQUIRE(v->isNumber());
    return static_cast<std::int64_t>(v->asNumber());
}

} // namespace

TEST_CASE("the schema's style table equals the engine's styles()", "[p1-pre-001][fast]") {
    const json::Value& root = schemaRoot();
    const json::Value* table = root.get("x-style-families");
    INFO("the schema needs a top level x-style-families object: style id to family");
    REQUIRE(table != nullptr);
    REQUIRE(table->isObject());
    const auto engine = styles();
    CHECK(table->size() == engine.size()); // no extra style, none missing
    for (std::size_t i = 0; i < engine.size() && i < table->size(); ++i) {
        INFO("style " << i << " " << engine[i].id);
        CHECK(table->keyAt(i) == engine[i].id); // same ids, same order
        CHECK(table->valueAt(i).isString());
        CHECK(table->valueAt(i).asString() == engine[i].family);
    }
    // metadata.style is an enum of exactly these ids (the schema half of the check; the family match is
    // the validator's, the schema cannot express it).
    const json::Value& style = prop(prop(root, "metadata"), "style");
    const json::Value* en = style.get("enum");
    INFO("metadata.style needs an enum of the style ids");
    REQUIRE(en != nullptr);
    REQUIRE(en->isArray());
    REQUIRE(en->size() == engine.size());
    for (std::size_t i = 0; i < engine.size(); ++i) CHECK(en->at(i).asString() == engine[i].id);
}

TEST_CASE("the schema's macro and curve limits equal the engine's", "[p1-pre-001][fast]") {
    const json::Value& root = schemaRoot();

    SECTION("macros: at most kMaxMacros, each with at most kMaxMacroTargets targets and a name of at most kMacroNameLength") {
        const json::Value& macros = prop(root, "macros");
        CHECK(integer(macros, "maxItems") == static_cast<std::int64_t>(kMaxMacros));
        const json::Value* items = macros.get("items");
        REQUIRE(items != nullptr);
        const json::Value& targets = prop(*items, "targets");
        CHECK(integer(targets, "maxItems") == static_cast<std::int64_t>(kMaxMacroTargets));
        // The name cap is the loader's buffer: a longer name would validate and then be cut (D-287).
        const json::Value& name = prop(*items, "name");
        CHECK(integer(name, "maxLength") == static_cast<std::int64_t>(kMacroNameLength));
    }
    SECTION("curves: 2 to 64 points in a group") {
        const json::Value& curves = prop(root, "curves");
        // A group is a named property (shpA..shpD), or the pattern or additional property of the object.
        const json::Value* group = nullptr;
        if (const json::Value* props = curves.get("properties"); props && props->get("shpA")) group = props->get("shpA");
        else if (const json::Value* add = curves.get("additionalProperties"); add && add->isObject()) group = add;
        else if (const json::Value* pat = curves.get("patternProperties"); pat && pat->size() > 0) group = &pat->valueAt(0);
        INFO("curves needs a schema for one group: properties.shpA, additionalProperties or patternProperties");
        REQUIRE(group != nullptr);
        const json::Value& g = deref(*group);
        CHECK(integer(g, "minItems") == static_cast<std::int64_t>(kMinCurvePoints));
        CHECK(integer(g, "maxItems") == static_cast<std::int64_t>(kMaxCurvePoints));
        if (const json::Value* props = curves.get("properties"); props && props->get("shpA")) {
            // The four engine groups, no more: closed object.
            for (const char* name : {"shpA", "shpB", "shpC", "shpD"}) CHECK(props->get(name) != nullptr);
            CHECK(props->size() == 4);
            REQUIRE(curves.get("additionalProperties") != nullptr);
            CHECK(curves.get("additionalProperties")->isBool());
            CHECK(!curves.get("additionalProperties")->asBool());
        }
    }
    SECTION("schema_version: from 1 to the engine's kParamSchemaVersion") {
        const json::Value& version = prop(root, "schema_version");
        CHECK(integer(version, "minimum") == 1);
        CHECK(integer(version, "maximum") == static_cast<std::int64_t>(kParamSchemaVersion));
    }
    SECTION("the file format string is the engine's") {
        const json::Value& format = prop(root, "format");
        INFO("format needs an enum of kPresetFormat and kPresetFormatAdding, nothing else, and no const");
        CHECK(format.get("const") == nullptr);
        const json::Value* names = format.get("enum");
        REQUIRE(names != nullptr);
        REQUIRE(names->isArray());
        REQUIRE(names->size() == 2);
        CHECK(std::set<std::string>{names->at(0).asString(), names->at(1).asString()} ==
              std::set<std::string>{kPresetFormat, kPresetFormatAdding});

        // The loader takes these two and no third one.
        json::Value doc;
        REQUIRE(json::parse(savePreset(Preset{}), doc).ok);
        Preset out;
        for (const char* name : {kPresetFormat, kPresetFormatAdding}) {
            INFO(name);
            doc.set("format", name);
            CHECK(loadPreset(json::write(doc), out).ok);
        }
        for (const char* third : {"kicksmachine.preset.1", "kicksmachine.preset.3", "kicksmachine.preset.02", "kicksmachine.preset.2.0",
                                  "kicksmachine.preset.2 ", "kicksmachine.preset.", "kicksmachine.preset2", "kicksmachine.preset ",
                                  "KicksMachine.preset", "kicksmachine.presets", "kicksmachine.state", "kicksmachine", ""}) {
            INFO("third name '" << third << "'");
            doc.set("format", third);
            CHECK_FALSE(loadPreset(json::write(doc), out).ok);
        }
        for (const json::Value& notAName : {json::Value(2), json::Value(true), json::Value(), json::Value::array()}) {
            doc.set("format", notAName);
            CHECK_FALSE(loadPreset(json::write(doc), out).ok);
        }
    }
}

TEST_CASE("what the plugin saves is written for the validator (default, full and every style)", "[p1-pre-001][fast][.canonical]") {
    const fs::path dir(KM_PRESET_CANONICAL_DIR);
    std::error_code ec;
    fs::remove_all(dir, ec); // no file of an earlier run (a renamed case must not linger); one pass, no SECTIONs
    fs::create_directories(dir);

    auto styled = [](const char* styleId) {
        Preset p;
        const StyleInfo* s = findStyle(styleId);
        REQUIRE(s != nullptr);
        p.meta.name = std::string(s->name);
        p.meta.style = s->id;
        p.meta.family = s->family;
        p.meta.verified = false;
        p.macros = styleMacros(styleId);
        return p;
    };
    auto save = [&](const std::string& stem, const Preset& p) {
        std::string error;
        INFO(stem << ": " << error);
        REQUIRE(savePresetFile(dir / (stem + ".json"), p, &error));
        REQUIRE(fs::file_size(dir / (stem + ".json")) > 100);
    };

    { // default values with a style set
        save("canonical_default", styled("zaag"));
    }
    { // a full preset: 8 macros of 8 targets, 4 curves of 64 points, a unicode name, every metadata field
        Preset p = styled("hardpsy");
        p.meta.name = "K\xC3\xA4se kick \xC3\xBC"; // UTF-8 a-umlaut and u-umlaut
        p.meta.verified = true;
        p.meta.author = "Test author";
        p.meta.description = "Eight macros, eight targets each, four curves.";
        p.meta.tags = {"hard", "test", "a_b+c.d-e"};
        const auto& reg = ParamRegistry::instance();
        std::vector<const ParamSpec*> usable;
        for (const auto& s : reg.all())
            if (s.automatable && s.type == ParamType::Float && !isMacroParam(s.id)) usable.push_back(&s);
        REQUIRE(usable.size() >= kMaxMacros * kMaxMacroTargets);
        p.macros = MacroSet{};
        for (std::size_t m = 0; m < kMaxMacros; ++m) {
            Macro macro("Macro " + std::string(1, static_cast<char>('1' + m)));
            for (std::size_t t = 0; t < kMaxMacroTargets; ++t) {
                const ParamSpec& s = *usable[m * kMaxMacroTargets + t];
                REQUIRE(macro.addTarget(MacroTarget{s.id, s.min, s.max, 0.0f}));
            }
            REQUIRE(p.macros.add(macro));
        }
        REQUIRE(p.macros.count == kMaxMacros);
        for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) {
            std::vector<CurvePoint> pts;
            for (std::size_t i = 0; i < kMaxCurvePoints; ++i) {
                const float x = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(kMaxCurvePoints - 1);
                pts.push_back(CurvePoint{x, 0.5f * x, 0.0f});
            }
            REQUIRE(p.curves.set(g, pts));
        }
        save("canonical_full", p);
    }
    { // the starter mapping of every style, as the plugin loads and saves it
        for (const auto& s : styles()) {
            INFO("style " << s.id);
            const Preset p = styled(s.id);
            REQUIRE(p.macros.count >= kMinStyleMacros);
            save(std::string("canonical_style_") + s.id, p);
        }
    }
    // Control: the engine reads back what it wrote, with no warning (the validator's invariant starts here).
    for (const auto& e : fs::directory_iterator(dir)) {
        Preset back;
        const PresetResult r = loadPresetFile(e.path(), back);
        INFO(e.path().filename().string() << ": " << r.error);
        CHECK(r.ok);
        CHECK(r.warnings.empty());
    }
}
