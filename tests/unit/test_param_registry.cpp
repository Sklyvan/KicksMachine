// P3-PAR-001: parameter registry. Automatable count 128..256, unique stable IDs and keys, internal
// parameters separate, ranges, defaults and display resolution, full layer graph covered.
#include "engine/ParamRegistry.h"
#include "engine/ParamValues.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cctype>
#include <cmath>
#include <set>
#include <string>
#include <type_traits>

using namespace km::engine;
using Catch::Matchers::WithinAbs;

namespace {
bool validKey(const std::string& k) {
    if (k.empty() || k.size() > 31) return false;
    if (!std::islower(static_cast<unsigned char>(k[0]))) return false;
    for (char c : k)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.')) return false;
    return k.back() != '.';
}
} // namespace

TEST_CASE("automatable parameter count is between 128 and 256", "[params]") {
    const auto& reg = ParamRegistry::instance();
    const auto n = reg.automatable().size();
    CHECK(n >= 128);
    CHECK(n <= 256);
    CHECK(n <= kMaxAutomatable);
    CHECK(reg.size() <= kMaxParams);
}

TEST_CASE("parameter IDs and keys are unique and well formed", "[params]") {
    const auto& reg = ParamRegistry::instance();
    std::set<ParamId> ids;
    std::set<std::string> keys;
    ParamId prev = 0;
    for (const auto& p : reg.all()) {
        CHECK(p.id > 0);
        CHECK(p.id < kMaxParamId);
        CHECK(p.id > prev); // sorted by ID, so dense order == canonical order
        prev = p.id;
        CHECK(ids.insert(p.id).second);
        CHECK(keys.insert(p.key).second);
        INFO(p.key);
        CHECK(validKey(p.key));
        CHECK_FALSE(p.name.empty());
        CHECK(p.since >= 1);
        CHECK(p.since <= kParamSchemaVersion);
    }
}

TEST_CASE("ranges, defaults and display resolution are consistent", "[params]") {
    for (const auto& p : ParamRegistry::instance().all()) {
        INFO(p.key);
        CHECK(p.min < p.max);
        CHECK(p.def >= p.min);
        CHECK(p.def <= p.max);
        CHECK(p.step > 0.0f);
        CHECK(quantise(p, p.def) == p.def); // defaults sit on the display grid
        if (p.scale == ParamScale::Log) CHECK(p.min > 0.0f);
        switch (p.type) {
        case ParamType::Bool:
            CHECK(p.min == 0.0f);
            CHECK(p.max == 1.0f);
            break;
        case ParamType::Choice:
            CHECK(p.min == 0.0f);
            CHECK(p.max == static_cast<float>(p.choices.size() - 1));
            CHECK(p.choices.size() >= 2);
            break;
        case ParamType::Int:
            CHECK(p.step == 1.0f);
            break;
        case ParamType::Float: CHECK(p.choices.empty()); break;
        }
    }
}

TEST_CASE("internal parameters are kept separate from the host list", "[params]") {
    const auto& reg = ParamRegistry::instance();
    CHECK(reg.automatable().size() + reg.internal().size() == reg.size());
    for (auto i : reg.automatable()) CHECK(reg[i].automatable);
    for (auto i : reg.internal()) CHECK_FALSE(reg[i].automatable);
    // Structural parameters must never be host-automatable.
    for (const char* key : {"tail.enabled", "tail.waveform", "shpA.type", "shpA.passes", "eq01.route", "lane1.target",
                            "lane1.p1.time", "vel.buckets", "noise.seed", "retrig.count"}) {
        INFO(key);
        const auto* p = reg.find(key);
        REQUIRE(p != nullptr);
        CHECK_FALSE(p->automatable);
    }
}

TEST_CASE("registry covers the full layer graph from the brief", "[params]") {
    const auto& reg = ParamRegistry::instance();
    const char* required[] = {
        // layers
        "tok.level", "tick.level", "punch.level", "tail.level", "rumble.level", "noise.level", "punch.pitchStart",
        "tail.keyTrack", "tail.octave", "tail.ampHoldBeats", "tail.lengthMode", "tail.repitch",
        // shaper groups and reprocess passes
        "shpA.drive", "shpD.mix", "shpB.passes",
        // 20 EQ bells
        "eq01.freq", "eq20.gain", "eq13.q",
        // 8 lanes with 5 breakpoints
        "lane1.depth", "lane8.lengthBeats", "lane8.p5.tension", "lane3.syncMode",
        // effects
        "flanger.k", "flanger.feedback", "ring.ratio", "disperser.freq", "disperser.stages", "phaser.resonance",
        "resonator.decay", "resonator.scale", "vocoder.bands", "formant.shift", "revA.decay", "revB.mix", "mb.upward",
        "mb.downward", "transient.attack", "widener.width", "monoBelow.freq", "busClip.drive", "out.dcHz",
        // retrigger and macros
        "retrig.offsetBeats", "retrig.level", "retrig.pitch", "macro1", "macro8",
        // global
        "master.gain", "vel.gainDepth", "vel.timbreDepth", "vel.buckets"};
    for (const char* key : required) {
        INFO(key);
        CHECK(reg.find(key) != nullptr);
    }
}

