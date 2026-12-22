// P3-PRE-001: engine preset loader and saver. Canonical JSON, every parameter and the metadata
// round-trip, versioned, tolerant of unknown and missing fields; lock-free handoff to the audio thread.
#include "engine/Json.h"
#include "engine/Preset.h"
#include "engine/TripleBuffer.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdint>
#include <random>
#include <string>
#include <thread>

using namespace km::engine;

namespace {
Preset randomPreset(std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    Preset p;
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) p.values.setAt(i, fromNormalised(reg[i], u(rng)));
    p.meta.name = "Random " + std::to_string(seed);
    p.meta.style = "zaag";
    p.meta.family = "rawstyle";
    p.meta.author = "test";
    p.meta.description = "Seeded \"random\" preset\twith escapes and unicode: \xC3\xA9";
    p.meta.verified = (seed % 2) == 0;
    p.meta.tags = {"raw", "zaag", "test"};
    p.macros = styleMacros("zaag");
    return p;
}

std::string replaceOnce(std::string s, const std::string& from, const std::string& to) {
    const auto pos = s.find(from);
    REQUIRE(pos != std::string::npos);
    s.replace(pos, from.size(), to);
    return s;
}
} // namespace

TEST_CASE("load, save, load yields byte-identical canonical JSON", "[presets]") {
    for (std::uint32_t seed : {1u, 2u, 3u, 77u}) {
        const auto a = savePreset(randomPreset(seed));
        Preset loaded;
        const auto r = loadPreset(a, loaded);
        INFO(r.error);
        REQUIRE(r.ok);
        CHECK(r.warnings.empty());
        const auto b = savePreset(loaded);
        CHECK(a == b);
        Preset again;
        REQUIRE(loadPreset(b, again).ok);
        CHECK(savePreset(again) == b);
    }
}

TEST_CASE("every parameter value and the metadata round-trip exactly", "[presets]") {
    const auto original = randomPreset(5);
    Preset loaded;
    REQUIRE(loadPreset(savePreset(original), loaded).ok);
    CHECK(loaded.values == original.values);
    CHECK(loaded.meta.name == original.meta.name);
    CHECK(loaded.meta.style == original.meta.style);
    CHECK(loaded.meta.family == original.meta.family);
    CHECK(loaded.meta.author == original.meta.author);
    CHECK(loaded.meta.description == original.meta.description);
    CHECK(loaded.meta.verified == original.meta.verified);
    CHECK(loaded.meta.tags == original.meta.tags);
    REQUIRE(loaded.macros.count == original.macros.count);
    for (std::size_t m = 0; m < original.macros.count; ++m) {
        CHECK(loaded.macros.macros[m].name() == original.macros.macros[m].name());
        REQUIRE(loaded.macros.macros[m].targetCount == original.macros.macros[m].targetCount);
        for (std::size_t t = 0; t < original.macros.macros[m].targetCount; ++t) {
            const auto& x = loaded.macros.macros[m].targets[t];
            const auto& y = original.macros.macros[m].targets[t];
            CHECK(x.param == y.param);
            CHECK(x.from == y.from);
            CHECK(x.to == y.to);
            CHECK(x.curve == y.curve);
        }
    }
}

TEST_CASE("canonical JSON is versioned, ordered by stable ID and holds parameters only", "[presets]") {
    const auto text = savePreset(Preset{});
    json::Value root;
    REQUIRE(json::parse(text, root).ok);
    CHECK(root.get("format")->asString() == "kicksmachine.preset");
    CHECK(static_cast<int>(root.get("schema_version")->asNumber()) == kParamSchemaVersion);
    const auto* params = root.get("params");
    REQUIRE(params != nullptr);
    const auto& reg = ParamRegistry::instance();
    REQUIRE(params->size() == reg.size());
    for (std::size_t i = 0; i < reg.size(); ++i) CHECK(params->keyAt(i) == reg[i].key);
    // Choice parameters are written by name, booleans as booleans.
    CHECK(params->get("tail.waveform")->asString() == "sine");
    CHECK(params->get("tail.enabled")->isBool());
}

