// Break-it pass over the voice, the registry and preset loading (PR #5 review): malformed, missing,
// out-of-range and unknown preset fields, extreme parameters, notes, velocities and tempi, a storm
// of retriggers during a tail, host block sizes and the sample rates the plugin supports. The
// invariants are the ones a host can rely on: nothing crashes or hangs, every loaded value is
// finite and inside its registry range, a failed load changes nothing, and the voice output is
// finite and below the safety ceiling whatever it was fed.
#include "AllocCounter.h"
#include "TestUtils.h"
#include "engine/KickVoice.h"
#include "engine/Preset.h"
#include "engine/RenderKey.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;

bool valuesAreLegal(const ParamValues& v) {
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const float x = v.at(i);
        if (!std::isfinite(x) || x < reg[i].min || x > reg[i].max) return false;
        if (reg[i].type != ParamType::Float && x != std::round(x)) return false;
    }
    return true;
}

std::string presetWith(const std::string& paramsBody) {
    return R"({"format":"kicksmachine.preset","schema_version":2,"params":{)" + paramsBody + "}}";
}

/// Renders n samples through process() in the given block sizes and returns them.
std::vector<float> renderBlocks(KickVoice& voice, std::size_t n, std::size_t block) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; i += block) voice.process(x.data() + i, std::min(block, n - i));
    return x;
}

bool finiteAndBounded(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v) && std::abs(v) <= kSafetyCeiling; });
}

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, double sr = kSr, RenderQuality q = RenderQuality::Live) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, q);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

ParamValues allAt(float t) { // every parameter a fraction t of the way through its range
    ParamValues v;
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) v.setAt(i, reg[i].min + t * (reg[i].max - reg[i].min));
    return v;
}

ParamValues allLayersOn() {
    ParamValues v;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise})
        v.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
    return v;
}

} // namespace

TEST_CASE("junk in any parameter slot of a preset never gives an illegal value", "[breakit][presets]") {
    const auto& reg = ParamRegistry::instance();
    const char* const junk[] = {"null",  "true",   "false", "\"x\"", "\"NaN\"", "[]",   "{}",   "[1,2]",
                                "1e300", "-1e300", "0",     "-0",    "1e-300",  "1e38", "-1e38", "3.4e39"};
    const Preset untouched;
    std::size_t loaded = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        for (const char* j : junk) {
            INFO(reg[i].key << " = " << j);
            Preset p;
            const auto r = loadPreset(presetWith("\"" + reg[i].key + "\":" + j), p);
            if (!r.ok) continue; // a rejected load is fine
            ++loaded;
            REQUIRE(valuesAreLegal(p.values));
            // Every other parameter keeps its default.
            for (std::size_t k = 0; k < reg.size(); ++k)
                if (k != i) REQUIRE(p.values.at(k) == untouched.values.at(k));
        }
    }
    CHECK(loaded > reg.size()); // the harness did load things
}

