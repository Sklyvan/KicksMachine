// P5-PAR-001: the host parameter list built from the registry, and how host values reach the voice
// through the facade (docs/contracts/P5-PAR-001.md, D-422).

#include "EngineHost.h"

#include <catch2/catch_test_macros.hpp>

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <set>
#include <thread>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

const ParamRegistry& reg() { return ParamRegistry::instance(); }

/// What the contract says the facade's effective values are.
ParamValues expectedEffective(const EngineSnapshot& base, const std::vector<float>& host) {
    ParamValues b = base.values;
    const auto list = hostParams();
    for (std::size_t i = 0; i < list.size(); ++i) b.setAt(list[i].index, host[i]);
    ParamValues effective;
    applyMacros(base.macros, b, effective);
    return effective;
}

/// First registry key at which two snapshots differ, or empty.
std::string firstDifferentKey(const ParamValues& a, const ParamValues& b) {
    for (std::size_t i = 0; i < reg().size(); ++i)
        if (!(a.at(i) == b.at(i))) return reg()[i].key;
    return {};
}

float unit(std::mt19937& rng) { return static_cast<float>(rng() % 100001) / 100000.0f; }

float hostile(std::mt19937& rng) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInf = std::numeric_limits<float>::infinity();
    const float values[] = {kNan,    -kNan,    kInf,     -kInf,    1e30f,   -1e30f,    -0.0f,
                            FLT_MAX, -FLT_MAX, FLT_MIN,  1e-45f,   1e6f,    -1e6f,     20000.5f,
                            -61.0f,  12.5f,    128.0f,   -1.0f};
    return values[rng() % std::size(values)];
}

} // namespace

TEST_CASE("the host list is the automatable registry", "[p5-par-001][hostparams]") {
    const auto list = hostParams();
    CHECK(list.size() == reg().automatable().size());
    CHECK(list.size() >= 208); // schema v2; frozen parameters are never removed
    CHECK(list.size() <= kMaxAutomatable);
}

TEST_CASE("every automatable entry appears once, in ID order, under its key", "[p5-par-001][hostparams]") {
    const auto list = hostParams();
    REQUIRE(list.size() == reg().automatable().size());
    std::set<std::string> ids;
    ParamId previous = 0;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const HostParam& p = list[i];
        REQUIRE(p.index == reg().automatable()[i]);
        const ParamSpec& spec = reg()[p.index];
        INFO(spec.key);
        CHECK(spec.automatable);
        CHECK(p.id == spec.key);
        CHECK(p.name == spec.name);
        CHECK(ids.insert(p.id).second);
        CHECK(spec.id > previous);
        previous = spec.id;
        if (spec.unit == ParamUnit::None) CHECK(p.unit.empty());
        else CHECK_FALSE(p.unit.empty());
        if (spec.unit == ParamUnit::Decibels) CHECK(p.unit == "dB");
        if (spec.unit == ParamUnit::Hertz) CHECK(p.unit == "Hz");
        if (spec.type == ParamType::Float) CHECK(p.numSteps == 0);
        else CHECK(p.numSteps == static_cast<int>(spec.max - spec.min) + 1);
    }
    // Same list on a second call and from other threads.
    CHECK(hostParams().data() == list.data());
    const HostParam* a = nullptr;
    const HostParam* b = nullptr;
    std::thread ta([&] { a = hostParams().data(); });
    std::thread tb([&] { b = hostParams().data(); });
    ta.join();
    tb.join();
    CHECK(a == list.data());
    CHECK(b == list.data());
}

TEST_CASE("normalised and plain values round-trip for every entry", "[p5-par-001][hostparams]") {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    for (const HostParam& p : hostParams()) {
        const ParamSpec& spec = reg()[p.index];
        INFO(spec.key);
        CHECK(hostFromNormalised(p, 0.0f) == spec.min);
        CHECK(hostFromNormalised(p, 1.0f) == spec.max);
        float previous = spec.min;
        int bad = 0;
        for (int k = 0; k <= 100; ++k) {
            const float n = static_cast<float>(k) / 100.0f;
            const float v = hostFromNormalised(p, n);
            bad += v < previous || v < spec.min || v > spec.max ? 1 : 0;       // monotone, in range
            bad += v != quantise(spec, v) ? 1 : 0;                             // snapped to the step
            // Half a step, plus the float rounding of values of this size.
            const float within = 0.5f * spec.step + 4.0f * FLT_EPSILON * std::abs(v);
            bad += std::abs(v - fromNormalised(spec, n)) > within ? 1 : 0; // the engine's mapping
            const float back = hostFromNormalised(p, hostToNormalised(p, v));
            bad += std::abs(back - v) > within ? 1 : 0;
            if (spec.type != ParamType::Float) bad += v != std::round(v) ? 1 : 0;
            previous = v;
        }
        CHECK(bad == 0);
        if (spec.scale == ParamScale::Log) {
            const double mean = std::sqrt(static_cast<double>(spec.min) * static_cast<double>(spec.max));
            CHECK(std::abs(hostFromNormalised(p, 0.5f) - mean) <= spec.step + 1e-5 * mean);
        }
        if (p.numSteps > 1)
            for (int k = 0; k < p.numSteps; ++k)
                CHECK(hostFromNormalised(p, static_cast<float>(k) / static_cast<float>(p.numSteps - 1)) ==
                      spec.min + static_cast<float>(k));
        // Out of range and NaN clamp.
        CHECK(hostFromNormalised(p, -3.0f) == spec.min);
        CHECK(hostFromNormalised(p, 2.0f) == spec.max);
        const float fromNan = hostFromNormalised(p, kNan);
        CHECK((fromNan >= spec.min && fromNan <= spec.max));
        CHECK(hostToNormalised(p, -1e30f) == 0.0f);
        CHECK(hostToNormalised(p, 1e30f) == 1.0f);
        const float nanNorm = hostToNormalised(p, kNan);
        CHECK((nanNorm >= 0.0f && nanNorm <= 1.0f));
    }
}

