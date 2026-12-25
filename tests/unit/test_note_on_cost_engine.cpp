// The engine files every note under the key of the state it plays (docs/contracts/note-on-cost.md, row 4).
// The oracle makes the key from the preset the host holds, never from the engine.
#include "CacheHost.h"
#include "PresetCorpus.h"

#include "engine/Macros.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::cached;

namespace {

struct Session {
    ManualExecutor exec; // outlives the engine
    EngineHost host{48000.0, 128, &exec};
    Preset patch;
    double sr = 48000.0;
    std::vector<std::unique_ptr<RenderKey>> seen;

    void load(const Preset& p) {
        patch = p;
        patch.values.set(ParamRegistry::instance().find(std::string_view("voice.length"))->id, 0.1f); // short renders
        host.load(patch);
    }
    void put(const char* key, float value) {
        const auto i = ParamRegistry::instance().indexOf(std::string_view(key));
        REQUIRE(i.has_value());
        patch.values.setAt(*i, value);
        if (ParamRegistry::instance()[*i].automatable) host.set(key, value);
        else host.setInternal(key, value);
    }
    /// One note: a job under the fresh key, or a hit when that state was rendered before.
    void note(const std::string& step, int note = 29, int velocity = 127) {
        INFO(step);
        ParamValues effective;
        applyMacros(patch.macros, patch.values, effective);
        effective.set(ParamRegistry::instance().find(std::string_view("out.normalise"))->id, 0.0f); // D-537
        const auto want = std::make_unique<RenderKey>(keyOf(effective, note, velocity, sr, host.bpm, hashCurves(patch.curves)));
        const bool known = std::any_of(seen.begin(), seen.end(), [&](const auto& k) { return *k == *want; });
        const auto hits = host.engine->cacheHits(), jobs = host.engine->jobsPosted();
        host.block(128, {noteAt(5, note, velocity)});
        REQUIRE(host.engine->cacheHits() - hits == (known ? 1u : 0u));
        REQUIRE(host.engine->jobsPosted() - jobs == (known ? 0u : 1u));
        if (known) return;
        REQUIRE(exec.render());
        REQUIRE(exec.held->key() == *want);
        exec.deliver();
        host.block(128);
        seen.push_back(std::make_unique<RenderKey>(*want));
    }
};

} // namespace

TEST_CASE("every note is filed under the state it plays", "[note-on-cost][engine]") {
    const auto s = std::make_unique<Session>();
    REQUIRE(s->host.prepared);
    const auto* raw = findEntry("raw_01");
    const auto* euphoric = findEntry("euphoric_01");
    REQUIRE((raw != nullptr && euphoric != nullptr));

    s->load(raw->preset);
    s->note("first");
    s->note("again");
    s->put("shpA.drive", 7.0f);
    s->note("one parameter");
    s->put("shpA.drive", raw->preset.values.get(ParamRegistry::instance().find(std::string_view("shpA.drive"))->id));
    s->note("moved back");
    s->put("vel.timbreDepth", 1.0f);
    s->note("timbre depth");
    s->note("soft", 29, 20);
    s->note("loud", 29, 127);
    s->put("tail.lengthMode", 1.0f);
    s->note("synced");
    s->host.bpm = 174.0;
    s->note("tempo");
    s->host.bpm = 150.0;
    s->note("tempo back");
    s->note("another note", 31);

    s->put("lane1.target", static_cast<float>(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
    s->put("lane1.enabled", 1.0f);
    s->note("lane on");
    s->put("lane1.p2.value", 0.7f);
    s->note("lane breakpoint");
    s->put("lane1.depth", -0.5f);
    s->note("lane depth");
    s->put("lane1.enabled", 0.0f);
    s->note("lane off");

    const CurvePoint drawn[] = {{-1.0f, -0.5f, 0.0f}, {1.0f, 0.5f, 0.0f}};
    REQUIRE(s->patch.curves.set(0, drawn));
    s->host.load(s->patch);
    s->note("curve");
    s->patch.curves.clear(0);
    s->host.load(s->patch);
    s->note("curve removed");

    s->load(euphoric->preset);
    s->note("another preset");
    s->load(raw->preset);
    s->note("restored");
    for (std::size_t i = 0; i < ParamRegistry::instance().size(); ++i) {
        const auto& spec = ParamRegistry::instance()[i];
        if (spec.key.rfind("macro", 0) != 0) continue;
        s->put(spec.key.c_str(), spec.max);
        s->note(spec.key);
    }

    s->seen.clear(); // prepare() drops the stored renders
    s->sr = 44100.0;
    REQUIRE(s->host.prepare(s->sr, 128));
    s->note("another rate");
}