TEST_CASE("lookup by ID and by key agree", "[params]") {
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) {
        CHECK(reg.indexOf(reg[i].id) == i);
        CHECK(reg.indexOf(reg[i].key) == i);
    }
    CHECK_FALSE(reg.indexOf(ParamId{9999}).has_value());
    CHECK_FALSE(reg.indexOf(std::string_view{"no.such.param"}).has_value());
    CHECK(reg.find(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level))->key == "tail.level");
    CHECK(reg.find(pid::macro(0))->key == "macro1");
    CHECK(reg.find(pid::bell(6, pid::BellSlot::Freq))->key == "eq07.freq");
}

TEST_CASE("quantise, sanitise and host normalisation", "[params]") {
    const auto& reg = ParamRegistry::instance();
    const auto& freq = *reg.find("eq01.freq");
    CHECK(freq.scale == ParamScale::Log);
    CHECK(sanitise(freq, 1e9f) == freq.max);
    CHECK(sanitise(freq, -5.0f) == freq.min);
    for (float v : {freq.min, 100.0f, 1000.0f, freq.max}) {
        CHECK_THAT(fromNormalised(freq, toNormalised(freq, v)), WithinAbs(v, v * 1e-4));
    }
    CHECK_THAT(toNormalised(freq, std::sqrt(freq.min * freq.max)), WithinAbs(0.5, 1e-4));

    const auto& buckets = *reg.find("vel.buckets");
    CHECK(buckets.type == ParamType::Int);
    CHECK(sanitise(buckets, 2.6f) == 3.0f);

    const auto& gain = *reg.find("eq01.gain");
    const float q = quantise(gain, 3.14159f);
    CHECK_THAT(q, WithinAbs(3.14, 1e-5));
    CHECK(quantisedSteps(gain, 3.14159f) == quantisedSteps(gain, 3.1405f));
    CHECK(quantisedSteps(gain, 3.14159f) != quantisedSteps(gain, 3.16f));
}

TEST_CASE("the inverse display step is computed once when the registry is built", "[params]") {
    // Review finding 8: quantise() recomputed round(1 / step) for every parameter on every call.
    for (const auto& p : ParamRegistry::instance().all()) {
        INFO(p.key);
        if (p.step < 1.0f) CHECK(p.invStep == std::round(1.0 / static_cast<double>(p.step)));
        else CHECK(p.invStep == 0.0);
    }
    ParamSpec manual; // never finalised: quantise still works from the step
    manual.min = 0.0f;
    manual.max = 10.0f;
    manual.step = 0.01f;
    CHECK(quantise(manual, 1.23456f) == 1.23f);
}

TEST_CASE("parameter values default, clamp and copy without allocation", "[params]") {
    ParamValues v;
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) CHECK(v.at(i) == reg[i].def);
    v.set(pid::kVelBuckets, 9.0f);
    CHECK(v.getInt(pid::kVelBuckets) == 4);
    ParamValues copy = v;
    CHECK(copy == v);
    static_assert(std::is_trivially_copyable_v<ParamValues>);
}

TEST_CASE("defaults follow the analysis: punch carries the high start, tail starts on its note", "[params]") {
    ParamValues v;
    using pid::Layer;
    using pid::LayerSlot;
    CHECK(v.getBool(pid::layer(Layer::Punch, LayerSlot::Enabled)));
    CHECK(v.getBool(pid::layer(Layer::Tail, LayerSlot::Enabled)));
    CHECK(v.get(pid::layer(Layer::Punch, LayerSlot::PitchStart)) >= 24.0f);
    CHECK(v.get(pid::layer(Layer::Tail, LayerSlot::PitchStart)) == 0.0f);
    CHECK(v.get(pid::layer(Layer::Tail, LayerSlot::KeyTrack)) == 1.0f);
}