TEST_CASE("host values become the effective snapshot", "[p5-par-001][hostparams]") {
    EngineHost host(48000.0, 64);
    std::mt19937 rng(4242);
    const auto list = hostParams();

    // A preset with internal values of its own and macros on automatable targets (two on one target).
    EngineSnapshot base;
    base.values.set(pid::kVoiceLengthSec, 1.25f);
    base.values.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Waveform), 3.0f);
    base.values.set(pid::kDeclickMs, 4.0f);
    auto target = [&](const char* key, float from, float to, float curve) {
        return MacroTarget{reg()[*reg().indexOf(key)].id, from, to, curve};
    };
    Macro one{"one"}, two{"two"};
    one.addTarget(target("tail.level", -30.0f, 0.0f, 0.4f));
    one.addTarget(target("busClip.drive", 0.0f, 24.0f, -0.5f));
    two.addTarget(target("tail.level", 0.0f, -6.0f, 0.0f));
    base.macros.add(one);
    base.macros.add(two);
    host.engine->publish(base);

    for (int run = 0; run < 1000; ++run) {
        for (std::size_t i = 0; i < list.size(); ++i)
            host.values[i] = fromNormalised(reg()[list[i].index], unit(rng));
        host.block(32);
        const std::string key = firstDifferentKey(host.engine->effectiveValues(), expectedEffective(base, host.values));
        INFO("array " << run << ", first difference at " << key);
        REQUIRE(key.empty());
    }
    // Internal parameters keep the snapshot's values.
    CHECK(host.engine->effectiveValues().get(pid::kVoiceLengthSec) == 1.25f);
    CHECK(host.engine->effectiveValues().get(pid::kDeclickMs) == 4.0f);

    // A macro knob moved by the host moves its mapped targets, and only those.
    host.set("macro1", 0.0f);
    host.block(32);
    const ParamValues low = host.engine->effectiveValues();
    host.set("macro1", 1.0f);
    host.block(32);
    const ParamValues high = host.engine->effectiveValues();
    const auto drive = pid::fx(pid::Fx::BusClip, pid::kBusClipDrive);
    CHECK(low.get(drive) == 0.0f);
    CHECK(high.get(drive) == 24.0f);
    CHECK(high.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)) >
          low.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
}

TEST_CASE("a change never reaches a sounding kick and reaches the next one", "[p5-par-001][hostparams]") {
    auto change = [](EngineHost& h) {
        h.set("tail.level", -18.0f);
        h.set("master.gain", -6.0f);
        h.set("tune.cents", 37.0f);
        h.set("punch.pitchTime", 40.0f);
        h.set("punch.ampDecay", 120.0f);
        h.set("vel.gainDepth", 0.25f);
        h.set("busClip.drive", 9.0f);
    };
    const std::int64_t len = kickLength(ParamValues{});
    const std::int64_t second = len + 9000;
    const std::vector<Midi> notes{noteOn(0, 29, 90), noteOn(second, 29, 90)};

    EngineHost same;
    const auto unchanged = same.render(second + len, notes, Chunking::of(128));
    EngineHost host;
    const auto got = host.render(second + len, notes, Chunking::of(128), {{2048, change}});
    CHECK(firstMismatch(slice(got, 0, second), slice(unchanged, 0, second)) == -1);

    EngineHost fresh;
    change(fresh);
    const auto want = fresh.render(len, {noteOn(0, 29, 90)}, Chunking::of(128));
    REQUIRE(firstMismatch(want, slice(unchanged, 0, len)) != -1);
    CHECK(firstMismatch(slice(got, second, len), want) == -1);

    // The same block that brings the change brings the note: the note has the new value.
    EngineHost together;
    together.render(second, {noteOn(0, 29, 90)}, Chunking::of(128));
    change(together);
    const auto joined = together.render(len + 100, {noteOn(100, 29, 90)}, Chunking::of(512));
    CHECK(firstMismatch(slice(joined, 100, len), want) == -1);
}