TEST_CASE("unknown parameter IDs are ignored with a warning, missing IDs get defaults", "[presets]") {
    const std::string text = R"({
  "format": "kicksmachine.preset",
  "schema_version": 1,
  "metadata": {"name": "Partial", "style": "raw", "family": "rawstyle", "verified": false},
  "params": {"tail.level": -9.5, "future.param": 0.3, "punch.pitchStart": 40}
})";
    Preset p;
    const auto r = loadPreset(text, p);
    REQUIRE(r.ok);
    CHECK(p.values.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)) == -9.5f);
    CHECK(p.values.get(pid::layer(pid::Layer::Punch, pid::LayerSlot::PitchStart)) == 40.0f);
    const auto& reg = ParamRegistry::instance();
    CHECK(p.values.get(pid::kMasterGain) == reg.find(pid::kMasterGain)->def);
    bool warned = false;
    for (const auto& w : r.warnings) warned = warned || w.find("future.param") != std::string::npos;
    CHECK(warned);
}

TEST_CASE("unknown fields, newer schema versions and out-of-range values are tolerated", "[presets]") {
    const auto canonical = savePreset(Preset{});
    SECTION("unknown top-level and metadata fields") {
        auto text = replaceOnce(canonical, "\"metadata\": {", "\"extra\": [1, 2],\n  \"metadata\": {\"mood\": \"dark\",");
        Preset p;
        const auto r = loadPreset(text, p);
        REQUIRE(r.ok);
        CHECK(r.warnings.size() >= 2);
        CHECK(savePreset(p) == canonical);
    }
    SECTION("newer schema version loads with a warning") {
        auto text = replaceOnce(canonical, "\"schema_version\": " + std::to_string(kParamSchemaVersion),
                                "\"schema_version\": " + std::to_string(kParamSchemaVersion + 5));
        Preset p;
        const auto r = loadPreset(text, p);
        REQUIRE(r.ok);
        CHECK_FALSE(r.warnings.empty());
    }
    SECTION("out-of-range and wrongly typed values are clamped or defaulted with warnings") {
        auto text = replaceOnce(canonical, "\"tail.level\": -3", "\"tail.level\": 99");
        text = replaceOnce(text, "\"punch.level\": 0", "\"punch.level\": \"loud\"");
        Preset p;
        const auto r = loadPreset(text, p);
        REQUIRE(r.ok);
        CHECK(p.values.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)) == 12.0f);
        CHECK(p.values.get(pid::layer(pid::Layer::Punch, pid::LayerSlot::Level)) == 0.0f);
        CHECK(r.warnings.size() >= 2);
    }
    SECTION("choices by name or index, unknown choice name falls back to default") {
        auto text = replaceOnce(canonical, "\"tail.waveform\": \"sine\"", "\"tail.waveform\": \"saw\"");
        text = replaceOnce(text, "\"punch.waveform\": \"sine\"", "\"punch.waveform\": 3");
        text = replaceOnce(text, "\"tok.waveform\": \"sine\"", "\"tok.waveform\": \"kazoo\"");
        Preset p;
        const auto r = loadPreset(text, p);
        REQUIRE(r.ok);
        CHECK(p.values.getInt(pid::layer(pid::Layer::Tail, pid::LayerSlot::Waveform)) == 2);
        CHECK(p.values.getInt(pid::layer(pid::Layer::Punch, pid::LayerSlot::Waveform)) == 3);
        CHECK(p.values.getInt(pid::layer(pid::Layer::Tok, pid::LayerSlot::Waveform)) == 0);
        CHECK(r.warnings.size() == 1);
    }
    SECTION("missing metadata and macros get defaults") {
        Preset p;
        const auto r = loadPreset(R"({"params": {}})", p);
        REQUIRE(r.ok);
        CHECK(p.meta.name == "Init");
        CHECK_FALSE(r.warnings.empty()); // missing format and schema version are reported
    }
}

TEST_CASE("malformed presets are rejected and leave the target untouched", "[presets]") {
    Preset p;
    p.meta.name = "keep";
    const char* bad[] = {"", "{", "[]", "{\"params\": 3}", "{\"params\": {\"tail.level\": }}", "{\"a\":1,}",
                         "{\"format\": \"something.else\", \"params\": {}}"};
    for (const char* text : bad) {
        INFO(text);
        const auto r = loadPreset(text, p);
        CHECK_FALSE(r.ok);
        CHECK_FALSE(r.error.empty());
        CHECK(p.meta.name == "keep");
    }
}