TEST_CASE("structurally broken presets are rejected or tolerated, never fatal", "[breakit][presets]") {
    const std::string valid = savePreset(Preset{});
    struct Case {
        const char* name;
        std::string text;
        bool mustFail;
    };
    std::string deepArrays(200, '[');
    std::string manyKeys = "{";
    for (int i = 0; i < 20000; ++i) manyKeys += "\"k" + std::to_string(i) + "\":1,";
    manyKeys += "\"z\":1}";
    const Case cases[] = {
        {"empty", "", true},
        {"whitespace", "   \n\t ", true},
        {"null", "null", true},
        {"array", "[]", true},
        {"number", "42", true},
        {"string", "\"preset\"", true},
        {"unterminated", valid.substr(0, valid.size() / 2), true},
        {"trailing garbage", valid + " {}", true},
        {"wrong format", R"({"format":"something.else","params":{}})", true},
        {"format not a string", R"({"format":7,"params":{}})", true},
        {"params not an object", R"({"format":"kicksmachine.preset","params":[1,2,3]})", true},
        {"deep nesting", deepArrays, true},
        {"empty object", "{}", false},
        {"no params", R"({"format":"kicksmachine.preset"})", false},
        {"schema_version string", R"({"format":"kicksmachine.preset","schema_version":"2","params":{}})", false},
        {"schema_version negative", R"({"format":"kicksmachine.preset","schema_version":-3,"params":{}})", false},
        {"schema_version huge", R"({"format":"kicksmachine.preset","schema_version":1e30,"params":{}})", false},
        {"metadata not an object", R"({"format":"kicksmachine.preset","metadata":5,"params":{}})", false},
        {"metadata fields wrong type", R"({"metadata":{"name":5,"tags":"x","verified":"yes","style":[]}})", false},
        {"macros not an array", R"({"macros":{"a":1}})", false},
        {"macro entries junk", R"({"macros":[1,"x",null,{"targets":7},{"name":3,"targets":[1,{"param":5}]}]})", false},
        {"curves not an object", R"({"curves":[1]})", false},
        {"curves junk", R"({"curves":{"shpA":[[0,0],[1]],"shpB":"x","shpC":[[1e300,0,0],[2,0,0]],"zzz":[]}})", false},
        {"duplicate keys", R"({"params":{"tail.level":-3,"tail.level":-9},"params":{}})", false},
        {"many unknown keys", manyKeys, false},
        {"unknown unicode key", R"({"params":{"\u00e9\ud83d\ude00":1,"":2}})", false},
    };
    for (const auto& c : cases) {
        INFO(c.name);
        Preset target;
        target.meta.name = "untouched";
        const auto r = loadPreset(c.text, target);
        if (c.mustFail) {
            CHECK_FALSE(r.ok);
            CHECK_FALSE(r.error.empty());
            CHECK(target.meta.name == "untouched");
        } else {
            CHECK(r.ok);
            CHECK(valuesAreLegal(target.values));
        }
    }
    // Too large: the 4 MB cap is checked before parsing.
    Preset big;
    CHECK_FALSE(loadPreset(std::string((4u << 20) + 1, ' '), big).ok);
}

TEST_CASE("macros and curves in a preset are bounded and clamped", "[breakit][presets]") {
    std::string macros = R"({"macros":[)";
    for (int m = 0; m < 12; ++m) {
        macros += R"({"name":"m","targets":[)";
        for (int t = 0; t < 12; ++t)
            macros += std::string(t ? "," : "") + R"({"param":"tail.level","from":-1e300,"to":1e300,"curve":9})";
        macros += "]}" + std::string(m < 11 ? "," : "");
    }
    macros += "]}";
    Preset p;
    const auto r = loadPreset(macros, p);
    REQUIRE(r.ok);
    CHECK(p.macros.count <= kMaxMacros);
    const auto& spec = *ParamRegistry::instance().find("tail.level");
    for (std::size_t m = 0; m < p.macros.count; ++m) {
        CHECK(p.macros.macros[m].targetCount <= kMaxMacroTargets);
        for (std::size_t t = 0; t < p.macros.macros[m].targetCount; ++t) {
            const auto& tg = p.macros.macros[m].targets[t];
            CHECK(tg.from >= spec.min);
            CHECK(tg.to <= spec.max);
            CHECK(std::abs(tg.curve) <= 1.0f);
        }
    }
    // Applying the loaded macros with every macro knob at an extreme stays inside the registry ranges.
    for (float knob : {0.0f, 0.5f, 1.0f, 7.0f, -3.0f, std::numeric_limits<float>::quiet_NaN()}) {
        ParamValues base = p.values, eff;
        for (std::uint32_t k = 0; k < pid::kNumMacros; ++k) base.set(pid::macro(k), knob);
        applyMacros(p.macros, base, eff);
        CHECK(valuesAreLegal(eff));
    }
}

TEST_CASE("registry lookups, normalisation and sanitising are total", "[breakit][params]") {
    const auto& reg = ParamRegistry::instance();
    CHECK(reg.find(static_cast<ParamId>(0)) == nullptr);
    CHECK(reg.find(kMaxParamId) == nullptr);
    CHECK(reg.find(std::numeric_limits<ParamId>::max()) == nullptr);
    CHECK(reg.find("") == nullptr);
    CHECK(reg.find("tail.level ") == nullptr);
    ParamValues v;
    CHECK(v.get(kMaxParamId) == 0.0f); // unknown IDs read 0 and ignore writes
    v.set(kMaxParamId, 5.0f);
    CHECK(v == ParamValues{});

    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        INFO(s.key);
        for (float x : {nan, inf, -inf, 1e30f, -1e30f, 0.0f, -0.0f}) {
            const float q = quantise(s, x);
            CHECK(std::isfinite(q));
            CHECK(q >= s.min);
            CHECK(q <= s.max);
            const float n = toNormalised(s, x);
            CHECK(std::isfinite(n));
            CHECK(n >= -1e-6f);
            CHECK(n <= 1.0f + 1e-6f);
            const float f = fromNormalised(s, x);
            CHECK(std::isfinite(f));
            CHECK(f >= s.min);
            CHECK(f <= s.max);
        }
        for (float t : {0.0f, 0.37f, 1.0f}) {
            const float plain = fromNormalised(s, t);
            const float back = fromNormalised(s, toNormalised(s, plain));
            CHECK(std::abs(back - plain) <= std::max(s.step, 1e-4f * (s.max - s.min)));
        }
    }
}