TEST_CASE("setParams runs only when something changed, once per note-on at most", "[p5-par-001][hostparams]") {
    EngineHost host;
    host.render(4096, {noteOn(0)}, Chunking::of(128));
    const auto after = host.engine->setParamsCalls();
    CHECK(after <= 1);

    // Identical arrays: no further call, however many notes.
    std::vector<Midi> notes;
    for (int i = 0; i < 10; ++i) notes.push_back(noteOn(i * 700 + 5));
    host.render(10 * 700, notes, Chunking::of(128));
    CHECK(host.engine->setParamsCalls() == after);

    // A change with no note: no call. Then two notes in one block: exactly one call.
    host.set("tail.level", -7.0f);
    host.render(4096, {}, Chunking::of(128));
    CHECK(host.engine->setParamsCalls() == after);
    host.render(512, {noteOn(3), noteOn(200)}, Chunking::of(512));
    CHECK(host.engine->setParamsCalls() == after + 1);

    // Values changing every block with no note: never.
    for (int i = 0; i < 50; ++i) {
        host.set("tail.level", -7.0f - static_cast<float>(i % 9));
        host.block(64);
    }
    CHECK(host.engine->setParamsCalls() == after + 1);
}

TEST_CASE("identical arrays of hostile values cause no setParams either", "[p5-par-001][hostparams]") {
    EngineHost host;
    host.set("tail.level", std::numeric_limits<float>::quiet_NaN());
    host.set("punch.level", -0.0f);
    host.set("tail.ampDecay", std::numeric_limits<float>::infinity());
    host.render(2048, {noteOn(0)}, Chunking::of(128));
    const auto calls = host.engine->setParamsCalls();
    std::vector<Midi> notes;
    for (int i = 0; i < 8; ++i) notes.push_back(noteOn(i * 512 + 1));
    host.render(8 * 512, notes, Chunking::of(128));
    CHECK(host.engine->setParamsCalls() == calls);
}

TEST_CASE("a move below half a display step leaves the next kick bit-identical", "[p5-par-001][hostparams]") {
    const std::int64_t len = kickLength(ParamValues{});
    EngineHost ref;
    const auto want = ref.render(len, {noteOn(0)}, Chunking::of(128));
    EngineHost host;
    host.render(64, {}, Chunking::of(64));
    host.set("tail.level", -3.004f);     // step 0.01
    host.set("punch.pitchTime", 150.004f); // step 0.01
    host.set("tune.cents", 0.04f);       // step 0.1
    CHECK(firstMismatch(host.render(len, {noteOn(0)}, Chunking::of(128)), want) == -1);
}

TEST_CASE("hostile host values are sanitised", "[p5-par-001][hostparams][realtime]") {
    EngineHost host(48000.0, 64);
    std::mt19937 rng(99);
    const auto list = hostParams();
    const std::vector<float> defaults = host.values;
    const EngineSnapshot base{};

    for (int run = 0; run < 300; ++run) {
        host.values = defaults;
        for (std::size_t i = 0; i < list.size(); ++i)
            if (rng() % 3 == 0) host.values[i] = hostile(rng);
        std::vector<MidiEvent> events;
        if (run % 4 == 0) events.push_back(noteAt(static_cast<int>(rng() % 64)));
        const auto out = host.block(64, events); // throws on a non-finite sample
        REQUIRE(largest(out) < 1.0f);
        const std::string key = firstDifferentKey(host.engine->effectiveValues(), expectedEffective(base, host.values));
        INFO("array " << run << ", first difference at " << key);
        REQUIRE(key.empty());
    }

    // Every slot, the unused ones up to 256 included, changes every block for 2 s of audio.
    std::vector<std::vector<float>> arrays;
    for (int a = 0; a < 32; ++a) {
        std::vector<float> v(host.values.size(), 0.0f);
        REQUIRE(v.size() >= kMaxAutomatable);
        for (auto& x : v) x = a % 2 == 0 ? hostile(rng) : static_cast<float>(rng() % 2000) - 1000.0f;
        arrays.push_back(std::move(v));
    }
    const long allocs = audioThreadAllocations();
    const long frees = audioThreadDeallocations();
    constexpr int kBlocks = 2 * 48000 / 64;
    float peak = 0.0f;
    for (int b = 0; b < kBlocks; ++b) {
        host.values = arrays[static_cast<std::size_t>(b) % arrays.size()];
        std::vector<MidiEvent> events;
        if (b % 100 == 0) events.push_back(noteAt(b % 64, 24 + b % 40));
        peak = std::max(peak, largest(host.block(64, events)));
    }
    CHECK(peak < 1.0f);
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    CHECK(audioThreadAllocations() - allocs == 0);
    CHECK(audioThreadDeallocations() - frees == 0);
}