TEST_CASE("presets never carry paths, file names or audio", "[presets][privacy]") {
    const auto canonical = savePreset(Preset{});
    const char* leaks[] = {"C:\\\\Samples\\\\kick.wav", "/srv/kicks/punch", "my_kick.wav", "loop.FLAC"};
    for (const char* leak : leaks) {
        INFO(leak);
        auto text = replaceOnce(canonical, "\"name\": \"Init\"", std::string("\"name\": \"") + leak + "\"");
        Preset p;
        CHECK_FALSE(loadPreset(text, p).ok);
    }
    Preset p;
    p.meta.description = "path D:\\packs\\x";
    std::string error;
    CHECK_FALSE(validatePresetText(p, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("JSON parser handles escapes, numbers and nesting strictly", "[presets][json]") {
    json::Value v;
    // Hoisted out of REQUIRE: MSVC's traditional preprocessor mis-tokenises a raw string inside a
    // stringizing macro argument (C2017). Same bytes as before.
    const char* const text = R"({"s": "a\"b\\c\n\u00e9\ud83d\ude00", "n": [-0.5, 1e3, 0, 12345678901]})";
    REQUIRE(json::parse(text, v).ok);
    CHECK(v.get("s")->asString() == "a\"b\\c\n\xC3\xA9\xF0\x9F\x98\x80");
    CHECK(v.get("n")->at(0).asNumber() == -0.5);
    CHECK(v.get("n")->at(1).asNumber() == 1000.0);
    CHECK(v.get("n")->at(3).asNumber() == 12345678901.0);
    for (const char* bad : {"01", "1.", ".5", "+1", "\"\\x\"", "\"\\ud800\"", "nul", "[1,]", "{\"a\" 1}", "1e999",
                            "\"tab\there\""}) {
        INFO(bad);
        CHECK_FALSE(json::parse(bad, v).ok);
    }
    std::string deep(100, '[');
    deep += std::string(100, ']');
    CHECK_FALSE(json::parse(deep, v).ok);
    CHECK(json::formatFloat(0.1f) == "0.1");
    CHECK(json::formatFloat(-3.0f) == "-3");
    CHECK(json::formatFloat(20000.0f) == "20000");
    CHECK(json::formatFloat(-0.0f) == "0");
}

TEST_CASE("JSON parser survives truncated and corrupted presets", "[presets][json]") {
    const auto text = savePreset(Preset{});
    std::mt19937 rng(1234);
    json::Value v;
    for (std::size_t cut = 0; cut < text.size(); cut += 97) (void)json::parse(text.substr(0, cut), v);
    for (int i = 0; i < 300; ++i) {
        auto t = text;
        for (int k = 0; k < 4; ++k) t[rng() % t.size()] = static_cast<char>(rng() & 0xFF);
        Preset p;
        (void)loadPreset(t, p); // must not crash or hang
    }
    SUCCEED();
}

TEST_CASE("triple buffer hands complete snapshots to the reader without locks", "[presets][handoff][threads]") {
    struct Snapshot {
        std::array<std::uint32_t, 512> v{};
    };
    TripleBuffer<Snapshot> tb;
    CHECK(std::atomic<std::uint8_t>{}.is_always_lock_free);
    constexpr std::uint32_t kWrites = 20000;
    std::atomic<bool> done{false};
    std::thread writer([&] {
        for (std::uint32_t g = 1; g <= kWrites; ++g) {
            auto& w = tb.writeBuffer();
            w.v.fill(g);
            tb.publish();
        }
        done = true;
    });
    std::uint32_t last = 0;
    bool torn = false, monotonic = true;
    while (!done.load() || tb.hasNew()) {
        if (tb.acquire()) {
            const auto& r = tb.readBuffer();
            for (auto x : r.v) torn = torn || x != r.v[0];
            monotonic = monotonic && r.v[0] > last;
            last = r.v[0];
        }
    }
    writer.join();
    CHECK_FALSE(torn);
    CHECK(monotonic);
    CHECK(last == kWrites);
}

TEST_CASE("preset handoff stays consistent with several publishing threads", "[presets][handoff][threads]") {
    // Review finding 9: setStateInformation and the preset browser can publish from different
    // threads; the producer side must be serialised.
    PresetHandoff handoff;
    constexpr int kPerThread = 3000;
    std::atomic<int> running{3};
    auto producer = [&](float base) {
        EngineSnapshot s;
        for (int g = 0; g < kPerThread; ++g) {
            const float value = base + static_cast<float>(g % 100) * 0.001f;
            for (std::size_t i = 0; i < ParamRegistry::instance().size(); ++i) s.values.setAt(i, 0.0f);
            s.values.set(pid::macro(0), value);
            s.values.set(pid::macro(1), value);
            s.values.set(pid::macro(7), value);
            handoff.publish(s);
        }
        --running;
    };
    std::thread a(producer, 0.1f), b(producer, 0.5f), c(producer, 0.8f);
    bool torn = false;
    int seen = 0;
    while (running.load() > 0 || handoff.hasNew()) {
        if (handoff.acquire()) {
            const auto& v = handoff.current().values;
            const float m0 = v.get(pid::macro(0));
            torn = torn || m0 != v.get(pid::macro(1)) || m0 != v.get(pid::macro(7));
            ++seen;
        }
    }
    a.join();
    b.join();
    c.join();
    CHECK_FALSE(torn);
    CHECK(seen > 0);
}

TEST_CASE("drawn shaper curves round-trip as point arrays", "[presets][curves]") {
    // Reviewer gap: drawn waveshaper curves need non-scalar preset storage (internal, not automatable).
    Preset p;
    const CurvePoint soft[] = {{-1.0f, -0.8f, 0.0f}, {-0.25f, -0.3f, 0.4f}, {0.0f, 0.0f, -0.2f}, {0.6f, 0.75f, 0.1f},
                               {1.0f, 0.9f, 0.0f}};
    REQUIRE(p.curves.set(0, soft));
    const CurvePoint step[] = {{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    REQUIRE(p.curves.set(3, step));
    const auto text = savePreset(p);
    Preset loaded;
    const auto r = loadPreset(text, loaded);
    REQUIRE(r.ok);
    CHECK(r.warnings.empty());
    CHECK(savePreset(loaded) == text);
    REQUIRE(loaded.curves.count[0] == 5);
    CHECK(loaded.curves.count[1] == 0);
    REQUIRE(loaded.curves.count[3] == 2);
    for (std::size_t i = 0; i < 5; ++i) {
        CHECK(loaded.curves.points[0][i].x == soft[i].x);
        CHECK(loaded.curves.points[0][i].y == soft[i].y);
        CHECK(loaded.curves.points[0][i].tension == soft[i].tension);
    }
    json::Value root;
    REQUIRE(json::parse(text, root).ok);
    REQUIRE(root.get("curves") != nullptr);
    CHECK(root.get("curves")->get("shpA")->size() == 5);
    CHECK(root.get("curves")->get("shpB") == nullptr); // empty curves are omitted

    SECTION("invalid curves are dropped with a warning") {
        auto bad = text;
        const auto pos = bad.find("[-0.25, -0.3, 0.4]");
        REQUIRE(pos != std::string::npos);
        bad.replace(pos, 18, "[-0.25, -0.3, 0.4], [-0.9, 0, 0]"); // x decreasing
        Preset q;
        const auto rq = loadPreset(bad, q);
        REQUIRE(rq.ok);
        CHECK(q.curves.count[0] == 0);
        CHECK_FALSE(rq.warnings.empty());
    }
    SECTION("curves are validated on set") {
        CurveSet cs;
        const CurvePoint one[] = {{0.0f, 0.0f, 0.0f}};
        CHECK_FALSE(cs.set(0, one));
        const CurvePoint loud[] = {{-1.0f, -5.0f, 0.0f}, {1.0f, 5.0f, 0.0f}};
        CHECK_FALSE(cs.set(1, loud));
        CHECK_FALSE(cs.set(4, step)); // only four shaper groups
    }
    SECTION("the curves enter the render key") {
        CHECK(hashCurves(p.curves) != hashCurves(CurveSet{}));
        CHECK(hashCurves(p.curves) == hashCurves(loaded.curves));
    }
}

TEST_CASE("preset handoff publishes a loaded preset to the engine snapshot", "[presets][handoff]") {
    PresetHandoff handoff;
    Preset p = randomPreset(9);
    handoff.publish(p);
    REQUIRE(handoff.acquire());
    CHECK(handoff.current().values == p.values);
    CHECK(handoff.current().macros.count == p.macros.count);
    CHECK_FALSE(handoff.acquire()); // nothing new
}