TEST_CASE("extreme notes, velocities and tempi render finite output below the ceiling", "[breakit][voice]") {
    const ParamValues v = allLayersOn();
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (int note : {-1000, -1, 0, 1, 12, 60, 127, 128, 5000, std::numeric_limits<int>::min(),
                     std::numeric_limits<int>::max()}) {
        for (int velocity : {-50, 0, 1, 64, 127, 128, 100000}) {
            for (double bpm : {nan, -5.0, 0.0, 1.0, 20.0, 999.0, 1e9, inf}) {
                INFO("note " << note << " velocity " << velocity << " bpm " << bpm);
                auto voice = makeVoice(v);
                voice->setTempo(bpm);
                voice->noteOn(note, velocity);
                const auto x = renderBlocks(*voice, 2048, 512);
                REQUIRE(finiteAndBounded(x));
            }
        }
    }
}

TEST_CASE("every parameter at its minimum, maximum and a random corner renders finite bounded output",
          "[breakit][voice]") {
    std::mt19937 rng(20260);
    const auto& reg = ParamRegistry::instance();
    std::vector<ParamValues> combos{allAt(0.0f), allAt(1.0f), allAt(0.5f)};
    for (int i = 0; i < 24; ++i) {
        ParamValues v;
        for (std::size_t k = 0; k < reg.size(); ++k) {
            const float t = (rng() & 3u) == 0u ? 0.0f : (rng() & 1u) ? 1.0f : static_cast<float>(rng() % 1000) / 999.0f;
            v.setAt(k, reg[k].min + t * (reg[k].max - reg[k].min));
        }
        combos.push_back(v);
    }
    for (std::size_t c = 0; c < combos.size(); ++c) {
        for (RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
            for (int note : {0, 36, 127}) {
                INFO("combo " << c << " quality " << static_cast<int>(q) << " note " << note);
                auto voice = makeVoice(combos[c], kSr, q);
                voice->noteOn(note, 100);
                const auto x = renderBlocks(*voice, 12000, 333);
                REQUIRE(finiteAndBounded(x));
                RenderKey key; // the key of any legal state is computable
                makeRenderKey(combos[c], RenderContext{}, key);
                REQUIRE(key.words > 0);
            }
        }
    }
}

TEST_CASE("a storm of retriggers during a tail stays finite and then goes idle", "[breakit][voice]") {
    ParamValues v;
    v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHold), 2000.0f);
    v.set(pid::kDeclickMs, 5.0f);
    auto voice = makeVoice(v);
    std::mt19937 rng(7);
    std::vector<float> block(64);
    for (int i = 0; i < 2000; ++i) {
        // Gaps from 1 sample to 100 ms, so retriggers land before, inside and after the declick fade.
        voice->noteOn(24 + static_cast<int>(rng() % 48), 1 + static_cast<int>(rng() % 127));
        const std::size_t gap = (i % 7 == 0) ? 1 : 1 + rng() % 4800;
        for (std::size_t done = 0; done < gap; done += block.size()) {
            voice->process(block.data(), std::min(block.size(), gap - done));
            REQUIRE(finiteAndBounded(block));
        }
    }
    // Then let it ring out: the voice must end by itself.
    std::size_t guard = 0;
    while (voice->isActive() && guard++ < 20 * 48000 / block.size()) voice->process(block.data(), block.size());
    CHECK_FALSE(voice->isActive());
}

TEST_CASE("the output does not depend on the host block size, including empty and oversized blocks", "[breakit][voice]") {
    const ParamValues v = allLayersOn();
    std::vector<float> ref;
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{31}, std::size_t{32}, std::size_t{33},
                              std::size_t{64}, std::size_t{511}, std::size_t{1031}, std::size_t{4096},
                              std::size_t{70000}}) {
        auto voice = makeVoice(v);
        voice->noteOn(45, 100);
        float dummy = 0.0f;
        voice->process(&dummy, 0); // a zero-length call is legal and changes nothing
        const auto x = renderBlocks(*voice, 30000, block);
        if (ref.empty()) ref = x;
        INFO("block " << block);
        CHECK(std::memcmp(ref.data(), x.data(), x.size() * sizeof(float)) == 0);
    }
}

TEST_CASE("every supported sample rate renders a finite kick", "[breakit][voice]") {
    const ParamValues v;
    for (double sr : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        for (RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::Reference}) {
            INFO("rate " << sr << " quality " << static_cast<int>(q));
            auto voice = makeVoice(v, sr, q);
            voice->noteOn(41, 127);
            const auto x = renderBlocks(*voice, static_cast<std::size_t>(sr / 4), 480);
            REQUIRE(finiteAndBounded(x));
            CHECK(km::test::peakAbs(x) > 0.1f);
        }
    }
}

TEST_CASE("a voice that was never prepared or was re-prepared stays safe", "[breakit][voice]") {
    // Never prepared: no crash, finite output.
    {
        KickVoice raw;
        std::vector<float> out(256, 1.0f);
        raw.noteOn(41, 100);
        raw.process(out.data(), out.size());
        CHECK(finiteAndBounded(out));
    }
    // prepare() again at another rate after playing: nothing of the old state survives.
    const ParamValues v;
    auto voice = makeVoice(v, 48000.0);
    voice->noteOn(41, 100);
    renderBlocks(*voice, 5000, 128);
    voice->prepare(96000.0, 256, RenderQuality::Reference);
    voice->setParams(v);
    voice->setTempo(150.0);
    CHECK_FALSE(voice->isActive());
    voice->noteOn(41, 100);
    const auto a = renderBlocks(*voice, 9000, 128);
    auto fresh = makeVoice(v, 96000.0, RenderQuality::Reference);
    fresh->noteOn(41, 100);
    const auto b = renderBlocks(*fresh, 9000, 128);
    CHECK(std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

TEST_CASE("macro application, the render key and the preset handoff allocate nothing", "[breakit][realtime]") {
    if (!km::test::allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    Preset p;
    PresetHandoff handoff;
    handoff.publish(p);
    ParamValues eff;
    RenderKey key;
    RenderContext ctx;
    long allocations = 0;
    {
        const long before = km::test::audioThreadAllocations();
        km::test::AudioThreadScope audio;
        for (int i = 0; i < 100; ++i) {
            if (handoff.acquire()) applyMacros(handoff.current().macros, handoff.current().values, eff);
            ctx.note = 30 + (i % 40);
            makeRenderKey(eff, ctx, key);
        }
        allocations = km::test::audioThreadAllocations() - before;
    }
    CHECK(allocations == 0);
}

TEST_CASE("the same note-on twice renders bit-identical output, live and reference", "[breakit][voice][determinism]") {
    // P1-ENG-002 criterion 1: note-on resets every phase and state, no randomness (the noise layer is
    // seeded per note).
    const ParamValues v = allLayersOn();
    for (RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        auto voice = makeVoice(v, kSr, q);
        voice->noteOn(41, 100);
        const auto first = renderBlocks(*voice, 24000, 128);
        // After the kick has gone idle (a long silence), the same note again.
        renderBlocks(*voice, 4 * 48000, 4096);
        REQUIRE_FALSE(voice->isActive());
        voice->noteOn(41, 100);
        const auto second = renderBlocks(*voice, 24000, 128);
        INFO("quality " << static_cast<int>(q));
        CHECK(std::memcmp(first.data(), second.data(), first.size() * sizeof(float)) == 0);
        // And after reset(), mid-note.
        voice->noteOn(41, 100);
        renderBlocks(*voice, 5000, 128);
        voice->reset();
        voice->noteOn(41, 100);
        const auto third = renderBlocks(*voice, 24000, 128);
        CHECK(std::memcmp(first.data(), third.data(), first.size() * sizeof(float)) == 0);
    }
}
