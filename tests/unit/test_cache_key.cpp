// P4-CCH-001 acceptance tests (docs/contracts/P4-CCH-001.md): the render cache
// key. Row 1 equal states, row 2 every keyed parameter, row 3 display steps,
// row 4 velocity, row 5 tempo, row 6 context, row 7 forced collision, row 8 the
// exact list of keyed parameters that are not audible ([slow]), row 10 real
// time. Row 9 (a consumer of km::engine alone compiles) is the ctest
// compile_fail.dsp_version.engine_only of tests/CMakeLists.txt and is not
// repeated here. Synthetic parameter states only, every random draw seeded.
// The last section holds rows 3 and 4 against product B, the cacheable render of
// ReferenceRenderer: equal keys mean equal bits, different bits mean different
// keys, for every value inside one display step and every rate inside one mHz.
#include "AllocCounter.h"
#include "PresetCorpus.h"
#include "dsp/Realtime.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"
#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include <catch2/catch_test_macros.hpp>

#include <xxhash.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr int kNote = 45; // not a layer's fixed note, so key tracking and repitch are audible
constexpr int kVelocity = 40;
constexpr double kBpm = 150.0;
// Header word positions (engine/RenderKey.h).
constexpr std::uint32_t kWordVersion = 0, kWordSchema = 1, kWordNote = 2, kWordRate = 3, kWordQuality = 4,
                        kWordVelocity = 5, kWordTempo = 6, kWordCurves = 7, kWordCount = 8;

using KeyPtr = std::unique_ptr<RenderKey>; // 8280 bytes: keys live on the heap

KeyPtr keyOf(const ParamValues& v, const RenderContext& ctx) {
    auto k = std::make_unique<RenderKey>();
    makeRenderKey(v, ctx, *k);
    return k;
}

RenderContext context(int note = kNote, int velocity = kVelocity, double bpm = kBpm) {
    RenderContext c;
    c.note = note;
    c.velocity = velocity;
    c.sampleRate = kSr;
    c.quality = RenderQuality::Live;
    c.bpm = bpm;
    return c;
}

/// Indices of the words (up to the longer count) that differ.
std::vector<std::uint32_t> differingWords(const RenderKey& a, const RenderKey& b) {
    std::vector<std::uint32_t> out;
    const std::uint32_t n = std::max(a.words, b.words);
    for (std::uint32_t i = 0; i < n; ++i)
        if (a.data[i] != b.data[i])
            out.push_back(i);
    return out;
}

std::size_t indexOfKey(const std::string& key) {
    const auto idx = ParamRegistry::instance().indexOf(std::string_view(key));
    REQUIRE(idx.has_value());
    return *idx;
}

void put(ParamValues& v, const std::string& key, float x) {
    v.setAt(indexOfKey(key), x);
}

/// Uniform in [min, max] (sanitised by setAt), with both ends drawn more often.
ParamValues randomState(std::mt19937_64& rng) {
    const auto& reg = ParamRegistry::instance();
    ParamValues v;
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        const float pick = unit(rng);
        float x = s.min + unit(rng) * (s.max - s.min);
        if (pick < 0.05f)
            x = s.min;
        else if (pick < 0.10f)
            x = s.max;
        v.setAt(i, x);
    }
    return v;
}

/// One voice, reused: reset() before every note, so renders are independent of
/// each other.
struct VoiceRenderer {
    std::unique_ptr<KickVoice> voice = std::make_unique<KickVoice>();
    VoiceRenderer() { voice->prepare(kSr, 512, RenderQuality::Live); }

    void start(const ParamValues& v, int note = kNote, int velocity = kVelocity, double bpm = kBpm) {
        voice->reset();
        voice->setParams(v);
        voice->setTempo(bpm);
        voice->noteOn(note, velocity);
    }
    std::vector<float> render(const ParamValues& v, std::size_t n, int note = kNote, int velocity = kVelocity,
                              double bpm = kBpm) {
        std::vector<float> out(n, 0.0f);
        start(v, note, velocity, bpm);
        voice->processTimbre(out.data(), n);
        return out;
    }
};

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

std::size_t nonFiniteSamples(const float* a, std::size_t n) {
    std::size_t bad = 0;
    for (std::size_t i = 0; i < n; ++i) // the exponent bits, independent of the compiler's float mode
        bad += (std::bit_cast<std::uint32_t>(a[i]) & 0x7F800000u) == 0x7F800000u ? 1u : 0u;
    return bad;
}

std::size_t nonFiniteSamples(const std::vector<float>& a) {
    return nonFiniteSamples(a.data(), a.size());
}

/// NaN when any sample is not finite, so a lower limit guard cannot pass over one (std::max drops it).
float peakOf(const std::vector<float>& a) {
    if (nonFiniteSamples(a) != 0)
        return std::numeric_limits<float>::quiet_NaN();
    float p = 0.0f;
    for (float x : a)
        p = std::max(p, std::abs(x));
    return p;
}

// ---------------------------------------- bases that switch all on

constexpr std::array<const char*, 6> kLayerKeys{"tok", "tick", "punch", "tail", "rumble", "noise"};
constexpr std::array<const char*, 5> kOscKeys{"tok", "tick", "punch", "tail", "rumble"};
constexpr std::array<const char*, 4> kShaperKeys{"shpA", "shpB", "shpC", "shpD"};
constexpr std::size_t kNumBases = 5;
enum RouteIndex { kTok = 0, kTick, kPunch, kTail, kRumble, kNoise, kBus };

std::string eqKey(std::uint32_t i) {
    return std::string(i + 1 < 10 ? "eq0" : "eq") + std::to_string(i + 1);
}

/// Every layer, shaper group, bell, effect, lane and the retrigger-capable
/// punch switched on. The five bases differ in routing, shaper types, effect
/// modes, length units and key tracking, so that a parameter a base leaves
/// without effect (hold in ms under beat lengths, flanger delay under key
/// tracking, a position with nothing to reorder against) has an effect in
/// another one. Bases 0 to 3 cover every shaper type at one pass; base 4 has
/// two-pass saturators that the layout rule accepts (0 dB drive, bells and
/// effects after the shapers, so no boost, reverb or resonator raises the level
/// the rule judges).
ParamValues allOnBase(std::size_t b) {
    ParamValues v;
    const bool beats = b == 2;
    for (const char* l : kLayerKeys) {
        const std::string k = l;
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".ampDecay", 150.0f);
        put(v, k + ".ampHold", 40.0f);
        put(v, k + ".ampHoldBeats", 0.25f);
        put(v, k + ".lengthMode", beats ? 1.0f : 0.0f);
        put(v, k + ".ampAttack", 1.0f);
    }
    for (const char* l : kOscKeys) {
        const std::string k = l;
        put(v, k + ".pitchStart", 12.0f);
        put(v, k + ".pitchTime", 40.0f);
        put(v, k + ".keyTrack", b == 2 ? 0.0f : (b == 1 ? 1.0f : 0.5f));
        put(v, k + ".repitch", (b == 0 || b == 2 || b == 3) ? 1.0f : 0.0f);
    }
    put(v, "vel.timbreDepth", b == 4 ? 0.0f : 0.5f);

    // One shaper group per route, at position 4; the bells and effects sit at
    // position 2, in base 4 at position 6.
    static constexpr int kShaperRoutes[kNumBases][4] = {{kPunch, kTail, kRumble, kBus},
                                                        {kTok, kTick, kNoise, kBus},
                                                        {kTail, kTok, kPunch, kNoise},
                                                        {kBus, kRumble, kTick, kPunch},
                                                        {kTail, kPunch, kTok, kRumble}};
    static constexpr int kShaperTypeSets[kNumBases][4] = {
        {1, 5, 9, 10}, {0, 2, 3, 4}, {7, 6, 8, 1}, {10, 0, 5, 9}, {1, 1, 1, 1}};
    for (std::size_t g = 0; g < 4; ++g) {
        const std::string k = kShaperKeys[g];
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".route", static_cast<float>(kShaperRoutes[b][g]));
        put(v, k + ".position", 4.0f);
        put(v, k + ".type", static_cast<float>(kShaperTypeSets[b][g]));
        put(v, k + ".passes", b == 4 ? 2.0f : 1.0f);
        put(v, k + ".drive", b == 4 ? 0.0f : 9.0f);
        put(v, k + ".mix", 0.7f);
    }
    for (std::uint32_t i = 0; i < pid::kNumEqBells; ++i) {
        const std::string k = eqKey(i);
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".type", 0.0f);
        put(v, k + ".route", static_cast<float>((i + static_cast<std::uint32_t>(b)) % 7));
        put(v, k + ".position", b == 4 ? 6.0f : 2.0f);
        put(v, k + ".gain", (i % 2) ? 6.0f : -6.0f);
        put(v, k + ".q", 2.0f);
    }

    const bool keyTracked = (b % 2) == 0;
    const int colourA = b == 1 ? kTail : kPunch, colourB = b == 1 ? kPunch : kTail;
    auto fx = [&](const char* name, int route) {
        const std::string k = name;
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".route", static_cast<float>(route));
        put(v, k + ".position", b == 4 ? 6.0f : 2.0f);
    };
    fx("flanger", colourA);
    put(v, "flanger.keyTrack", keyTracked ? 1.0f : 0.0f);
    fx("ring", b == 3 ? kPunch : kBus);
    put(v, "ring.keyTrack", keyTracked ? 1.0f : 0.0f);
    put(v, "ring.mix", 0.4f);
    fx("disperser", colourB);
    fx("phaser", colourA);
    fx("resonator", colourB);
    put(v, "resonator.scale", keyTracked ? 2.0f : 0.0f);
    put(v, "resonator.keyTrack", keyTracked ? 1.0f : 0.0f);
    put(v, "resonator.count", 24.0f);
    fx("vocoder", colourA);
    fx("formant", colourB);
    fx("revA", b == 3 ? kBus : kPunch);
    fx("revB", b == 3 ? kTail : kBus);
    put(v, "revA.type", b == 1 ? 1.0f : 0.0f);
    put(v, "revB.type", b == 1 ? 0.0f : 1.0f);
    put(v, "revA.mix", 0.4f);
    put(v, "revB.mix", 0.25f);
    fx("mb", kBus);
    fx("transient", kBus);
    put(v, "widener.enabled", 1.0f);
    put(v, "monoBelow.enabled", 1.0f);
    put(v, "out.normalise", (b % 2) ? 1.0f : 0.0f);

    for (std::uint32_t n = 0; n < pid::kNumLanes; ++n) {
        const std::string k = "lane" + std::to_string(n + 1);
        // Level lanes (P4-ENG-003): the ten targets in turn, downwards, so that no lane lifts a level the
        // layout rule judges. Every field acts within the 0.25 s of row 8 in one of the bases.
        const std::uint32_t t = (n + 3 * static_cast<std::uint32_t>(b)) % 10;
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".target",
            static_cast<float>(t < 6 ? pid::layer(static_cast<pid::Layer>(t), pid::LayerSlot::Level)
                                     : pid::shaper(t - 6, pid::ShaperSlot::OutGain)));
        put(v, k + ".depth", -0.2f);
        put(v, k + ".syncMode", ((n + b) % 2) ? 1.0f : 0.0f);
        put(v, k + ".lengthMs", 180.0f);
        put(v, k + ".lengthBeats", 0.5f);
        put(v, k + ".points", (b % 2) ? 4.0f : 5.0f);
        static constexpr float kValues[] = {0.2f, 0.8f, 0.4f, 1.0f, 0.3f};
        for (std::uint32_t p = 0; p < pid::kMaxLanePoints; ++p) {
            const std::string point = k + ".p" + std::to_string(p + 1);
            put(v, point + ".time", 0.1f + 0.2f * static_cast<float>(p));
            put(v, point + ".value", kValues[p]);
            put(v, point + ".tension", 0.3f);
        }
    }

    if (b == 0 || b == 2 || b == 3) {
        put(v, "retrig.enabled", 1.0f);
        put(v, "retrig.count", 2.0f);
        put(v, "retrig.offsetBeats", b == 0 ? 0.125f : 0.1875f);
        put(v, "retrig.pitch", b == 3 ? 3.0f : 0.0f);
    }
    return v;
}

/// The keyed parameters that change no sample of the voice render (processTimbre). Two sources: the
/// first groups are docs/BLOCKERS.md "NOTE P6"; the stereo stages and the normaliser are the rest of
/// contract row 8. The lanes left this list with P4-ENG-003, but for the tension of the last possible
/// breakpoint, which has no segment after it. out.normalise and
/// out.targetLufs are inert in the voice only: ReferenceRenderer applies them, checked in the case.
std::set<std::string> expectedInert() {
    std::set<std::string> s;
    auto add = [&](const std::string& prefix, std::initializer_list<const char*> names) {
        for (const char* n : names)
            s.insert(prefix + n);
    };
    // Shaper bias of the four groups. Character sounds (D-645): each group is a diode, an inflator or a
    // wavefolder in one of the bases.
    for (const char* g : kShaperKeys)
        add(g, {".bias"});
    // Phaser spread; reverb size and modulation (both reverbs).
    add("phaser", {".spread"});
    add("revA", {".size", ".mod"});
    add("revB", {".size", ".mod"});
    // Reserved blocks: bit-exact pass-through.
    add("vocoder", {".enabled", ".route", ".position", ".bands", ".carrier", ".release", ".mix"});
    add("formant", {".enabled", ".route", ".position", ".shift", ".mix"});
    add("mb",
        {".enabled", ".route", ".position", ".depth", ".upward", ".downward", ".time", ".lowX", ".highX", ".outGain"});
    add("transient", {".enabled", ".route", ".position", ".attack", ".sustain"});
    // Contract row 8, not in NOTE P6. Not in the voice: the loudness normaliser
    // (ReferenceRenderer only).
    add("out", {".normalise", ".targetLufs"});
    for (std::uint32_t n = 0; n < pid::kNumLanes; ++n)
        add("lane" + std::to_string(n + 1), {".p5.tension"});
    return s;
}

/// Probe values of a parameter: both ends and 20 and 80 percent; a Choice or a
/// small Int gets every value. Each differs from `base` at display resolution
/// (a probe that does not is replaced).
std::vector<float> probesFor(const ParamSpec& s, float base) {
    std::vector<float> out;
    auto add = [&](float x) {
        x = sanitise(s, x);
        if (quantisedSteps(s, x) == quantisedSteps(s, base))
            return;
        for (float y : out)
            if (quantisedSteps(s, y) == quantisedSteps(s, x))
                return;
        out.push_back(x);
    };
    if (s.type != ParamType::Float && s.max - s.min <= 10.0f) {
        for (float x = s.min; x <= s.max; x += 1.0f)
            add(x);
    } else {
        for (float t : {0.8f, 0.2f, 0.0f, 1.0f})
            add(s.min + t * (s.max - s.min));
    }
    return out;
}

} // namespace

// ---------------------------------------- row 1

TEST_CASE("equal states give equal keys and equal hashes", "[p4-cch-001][cachekey][threads]") {
    constexpr std::uint64_t kSeed = 0x1C0FFEE1;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    const auto& reg = ParamRegistry::instance();
    std::size_t keyed = 0;
    for (std::size_t i = 0; i < reg.size(); ++i)
        keyed += reg[i].keyed ? 1u : 0u;

    constexpr std::size_t kStates = 200;
    std::vector<ParamValues> states;
    std::vector<RenderContext> contexts;
    std::vector<KeyPtr> first;
    std::uniform_int_distribution<int> note(0, 127), vel(1, 127), rate(0, 3);
    std::uniform_real_distribution<double> bpm(20.0, 999.0);
    for (std::size_t i = 0; i < kStates; ++i) {
        states.push_back(randomState(rng));
        RenderContext c = context(note(rng), vel(rng), bpm(rng));
        c.sampleRate = std::array<double, 4>{44100.0, 48000.0, 96000.0, 192000.0}[static_cast<std::size_t>(rate(rng))];
        c.curvesHash = rng();
        contexts.push_back(c);
    }
    for (std::size_t i = 0; i < kStates; ++i)
        first.push_back(keyOf(states[i], contexts[i]));

    std::vector<KeyPtr> onThread(kStates);
    std::thread worker([&] {
        for (std::size_t i = 0; i < kStates; ++i)
            onThread[i] = keyOf(states[i], contexts[i]);
    });
    worker.join();

    auto reused = std::make_unique<RenderKey>();
    for (std::size_t i = 0; i < kStates; ++i) {
        INFO("state " << i);
        const RenderKey& a = *first[i];
        REQUIRE(a.words == RenderKey::kHeaderWords + keyed);
        CHECK(a.data[kWordCount] == static_cast<std::int64_t>(reg.size()));
        CHECK(a.hash == XXH3_64bits(a.data.data(), static_cast<std::size_t>(a.words) * sizeof(std::int64_t)));

        const KeyPtr again = keyOf(states[i], contexts[i]);
        CHECK(*again == a);
        CHECK(again->hash == a.hash);
        const auto copyState = std::make_unique<ParamValues>(states[i]);
        const KeyPtr fromCopy = keyOf(*copyState, contexts[i]);
        CHECK(*fromCopy == a);
        CHECK(fromCopy->hash == a.hash);
        CHECK(*onThread[i] == a);
        CHECK(onThread[i]->hash == a.hash);
        // A key object that held another key (and garbage behind it).
        for (auto& w : reused->data)
            w = static_cast<std::int64_t>(rng());
        reused->hash = rng();
        reused->words = static_cast<std::uint32_t>(reused->data.size());
        makeRenderKey(states[i], contexts[i], *reused);
        CHECK(*reused == a);
        CHECK(reused->hash == a.hash);
    }
    // Different states are told apart (equality is not trivially true).
    for (std::size_t i = 1; i < kStates; ++i)
        CHECK_FALSE(*first[i] == *first[i - 1]);

    // -0.0 and 0.0 are one value; NaN and the infinities key like the sanitised
    // value.
    constexpr float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const RenderContext ctx = context();
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        if (!s.keyed)
            continue;
        INFO(s.key);
        if (s.min <= 0.0f && s.max >= 0.0f) {
            CHECK(quantisedSteps(s, -0.0f) == quantisedSteps(s, 0.0f));
            ParamValues plus, minus;
            plus.setAt(i, 0.0f);
            minus.setAt(i, -0.0f);
            CHECK(*keyOf(plus, ctx) == *keyOf(minus, ctx));
        }
        for (const float bad : {nan, inf, -inf}) {
            INFO("value " << bad);
            const float clean = sanitise(s, bad);
            REQUIRE(std::isfinite(clean));
            CHECK(quantisedSteps(s, bad) == quantisedSteps(s, clean));
            ParamValues a, b;
            a.setAt(i, bad);
            b.setAt(i, clean);
            CHECK(*keyOf(a, ctx) == *keyOf(b, ctx));
        }
    }
}

// ---------------------------------------- row 2

TEST_CASE("every keyed parameter moves the hash", "[p4-cch-001][cachekey][params]") {
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 1; i < reg.size(); ++i)
        REQUIRE(reg[i - 1].id < reg[i].id); // dense order is ID order

    std::vector<std::pair<std::string, ParamValues>> bases;
    bases.emplace_back("default", ParamValues{});
    for (const char* name : {"effects_all_on", "heavy_drive_chain"}) {
        const auto* e = km::test::findEntry(name);
        REQUIRE(e != nullptr);
        REQUIRE(e->load.ok);
        bases.emplace_back(name, e->effective);
    }

    const RenderContext ctx = context(kNote, 127, kBpm);
    // What the two conditional header words must read for a state (contract row 4
    // and 5 rules).
    const ParamSpec& depth = reg[indexOfKey("vel.timbreDepth")];
    auto velocityWord = [&](const ParamValues& v) -> std::int64_t {
        return quantise(depth, v.get(pid::kVelTimbreDepth)) > 0.0f
                   ? velocityBucket(ctx.velocity, v.getInt(pid::kVelBuckets))
                   : -1;
    };
    auto tempoWord = [&](const ParamValues& v) -> std::int64_t {
        bool synced = v.getBool(pid::retrig(pid::RetrigSlot::Enabled));
        for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) {
            const auto layer = static_cast<pid::Layer>(l);
            synced = synced || (v.getBool(pid::layer(layer, pid::LayerSlot::Enabled)) &&
                                v.getInt(pid::layer(layer, pid::LayerSlot::LengthMode)) == 1);
        }
        for (std::uint32_t n = 0; n < pid::kNumLanes; ++n)
            synced = synced || (v.getBool(pid::lane(n, pid::LaneSlot::Enabled)) &&
                                v.getInt(pid::lane(n, pid::LaneSlot::SyncMode)) == 1);
        return synced ? std::llround(ctx.bpm * 1000.0) : -1;
    };

    auto changed = std::make_unique<RenderKey>();
    for (const auto& [baseName, base] : bases) {
        const KeyPtr ref = keyOf(base, ctx);
        std::uint32_t rank = 0;
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const ParamSpec& s = reg[i];
            if (!s.keyed)
                continue;
            const std::uint32_t at = static_cast<std::uint32_t>(RenderKey::kHeaderWords) + rank++;
            // Four probes: both ends, 20 and 80 percent; one equal to the base is
            // replaced.
            for (const float t : {0.0f, 0.2f, 0.8f, 1.0f}) {
                float x = sanitise(s, s.min + t * (s.max - s.min));
                if (quantisedSteps(s, x) == quantisedSteps(s, base.at(i)))
                    x = sanitise(s, t < 0.5f ? s.max : s.min);
                INFO(baseName << " " << s.key << " " << base.at(i) << " -> " << x);
                REQUIRE(quantisedSteps(s, x) != quantisedSteps(s, base.at(i)));
                ParamValues v = base;
                v.setAt(i, x);
                makeRenderKey(v, ctx, *changed);
                CHECK(changed->hash != ref->hash);
                CHECK_FALSE(*changed == *ref);
                REQUIRE(changed->words == ref->words);
                // Exactly one parameter word differs, at the parameter's rank in stable
                // ID order. The velocity and tempo header words move only when the
                // change switches them.
                std::uint32_t paramWords = 0;
                for (const std::uint32_t w : differingWords(*changed, *ref)) {
                    if (w >= RenderKey::kHeaderWords) {
                        ++paramWords;
                        CHECK(w == at);
                    } else {
                        CHECK((w == kWordVelocity || w == kWordTempo));
                    }
                }
                CHECK(paramWords == 1);
                CHECK(changed->data[at] == quantisedSteps(s, x));
                CHECK(changed->data[kWordVelocity] == velocityWord(v));
                CHECK(changed->data[kWordTempo] == tempoWord(v));
            }
        }
        CHECK(rank + RenderKey::kHeaderWords == ref->words);
    }
}

// ---------------------------------------- row 3

namespace {

/// Contract row 3. Every keyed Float parameter gets the key checks; every `renderEvery`th of them
/// also the two renders inside one step.
void keyFollowsDisplayStep(std::size_t renderEvery) {
    constexpr std::uint64_t kSeed = 0x57E95;
    constexpr std::size_t kSamples = 768;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const auto& reg = ParamRegistry::instance();
    const ParamValues base = allOnBase(0);
    VoiceRenderer voice;
    REQUIRE(peakOf(voice.render(base, kSamples)) > 0.05f);
    const RenderContext ctx = context();
    std::vector<float> outA(kSamples), outB(kSamples);

    auto ka = std::make_unique<RenderKey>();
    auto kb = std::make_unique<RenderKey>();
    std::size_t floats = 0, equalPairs = 0, unequalPairs = 0, renderedPairs = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        if (!s.keyed || s.type != ParamType::Float)
            continue;
        ++floats;
        INFO(s.key);
        const double step = s.step, lo = s.min, hi = s.max;
        ParamValues va = base, vb = base;

        // 64 pairs: far apart, around a step or two apart, and at both ends of the
        // range.
        for (int pair = 0; pair < 64; ++pair) {
            double a = lo + unit(rng) * (hi - lo);
            double b = pair < 16 ? lo + unit(rng) * (hi - lo) : a + (unit(rng) * 3.0 - 1.5) * step;
            if (pair >= 56) {
                a = (pair % 2) ? lo : hi;
                b = a + ((pair % 2) ? 1.0 : -1.0) * unit(rng) * 1.5 * step;
            }
            const float x = sanitise(s, static_cast<float>(a)), y = sanitise(s, static_cast<float>(b));
            INFO("pair " << x << " " << y);
            const bool sameSteps = quantisedSteps(s, x) == quantisedSteps(s, y);
            const bool sameValue =
                std::bit_cast<std::uint32_t>(quantise(s, x)) == std::bit_cast<std::uint32_t>(quantise(s, y));
            CHECK(sameSteps == sameValue);
            va.setAt(i, x);
            vb.setAt(i, y);
            makeRenderKey(va, ctx, *ka);
            makeRenderKey(vb, ctx, *kb);
            CHECK((*ka == *kb) == sameSteps);
            (sameSteps ? equalPairs : unequalPairs) += 1;
        }

        // Two values inside one step, and the next step up.
        const double firstStep = std::ceil(lo / step) + 1.0, lastStep = std::floor(hi / step) - 2.0;
        REQUIRE(lastStep > firstStep);
        const double centre = std::round(firstStep + unit(rng) * (lastStep - firstStep)) * step;
        const float x = static_cast<float>(centre - 0.3 * step), y = static_cast<float>(centre + 0.3 * step);
        const float z = static_cast<float>(centre + step);
        INFO("step " << centre << ": " << x << " and " << y << ", next " << z);
        va.setAt(i, x);
        vb.setAt(i, y);
        REQUIRE(va.at(i) != vb.at(i)); // two different stored values
        makeRenderKey(va, ctx, *ka);
        makeRenderKey(vb, ctx, *kb);
        CHECK(*ka == *kb);
        CHECK(ka->hash == kb->hash);
        if ((floats - 1) % renderEvery == 0) {
            voice.start(va);
            voice.voice->processTimbre(outA.data(), kSamples);
            voice.start(vb);
            voice.voice->processTimbre(outB.data(), kSamples);
            CHECK(nonFiniteSamples(outA) == 0);
            CHECK(nonFiniteSamples(outB) == 0);
            CHECK(sameBits(outA, outB));
            ++renderedPairs;
        }
        vb.setAt(i, z);
        makeRenderKey(vb, ctx, *kb);
        CHECK_FALSE(*ka == *kb);
        CHECK(ka->hash != kb->hash);
    }
    CHECK(floats > 300);
    CHECK(renderedPairs == (floats + renderEvery - 1) / renderEvery);
    CHECK(equalPairs > floats); // both directions of "if and only if" were exercised
    CHECK(unequalPairs > floats);
}

} // namespace

TEST_CASE("the key follows the display step, exactly as the render does", "[p4-cch-001][cachekey][params]") {
    keyFollowsDisplayStep(4);
}

TEST_CASE("the key follows the display step, with a render pair for every parameter",
          "[p4-cch-001][cachekey][params][slow]") {
    keyFollowsDisplayStep(1);
}

// The same over 0.25 s: hold times, beat lengths and retrigger offsets act long after the 16 ms above. Base 0
// holds in milliseconds, base 2 in beats.
TEST_CASE("two values inside one display step render the same kick to its end", "[p4-cch-001][cachekey][params][slow]") {
    constexpr std::size_t kSamples = 12000;
    const auto& reg = ParamRegistry::instance();
    VoiceRenderer voice;
    std::vector<float> outA(kSamples), outB(kSamples);
    std::size_t compared = 0;
    for (const std::size_t b : {std::size_t{0}, std::size_t{2}}) {
        const ParamValues base = allOnBase(b);
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const ParamSpec& s = reg[i];
            if (!s.keyed || s.type != ParamType::Float)
                continue;
            // The base's own step (moved off the ends of the range), so times stay inside the window.
            const double step = s.step;
            const double centre = std::clamp(std::round(base.at(i) / step), std::ceil(s.min / step) + 1.0,
                                             std::floor(s.max / step) - 1.0) * step;
            ParamValues va = base, vb = base;
            va.setAt(i, static_cast<float>(centre - 0.3 * step));
            vb.setAt(i, static_cast<float>(centre + 0.3 * step));
            INFO("base " << b << " " << s.key << " " << va.at(i) << " and " << vb.at(i));
            REQUIRE(va.at(i) != vb.at(i));
            REQUIRE(quantisedSteps(s, va.at(i)) == quantisedSteps(s, vb.at(i)));
            voice.start(va);
            voice.voice->processTimbre(outA.data(), kSamples);
            voice.start(vb);
            voice.voice->processTimbre(outB.data(), kSamples);
            CHECK(nonFiniteSamples(outA) == 0);
            CHECK(nonFiniteSamples(outB) == 0);
            CHECK(sameBits(outA, outB));
            ++compared;
        }
    }
    CHECK(compared > 600);
}

// ---------------------------------------- row 4

TEST_CASE("velocity is in the key only when it changes the timbre", "[p4-cch-001][cachekey]") {
    constexpr std::size_t kSamples = 2048;
    VoiceRenderer voice;
    auto render = [&](const ParamValues& v, int vel) {
        std::vector<float> out = voice.render(v, kSamples, kNote, vel);
        CHECK(nonFiniteSamples(out) == 0);
        return out;
    };
    ParamValues flat; // timbre depth 0 (the gain depth stays at its default, 1)
    REQUIRE(flat.get(pid::kVelTimbreDepth) == 0.0f);
    REQUIRE(flat.get(pid::kVelGainDepth) > 0.0f);
    const KeyPtr flatRef = keyOf(flat, context(kNote, 127));
    const auto flatAudio = render(flat, 127);
    REQUIRE(peakOf(flatAudio) > 0.1f);
    CHECK(flatRef->data[kWordVelocity] == -1);
    for (int vel = 1; vel <= 127; ++vel) {
        INFO("velocity " << vel);
        CHECK(*keyOf(flat, context(kNote, vel)) == *flatRef);
        CHECK(sameBits(render(flat, vel), flatAudio));
    }

    ParamValues shaped;
    shaped.set(pid::kVelTimbreDepth, 0.5f);
    shaped.set(pid::kVelBuckets, 4.0f);
    std::vector<KeyPtr> keys;
    std::vector<std::vector<float>> audio;
    for (int vel = 1; vel <= 127; ++vel) {
        keys.push_back(keyOf(shaped, context(kNote, vel)));
        audio.push_back(render(shaped, vel));
    }
    auto at = [](int vel) { return static_cast<std::size_t>(vel - 1); };
    for (const int a : {1, 31, 32, 33, 64, 127})
        for (const int b : {1, 31, 32, 33, 64, 127}) {
            INFO("velocities " << a << " and " << b);
            CHECK((*keys[at(a)] == *keys[at(b)]) == sameBits(audio[at(a)], audio[at(b)]));
        }
    std::size_t boundaries = 0;
    for (std::size_t i = 1; i < 127; ++i) {
        INFO("velocity " << i + 1);
        const bool sameKey = *keys[i] == *keys[i - 1];
        CHECK(sameKey == sameBits(audio[i], audio[i - 1]));
        boundaries += sameKey ? 0u : 1u;
    }
    CHECK(boundaries == 3); // four buckets
    // Out of range velocities key like the ends.
    CHECK(*keyOf(shaped, context(kNote, 0)) == *keys[at(1)]);
    CHECK(*keyOf(shaped, context(kNote, -20)) == *keys[at(1)]);
    CHECK(*keyOf(shaped, context(kNote, 500)) == *keys[at(127)]);
}

// ---------------------------------------- row 5

TEST_CASE("tempo is in the key only when something is synced", "[p4-cch-001][cachekey]") {
    constexpr std::size_t kSamples = 16384; // past the beat-held holds and the first retrigger hit
    VoiceRenderer voice;
    auto render = [&](const ParamValues& v, double bpm) {
        std::vector<float> out = voice.render(v, kSamples, kNote, kVelocity, bpm);
        CHECK(nonFiniteSamples(out) == 0);
        return out;
    };
    auto key = [&](const ParamValues& v, double bpm) { return keyOf(v, context(kNote, kVelocity, bpm)); };

    // Nothing synced, although beat lengths and beat lanes exist on things that
    // are off, an enabled lane runs in seconds and every beat value is set.
    ParamValues unsynced;
    put(unsynced, "tok.lengthMode", 1.0f);
    put(unsynced, "rumble.lengthMode", 1.0f);
    put(unsynced, "noise.lengthMode", 1.0f);
    put(unsynced, "tail.ampHoldBeats", 2.0f);
    put(unsynced, "lane1.syncMode", 1.0f);
    put(unsynced, "lane2.enabled", 1.0f);
    put(unsynced, "retrig.offsetBeats", 0.5f);
    const KeyPtr u60 = key(unsynced, 60.0);
    CHECK(u60->data[kWordTempo] == -1);
    const auto a60 = render(unsynced, 60.0);
    REQUIRE(peakOf(a60) > 0.1f);
    CHECK(*key(unsynced, 999.0) == *u60);
    CHECK(sameBits(render(unsynced, 999.0), a60));
    for (const double bpm : {std::numeric_limits<double>::quiet_NaN(), 0.0, 1e9, 150.0})
        CHECK(*key(unsynced, bpm) == *u60);

    struct Synced {
        std::string name;
        ParamValues v;
        bool audible; ///< the voice renders it (a lane without a target moves nothing)
    };
    std::vector<Synced> cases;
    for (const char* l : kLayerKeys) {
        Synced c{std::string("beat-held ") + l, {}, true};
        const std::string k = l;
        put(c.v, k + ".enabled", 1.0f);
        put(c.v, k + ".lengthMode", 1.0f);
        put(c.v, k + ".ampHoldBeats", 0.25f);
        put(c.v, k + ".ampDecay", 100.0f);
        cases.push_back(c);
    }
    {
        Synced c{"retrigger", {}, true};
        put(c.v, "retrig.enabled", 1.0f);
        put(c.v, "retrig.offsetBeats", 0.25f);
        cases.push_back(c);
    }
    for (std::uint32_t n = 0; n < pid::kNumLanes; ++n) {
        Synced c{"synced lane " + std::to_string(n + 1), {}, false};
        put(c.v, "lane" + std::to_string(n + 1) + ".enabled", 1.0f);
        put(c.v, "lane" + std::to_string(n + 1) + ".syncMode", 1.0f);
        cases.push_back(c);
    }
    for (std::uint32_t n = 0; n < pid::kNumLanes; ++n) {
        Synced c{"synced lane " + std::to_string(n + 1) + " on tail.level", {}, true};
        const std::string k = "lane" + std::to_string(n + 1);
        put(c.v, k + ".enabled", 1.0f);
        put(c.v, k + ".syncMode", 1.0f);
        put(c.v, k + ".target", static_cast<float>(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
        put(c.v, k + ".depth", -0.2f);
        put(c.v, k + ".lengthBeats", 0.5f);
        put(c.v, k + ".p2.value", 1.0f);
        cases.push_back(c);
    }
    for (const auto& c : cases) {
        INFO(c.name);
        const KeyPtr k150 = key(c.v, 150.0), k90 = key(c.v, 90.0);
        CHECK(k150->data[kWordTempo] == 150000);
        CHECK(k90->data[kWordTempo] == 90000);
        CHECK_FALSE(*k150 == *k90);
        CHECK(k150->hash != k90->hash);
        CHECK(*key(c.v, 150.0004) == *k150);
        CHECK_FALSE(*key(c.v, 150.001) == *k150);
        const std::array<std::pair<double, double>, 5> clamped{{{std::numeric_limits<double>::quiet_NaN(), 120.0},
                                                                {0.0, kMinBpm},
                                                                {1e9, kMaxBpm},
                                                                {-std::numeric_limits<double>::infinity(), kMinBpm},
                                                                {std::numeric_limits<double>::infinity(), kMaxBpm}}};
        for (const auto& [raw, as] : clamped) {
            INFO("bpm " << raw << " keys as " << as);
            CHECK(clampBpm(raw) == as);
            CHECK(*key(c.v, raw) == *key(c.v, clampBpm(raw)));
        }
        if (c.audible) {
            const auto a = render(c.v, 150.0);
            CHECK(sameBits(render(c.v, 150.0004), a));
            CHECK_FALSE(sameBits(render(c.v, 90.0), a));
        }
    }
}

// ---------------------------------------- row 6

TEST_CASE("note, rate, quality, curves and DSP version each move the key", "[p4-cch-001][cachekey]") {
    const ParamValues v = allOnBase(1);
    const RenderContext ctx = context();
    const KeyPtr ref = keyOf(v, ctx);
    CHECK(ref->data[kWordVersion] == kDspVersion);
    CHECK(ref->data[kWordSchema] == kParamSchemaVersion);
    CHECK(ref->data[kWordNote] == kNote);
    CHECK(ref->data[kWordRate] == 48000000);
    CHECK(ref->data[kWordQuality] == 1);
    CHECK(ref->data[kWordCurves] == 0);
    CHECK(ref->data[kWordCount] == static_cast<std::int64_t>(ParamRegistry::instance().size()));

    auto onlyWord = [&](const RenderKey& k, std::uint32_t word, std::int64_t value) {
        CHECK(differingWords(k, *ref) == std::vector<std::uint32_t>{word});
        CHECK(k.data[word] == value);
        CHECK(k.words == ref->words);
        CHECK(k.hash != ref->hash);
        CHECK_FALSE(k == *ref);
    };

    for (const int note : {0, kNote - 1, kNote + 1, 127}) {
        INFO("note " << note);
        RenderContext c = ctx;
        c.note = note;
        onlyWord(*keyOf(v, c), kWordNote, note);
    }
    for (const double sr : {44100.0, 88200.0, 96000.0, 192000.0, 48000.001}) {
        INFO("rate " << sr);
        RenderContext c = ctx;
        c.sampleRate = sr;
        onlyWord(*keyOf(v, c), kWordRate, std::llround(sr * 1000.0));
    }
    const std::array<std::pair<RenderQuality, std::int64_t>, 3> qualities{
        {{RenderQuality::Eco, 0}, {RenderQuality::LiveHq, 2}, {RenderQuality::Reference, 3}}};
    for (const auto& [q, code] : qualities) {
        INFO("quality code " << code);
        RenderContext c = ctx;
        c.quality = q;
        onlyWord(*keyOf(v, c), kWordQuality, code);
    }
    {
        RenderContext c = ctx;
        c.quality = static_cast<RenderQuality>(100);
        onlyWord(*keyOf(v, c), kWordQuality, -2);
    }
    {
        CurveSet one, two;
        const std::array<CurvePoint, 2> line{{{-1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
        const std::array<CurvePoint, 2> bent{{{-1.0f, -1.0f, 0.5f}, {1.0f, 1.0f, 0.0f}}};
        REQUIRE(one.set(0, line));
        REQUIRE(two.set(0, bent));
        REQUIRE(hashCurves(one) != 0);
        REQUIRE(hashCurves(one) != hashCurves(two));
        CHECK(hashCurves(CurveSet{}) == 0);
        for (const auto* set : {&one, &two}) {
            RenderContext c = ctx;
            c.curvesHash = hashCurves(*set);
            onlyWord(*keyOf(v, c), kWordCurves, static_cast<std::int64_t>(c.curvesHash));
        }
        RenderContext top = ctx;
        top.curvesHash = std::uint64_t{1} << 63;
        onlyWord(*keyOf(v, top), kWordCurves, std::numeric_limits<std::int64_t>::min());
    }
    auto versioned = std::make_unique<RenderKey>();
    makeRenderKey(v, ctx, *versioned, kDspVersion);
    CHECK(*versioned == *ref);
    CHECK(versioned->hash == ref->hash);
    makeRenderKey(v, ctx, *versioned, kDspVersion + 1);
    onlyWord(*versioned, kWordVersion, kDspVersion + 1);
}

// ---------------------------------------- row 7

TEST_CASE("a forced hash collision is rejected by the full key", "[p4-cch-001][cachekey]") {
    const RenderContext ctx = context();
    const KeyPtr a = keyOf(ParamValues{}, ctx);
    ParamValues other;
    put(other, "tail.level", -4.0f);
    const KeyPtr b = keyOf(other, ctx);
    REQUIRE(a->hash != b->hash);
    REQUIRE(a->words == b->words);
    b->hash = a->hash;
    CHECK_FALSE(*a == *b);
    CHECK_FALSE(*b == *a);

    auto c = std::make_unique<RenderKey>(*a);
    CHECK(*c == *a);
    // Equal words and hash, another word count.
    c->words = a->words - 1;
    CHECK_FALSE(*c == *a);
    CHECK_FALSE(*a == *c);
    c->words = a->words + 1;
    c->data[a->words] = 0;
    CHECK_FALSE(*c == *a);
    CHECK_FALSE(*a == *c);
    c->words = 0;
    CHECK_FALSE(*c == *a);
    c->words = a->words;
    // Every word within the count is compared, header and last parameter
    // included.
    for (std::uint32_t i = 0; i < a->words; ++i) {
        c->data[i] += 1;
        INFO("word " << i);
        CHECK_FALSE(*c == *a);
        CHECK_FALSE(*a == *c);
        c->data[i] -= 1;
    }
    // Words beyond the count are ignored.
    REQUIRE(a->words < a->data.size());
    c->data[a->words] = 12345;
    c->data[c->data.size() - 1] = -7;
    CHECK(*c == *a);
    CHECK(*a == *c);
    // A different hash with equal words is unequal: the hash is part of the
    // identity.
    c->hash = a->hash ^ 1u;
    CHECK_FALSE(*c == *a);
}

// ---------------------------------------- row 8

TEST_CASE("exact list of keyed parameters that are not audible", "[p4-cch-001][cachekey][params][slow][threads]") {
    constexpr std::size_t kSamples = 12000; // 0.25 s
    constexpr std::size_t kChunk = 1024;
    const auto& reg = ParamRegistry::instance();
    const std::set<std::string> listed = expectedInert();
    for (const auto& k : listed) {
        const std::size_t i = indexOfKey(k);
        INFO(k);
        CHECK(reg[i].keyed);
    }

    std::vector<ParamValues> bases;
    std::vector<std::vector<float>> refs;
    {
        VoiceRenderer voice;
        for (std::size_t b = 0; b < kNumBases; ++b) {
            INFO("base " << b);
            bases.push_back(allOnBase(b));
            const GraphDesc d = describeGraph(bases.back(), CurveSet{});
            // Nothing dropped by the chain cap or the layout rule: every block is
            // really on.
            CHECK((d.issues & (kIssueChainTooLong | kIssueLayoutRejected)) == 0u);
            std::size_t active = 0;
            for (std::size_t r = 0; r < kNumRoutes; ++r)
                active += d.activeCount(static_cast<Route>(r));
            // 4 shaper groups, 20 bells and the 7 rendered effects (4 reserved ones
            // pass through).
            CHECK(active == 31);
            refs.push_back(voice.render(bases.back(), kSamples));
            REQUIRE(nonFiniteSamples(refs.back()) == 0);
            REQUIRE(peakOf(refs.back()) > 0.05f);
            REQUIRE(sameBits(voice.render(bases.back(), kSamples), refs.back()));
        }
    }

    // Measure: a parameter is audible if one probe in one base changes one
    // sample.
    std::vector<std::size_t> keyed;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].keyed)
            keyed.push_back(i);
    std::vector<char> audible(keyed.size(), 0);
    std::atomic<std::size_t> next{0};
    std::atomic<std::size_t> dirty{0}; // voices whose reuse changed a base render
    std::atomic<std::size_t> nonFinite{0}; // NaN or infinite samples in any probe render
    auto work = [&] {
        VoiceRenderer voice;
        std::vector<float> out(kChunk);
        for (std::size_t n = next++; n < keyed.size(); n = next++) {
            const std::size_t i = keyed[n];
            for (std::size_t b = 0; b < kNumBases && !audible[n]; ++b) {
                for (const float x : probesFor(reg[i], bases[b].at(i))) {
                    ParamValues v = bases[b];
                    v.setAt(i, x);
                    voice.start(v);
                    for (std::size_t at = 0; at < kSamples && !audible[n]; at += kChunk) {
                        const std::size_t m = std::min(kChunk, kSamples - at);
                        voice.voice->processTimbre(out.data(), m);
                        nonFinite += nonFiniteSamples(out.data(), m);
                        if (std::memcmp(out.data(), refs[b].data() + at, m * sizeof(float)) != 0)
                            audible[n] = 1;
                    }
                    if (audible[n])
                        break;
                }
            }
        }
        for (std::size_t b = 0; b < kNumBases; ++b)
            if (!sameBits(voice.render(bases[b], kSamples), refs[b]))
                ++dirty;
    };
    const unsigned threads = std::clamp(std::thread::hardware_concurrency(), 1u, 4u);
    std::vector<std::thread> pool;
    for (unsigned t = 0; t + 1 < threads; ++t)
        pool.emplace_back(work);
    work();
    for (auto& t : pool)
        t.join();
    // A reused voice renders every base as before, so a difference above came
    // from the parameter.
    REQUIRE(dirty.load() == 0);
    CHECK(nonFinite.load() == 0);

    std::string audibleButListed, inertButNotListed;
    std::size_t inert = 0;
    for (std::size_t n = 0; n < keyed.size(); ++n) {
        const std::string& k = reg[keyed[n]].key;
        inert += audible[n] ? 0u : 1u;
        if (audible[n] && listed.count(k))
            audibleButListed += k + " ";
        if (!audible[n] && !listed.count(k))
            inertButNotListed += k + " ";
    }
    INFO("keyed " << keyed.size() << ", inert " << inert << ", listed " << listed.size());
    INFO("listed as inert but audible: " << audibleButListed);
    INFO("inert but not listed: " << inertButNotListed);
    CHECK(audibleButListed.empty());
    CHECK(inertButNotListed.empty());

    // Notch and band-pass bells (D-644): each sounds, unlike no bell and unlike
    // the other, and moves the key.
    {
        VoiceRenderer voice;
        const RenderContext ctx = context();
        for (std::uint32_t i = 0; i < pid::kNumEqBells; ++i) {
            const std::string k = eqKey(i);
            INFO(k);
            ParamValues off = bases[0];
            put(off, k + ".enabled", 0.0f);
            const auto without = voice.render(off, kSamples);
            CHECK(nonFiniteSamples(without) == 0);
            std::vector<float> last;
            for (const float type : {5.0f, 6.0f}) {
                ParamValues v = bases[0];
                put(v, k + ".type", type);
                const auto x = voice.render(v, kSamples);
                CHECK(nonFiniteSamples(x) == 0);
                CHECK_FALSE(sameBits(x, without));
                CHECK_FALSE(sameBits(x, last));
                last = x;
                CHECK_FALSE(*keyOf(v, ctx) == *keyOf(bases[0], ctx));
            }
            CHECK_FALSE(sameBits(without, refs[0]));
        }
    }

    // Playback-only and macro parameters: neither the key nor the cacheable
    // product (B) moves.
    // Stereo width (D-608) is a stage after the cache.
    std::vector<std::string> outside{"master.gain",       "vel.gainDepth", "voice.declickMs",   "widener.enabled", "widener.width",
                                     "widener.lowBypass", "widener.freq",  "monoBelow.enabled", "monoBelow.freq"};
    for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
        outside.push_back("macro" + std::to_string(m + 1));
    std::size_t notKeyed = 0;
    for (std::size_t i = 0; i < reg.size(); ++i)
        notKeyed += reg[i].keyed ? 0u : 1u;
    CHECK(notKeyed == outside.size()); // and nothing else is left out of the key

    ReferenceRenderer renderer;
    RenderRequest request;
    request.note = kNote;
    request.velocity = kVelocity;
    request.bpm = kBpm;
    request.sampleRate = kSr;
    ParamValues base = allOnBase(0);
    put(base, "voice.length", 0.25f);
    const RenderContext ctx = context();
    const KeyPtr refKey = keyOf(base, ctx);
    std::vector<float> productB, again;
    REQUIRE(renderer.render(base, request, productB));
    CHECK(nonFiniteSamples(productB) == 0);
    REQUIRE(peakOf(productB) > 0.05f);
    for (const auto& k : outside) {
        const std::size_t i = indexOfKey(k);
        CHECK_FALSE(reg[i].keyed);
        for (const float x : probesFor(reg[i], base.at(i))) {
            INFO(k << " -> " << x);
            ParamValues v = base;
            v.setAt(i, x);
            CHECK(*keyOf(v, ctx) == *refKey);
            REQUIRE(renderer.render(v, request, again));
            CHECK(nonFiniteSamples(again) == 0);
            CHECK(sameBits(again, productB));
        }
    }
    // The normaliser is not in the voice but is in the cacheable product: both of its parameters move
    // product B and the key.
    ParamValues normalised = base;
    put(normalised, "out.normalise", 1.0f);
    ParamValues quieter = normalised;
    put(quieter, "out.targetLufs", normalised.at(indexOfKey("out.targetLufs")) - 3.0f);
    std::vector<float> productNormalised, productQuieter;
    REQUIRE(renderer.render(normalised, request, productNormalised));
    REQUIRE(renderer.render(quieter, request, productQuieter));
    CHECK(nonFiniteSamples(productNormalised) == 0);
    CHECK(nonFiniteSamples(productQuieter) == 0);
    CHECK_FALSE(sameBits(productNormalised, productB));
    CHECK_FALSE(sameBits(productQuieter, productNormalised));
    CHECK_FALSE(*keyOf(normalised, ctx) == *refKey);
    CHECK_FALSE(*keyOf(quieter, ctx) == *keyOf(normalised, ctx));
    // Control: the probe is real, the delivered kick (playback gain applied) does
    // move.
    RenderOptions delivered;
    delivered.applyPlaybackGain = true;
    std::vector<float> loud, quiet;
    ParamValues v = base;
    put(v, "master.gain", -12.0f);
    REQUIRE(renderer.render(base, request, loud, nullptr, delivered));
    REQUIRE(renderer.render(v, request, quiet, nullptr, delivered));
    CHECK(nonFiniteSamples(loud) == 0);
    CHECK(nonFiniteSamples(quiet) == 0);
    CHECK_FALSE(sameBits(loud, quiet));
}

// ---------------------------------------- row 10

TEST_CASE("building a key allocates nothing", "[p4-cch-001][cachekey][realtime]") {
    std::mt19937_64 rng(0xA110C);
    std::vector<ParamValues> states;
    states.push_back(ParamValues{});
    states.push_back(allOnBase(0));
    states.push_back(allOnBase(2));
    for (int i = 0; i < 5; ++i)
        states.push_back(randomState(rng));
    auto key = std::make_unique<RenderKey>();
    std::uint64_t mixed = 0;
    const long allocBefore = km::test::audioThreadAllocations();
    const long freeBefore = km::test::audioThreadDeallocations();
    long allocations = 0, deallocations = 0;
    {
        km::test::AudioThreadScope audio;
        auto run = [&]() noexcept KM_REALTIME {
            RenderContext ctx;
            for (int i = 0; i < 1000; ++i) {
                ctx.note = i % 128;
                ctx.velocity = 1 + i % 127;
                ctx.bpm = 100.0 + i;
                ctx.curvesHash = static_cast<std::uint64_t>(i);
                const ParamValues& v = states[static_cast<std::size_t>(i) % states.size()];
                if (i % 2)
                    makeRenderKey(v, ctx, *key);
                else
                    makeRenderKey(v, ctx, *key, kDspVersion);
                mixed ^= key->hash;
            }
        };
        run();
        allocations = km::test::audioThreadAllocations() - allocBefore;
        deallocations = km::test::audioThreadDeallocations() - freeBefore;
    }
    CHECK(mixed != 0);
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out in this build (RTSan checks the "
             "lambda)");
    CHECK(allocations == 0);
    CHECK(deallocations == 0);
    // Control: the counter sees an allocation and a free on a marked thread.
    long seenAlloc = 0, seenFree = 0;
    {
        km::test::AudioThreadScope audio;
        const long a = km::test::audioThreadAllocations(), f = km::test::audioThreadDeallocations();
        void* volatile p = ::operator new(16);
        ::operator delete(p);
        seenAlloc = km::test::audioThreadAllocations() - a;
        seenFree = km::test::audioThreadDeallocations() - f;
    }
    CHECK(seenAlloc == 1);
    CHECK(seenFree == 1);
}

// ---------------------------------------- rows 3 and 4 against product B

namespace {

/// Samples whose bit patterns differ; every unmatched sample of a length difference counts. Bit
/// patterns, so a NaN cannot hide.
std::size_t differingSamples(const std::vector<float>& a, const std::vector<float>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    std::size_t d = std::max(a.size(), b.size()) - n;
    for (std::size_t i = 0; i < n; ++i)
        d += std::bit_cast<std::uint32_t>(a[i]) != std::bit_cast<std::uint32_t>(b[i]) ? 1u : 0u;
    return d;
}

struct ProductB {
    std::vector<float> audio;
    RenderReport report;
    bool ok = false;
};

RenderRequest requestFor(double sampleRate = kSr, int velocity = kVelocity) {
    RenderRequest r;
    r.note = kNote;
    r.velocity = velocity;
    r.bpm = kBpm;
    r.sampleRate = sampleRate;
    return r;
}

/// The key a cache would file that render under.
KeyPtr productKey(const ParamValues& v, const RenderRequest& r) {
    RenderContext c = context(r.note, r.velocity, r.bpm);
    c.sampleRate = r.sampleRate;
    c.quality = RenderQuality::Reference;
    return keyOf(v, c);
}

/// The cacheable render: default options, so no playback gain. No Catch assertion: also used on
/// worker threads.
ProductB productB(ReferenceRenderer& renderer, const ParamValues& v, const RenderRequest& r) {
    ProductB p;
    p.ok = renderer.render(v, r, p.audio, &p.report);
    return p;
}

/// out.normalise forced on, everything else as given.
ParamValues normalisedState(const ParamValues& v) {
    ParamValues n = v;
    put(n, "out.normalise", 1.0f);
    return n;
}

/// Another stored value with the same display step as x: `offset` steps (below 0.5 in size) from
/// the step's value. Pulled towards it where float rounding would cross the edge; a range end
/// gives the step's value itself.
float inStep(const ParamSpec& s, float x, double offset) {
    const std::int64_t n = quantisedSteps(s, x);
    const float centre = quantise(s, x);
    for (double f = offset; std::abs(f) > 1e-3; f *= 0.9) {
        const float y = sanitise(s, static_cast<float>(static_cast<double>(centre) + f * static_cast<double>(s.step)));
        if (quantisedSteps(s, y) == n)
            return y;
    }
    return centre;
}

/// Every keyed Float parameter moved inside its own step, 0.40 to 0.499 of a step from the step's
/// value: direction +1 up, -1 down, 0 a seeded side per parameter.
ParamValues jitterKeyed(const ParamValues& v, std::mt19937_64& rng, int direction) {
    const auto& reg = ParamRegistry::instance();
    std::uniform_real_distribution<double> size(0.40, 0.499);
    ParamValues out = v;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        if (!s.keyed || s.type != ParamType::Float)
            continue;
        const int side = direction != 0 ? direction : ((rng() & 1u) ? 1 : -1);
        out.setAt(i, inStep(s, v.at(i), side * size(rng)));
    }
    return out;
}

/// Names of the parameters whose key word differs between two keys, and of the header words.
std::string differingKeyWords(const RenderKey& a, const RenderKey& b) {
    const auto& reg = ParamRegistry::instance();
    std::vector<std::string> keyed;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].keyed)
            keyed.push_back(reg[i].key);
    std::string out;
    for (const std::uint32_t w : differingWords(a, b)) {
        if (w >= RenderKey::kHeaderWords && w - RenderKey::kHeaderWords < keyed.size())
            out += keyed[w - RenderKey::kHeaderWords];
        else
            out += "header word " + std::to_string(w);
        out += " (" + std::to_string(a.data[w]) + " / " + std::to_string(b.data[w]) + ") ";
    }
    return out;
}

/// The jitter is real: the raw values differ while every display step agrees.
void requireJitterInStep(const ParamValues& base, const ParamValues& up, const ParamValues& down) {
    const auto& reg = ParamRegistry::instance();
    std::size_t floats = 0, moved = 0, movedUp = 0, movedDown = 0, offStepSteps = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        if (quantisedSteps(s, up.at(i)) != quantisedSteps(s, base.at(i)) ||
            quantisedSteps(s, down.at(i)) != quantisedSteps(s, base.at(i)))
            ++offStepSteps;
        if (!s.keyed || s.type != ParamType::Float)
            continue;
        ++floats;
        movedUp += up.at(i) != base.at(i) ? 1u : 0u;
        movedDown += down.at(i) != base.at(i) ? 1u : 0u;
        moved += up.at(i) != down.at(i) ? 1u : 0u;
    }
    REQUIRE(offStepSteps == 0);
    REQUIRE(floats > 300);
    REQUIRE(moved == floats); // every one has two different stored values in its step
    REQUIRE(movedUp > floats / 2);
    REQUIRE(movedDown > floats / 4); // many parameters sit at their minimum
}

/// The normaliser is really in the product: it ran, measured a level and applied a gain.
void requireNormaliserRan(const km::test::CorpusEntry& e, const RenderReport& r) {
    REQUIRE(r.normalised);
    if (e.silentByDesign())
        return;
    REQUIRE(r.measuredLufs > km::dsp::LoudnessMeter::kFloorLufs);
    REQUIRE(r.measuredLufs != 0.0);
    REQUIRE(r.normaliserGainDb != 0.0);
}

/// Every corpus state gets the two keys; the states named in `renderOnly` (all of them when it is
/// empty) also the three renders.
void valuesInsideOneStepOverTheCorpus(const std::set<std::string>& renderOnly) {
    constexpr std::uint64_t kSeed = 0x0FF57E9;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    REQUIRE(km::test::corpus().size() > km::test::kExpectedFixtureCount);
    ReferenceRenderer renderer;
    const RenderRequest request = requestFor();
    std::size_t rendered = 0;
    for (const auto& e : km::test::corpus()) {
        INFO("state " << e.name);
        REQUIRE(e.load.ok);
        // The base as loaded (macros can leave it off step), then every keyed Float near the upper
        // and near the lower half step edge.
        const ParamValues base = normalisedState(e.effective);
        const ParamValues up = jitterKeyed(base, rng, 1), down = jitterKeyed(base, rng, -1);
        requireJitterInStep(base, up, down);
        const KeyPtr k = productKey(base, request), kUp = productKey(up, request), kDown = productKey(down, request);
        {
            INFO("upper edge: " << differingKeyWords(*k, *kUp));
            CHECK(*kUp == *k);
        }
        {
            INFO("lower edge: " << differingKeyWords(*k, *kDown));
            CHECK(*kDown == *k);
        }
        if (!renderOnly.empty() && renderOnly.count(e.name) == 0)
            continue;
        ++rendered;
        const ProductB a = productB(renderer, base, request);
        const ProductB b = productB(renderer, up, request);
        const ProductB c = productB(renderer, down, request);
        REQUIRE(a.ok);
        REQUIRE(b.ok);
        REQUIRE(c.ok);
        requireNormaliserRan(e, a.report);
        requireNormaliserRan(e, b.report);
        requireNormaliserRan(e, c.report);
        CHECK(nonFiniteSamples(a.audio) == 0);
        CHECK(nonFiniteSamples(b.audio) == 0);
        CHECK(nonFiniteSamples(c.audio) == 0);
        CHECK(differingSamples(b.audio, a.audio) == 0);
        CHECK(differingSamples(c.audio, a.audio) == 0);
        CHECK(differingSamples(c.audio, b.audio) == 0); // both off step
    }
    REQUIRE(rendered == (renderOnly.empty() ? km::test::corpus().size() : renderOnly.size()));
}

} // namespace

TEST_CASE("values inside one display step share a key over the corpus and one reference render",
          "[p4-cch-001][cachekey][params][product]") {
    valuesInsideOneStepOverTheCorpus({"effects_all_on"});
}

TEST_CASE("values inside one display step share a key and a reference render over the corpus",
          "[p4-cch-001][cachekey][params][product][slow]") {
    valuesInsideOneStepOverTheCorpus({});
}

TEST_CASE("two normaliser targets inside one display step render the same bits",
          "[p4-cch-001][cachekey][params][product]") {
    const std::size_t target = indexOfKey("out.targetLufs");
    const ParamSpec& s = ParamRegistry::instance()[target];
    ReferenceRenderer renderer;
    const RenderRequest request = requestFor();
    for (const char* name : {"all_layers_default", "effects_all_on", "heavy_drive_chain"}) {
        INFO("state " << name);
        const auto* e = km::test::findEntry(name);
        REQUIRE(e != nullptr);
        REQUIRE(e->load.ok);
        ParamValues lower = normalisedState(e->effective), upper = lower;
        lower.setAt(target, -8.0049f); // the pair of the evaluation
        upper.setAt(target, -7.9951f);
        REQUIRE(lower.at(target) != upper.at(target));
        REQUIRE(quantisedSteps(s, lower.at(target)) == quantisedSteps(s, upper.at(target)));
        const KeyPtr kl = productKey(lower, request), ku = productKey(upper, request);
        CHECK(*kl == *ku);
        CHECK(kl->hash == ku->hash);
        const ProductB a = productB(renderer, lower, request);
        const ProductB b = productB(renderer, upper, request);
        REQUIRE(a.ok);
        REQUIRE(b.ok);
        requireNormaliserRan(*e, a.report);
        requireNormaliserRan(*e, b.report);
        CHECK(nonFiniteSamples(a.audio) == 0);
        CHECK(nonFiniteSamples(b.audio) == 0);
        CHECK(a.report.normaliserGainDb == b.report.normaliserGainDb);
        CHECK(differingSamples(a.audio, b.audio) == 0);
    }
}

namespace {

/// The converse over `states`: at least `minSounding` of them sound different one normaliser step
/// away, and at least `minPairs` pairs of them sound different from each other.
void differentRenderDifferentKey(const std::vector<const km::test::CorpusEntry*>& states, std::size_t minSounding,
                                 std::size_t minPairs) {
    const std::size_t target = indexOfKey("out.targetLufs");
    const ParamSpec& s = ParamRegistry::instance()[target];
    ReferenceRenderer renderer;
    const RenderRequest request = requestFor();
    std::vector<std::vector<float>> audio;
    std::vector<KeyPtr> keys;
    std::size_t sounding = 0;
    for (const auto* entry : states) {
        const km::test::CorpusEntry& e = *entry;
        INFO("state " << e.name);
        const ParamValues base = normalisedState(e.effective);
        const ProductB a = productB(renderer, base, request);
        REQUIRE(a.ok);
        requireNormaliserRan(e, a.report);
        CHECK(nonFiniteSamples(a.audio) == 0);
        audio.push_back(a.audio);
        keys.push_back(productKey(base, request));

        // One display step of the normaliser target.
        ParamValues moved = base;
        const double step = base.at(target) - s.step >= s.min ? -s.step : s.step;
        moved.setAt(target, static_cast<float>(quantise(s, base.at(target)) + step));
        REQUIRE(quantisedSteps(s, moved.at(target)) != quantisedSteps(s, base.at(target)));
        const ProductB b = productB(renderer, moved, request);
        REQUIRE(b.ok);
        CHECK(nonFiniteSamples(b.audio) == 0);
        if (differingSamples(a.audio, b.audio) != 0) {
            ++sounding;
            CHECK_FALSE(*productKey(moved, request) == *keys.back());
        }
    }
    CHECK(sounding >= minSounding);
    // And between any two of the states.
    std::size_t differentPairs = 0;
    for (std::size_t i = 0; i < states.size(); ++i)
        for (std::size_t j = i + 1; j < states.size(); ++j)
            if (differingSamples(audio[i], audio[j]) != 0) {
                ++differentPairs;
                INFO("states " << states[i]->name << " and " << states[j]->name);
                CHECK_FALSE(*keys[i] == *keys[j]);
            }
    CHECK(differentPairs >= minPairs);
}

} // namespace

TEST_CASE("a different sounding reference render has a different key", "[p4-cch-001][cachekey][params][product]") {
    std::vector<const km::test::CorpusEntry*> states;
    for (const char* name : {"all_layers_default", "effects_all_on", "heavy_drive_chain"}) {
        const auto* e = km::test::findEntry(name);
        REQUIRE(e != nullptr);
        REQUIRE(e->load.ok);
        states.push_back(e);
    }
    differentRenderDifferentKey(states, 3, 3); // every one moves, every pair differs
}

TEST_CASE("a different sounding reference render has a different key over the corpus",
          "[p4-cch-001][cachekey][params][product][slow]") {
    std::vector<const km::test::CorpusEntry*> states;
    for (const auto& e : km::test::corpus())
        states.push_back(&e);
    // The two silent states and a state whose gain sits on the maximum cut do not move.
    REQUIRE(states.size() > 3);
    differentRenderDifferentKey(states, states.size() - 3, states.size() + 1);
}

TEST_CASE("seeded jitter rounds over the corpus keep key and reference render",
          "[p4-cch-001][cachekey][params][product][slow]") {
    constexpr std::uint64_t kSeed = 0x17E12A7E;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    ReferenceRenderer renderer;
    for (const auto& e : km::test::corpus()) {
        INFO("state " << e.name);
        for (const int velocity : {1, 64, 127}) {
            INFO("velocity " << velocity);
            const RenderRequest request = requestFor(kSr, velocity);
            // Mixed sides, and an off-step base: the two sides are compared with each other.
            const ParamValues x = jitterKeyed(normalisedState(e.effective), rng, 0);
            const ParamValues y = jitterKeyed(x, rng, 0);
            const KeyPtr kx = productKey(x, request), ky = productKey(y, request);
            INFO(differingKeyWords(*kx, *ky));
            CHECK(*kx == *ky);
            const ProductB a = productB(renderer, x, request);
            const ProductB b = productB(renderer, y, request);
            REQUIRE(a.ok);
            REQUIRE(b.ok);
            requireNormaliserRan(e, a.report);
            CHECK(nonFiniteSamples(a.audio) == 0);
            CHECK(nonFiniteSamples(b.audio) == 0);
            CHECK(differingSamples(a.audio, b.audio) == 0);
        }
    }
}

TEST_CASE("each parameter on its own keeps key and reference render inside a step",
          "[p4-cch-001][cachekey][params][product][slow][threads]") {
    const auto& reg = ParamRegistry::instance();
    // Every block on with a timbre depth of 0.5, and a plain kick with depth 0 (the velocity word is
    // off there). Both normalised and short, so one render per parameter and side stays cheap.
    std::vector<std::pair<std::string, ParamValues>> bases;
    bases.emplace_back("all on", normalisedState(allOnBase(0)));
    bases.emplace_back("default", normalisedState(ParamValues{}));
    for (auto& base : bases)
        put(base.second, "voice.length", 0.1f);
    REQUIRE(bases[1].second.get(pid::kVelTimbreDepth) == 0.0f);
    const RenderRequest request = requestFor();

    std::vector<std::size_t> keyed;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].keyed)
            keyed.push_back(i);

    for (const auto& entry : bases) {
        const ParamValues& base = entry.second;
        INFO("base " << entry.first);
        ReferenceRenderer mainRenderer;
        const ProductB ref = productB(mainRenderer, base, request);
        REQUIRE(ref.ok);
        REQUIRE(ref.report.normalised);
        REQUIRE(ref.report.measuredLufs > km::dsp::LoudnessMeter::kFloorLufs);
        REQUIRE(ref.report.normaliserGainDb != 0.0);
        REQUIRE(nonFiniteSamples(ref.audio) == 0);
        const KeyPtr refKey = productKey(base, request);

        std::string keyMoved, bitsMoved, soundingSameKey, nonFinite;
        std::size_t jittered = 0, sounding = 0, failedRenders = 0;
        std::mutex lock;
        std::atomic<std::size_t> next{0};
        auto work = [&] {
            ReferenceRenderer renderer;
            for (std::size_t n = next++; n < keyed.size(); n = next++) {
                const std::size_t i = keyed[n];
                const ParamSpec& s = reg[i];
                auto note = [&](std::string& list, const std::string& what) {
                    const std::lock_guard<std::mutex> hold(lock);
                    list += s.key + what + " ";
                };
                auto renderOf = [&](const ParamValues& v) {
                    const ProductB p = productB(renderer, v, request);
                    const std::lock_guard<std::mutex> hold(lock);
                    failedRenders += p.ok ? 0u : 1u;
                    if (nonFiniteSamples(p.audio) != 0)
                        nonFinite += s.key + " ";
                    return p;
                };
                if (s.type == ParamType::Float) {
                    for (const double offset : {0.49, -0.49}) {
                        ParamValues v = base;
                        v.setAt(i, inStep(s, base.at(i), offset));
                        if (v.at(i) == base.at(i) || quantisedSteps(s, v.at(i)) != quantisedSteps(s, base.at(i)))
                            continue; // a range end has one side
                        {
                            const std::lock_guard<std::mutex> hold(lock);
                            ++jittered;
                        }
                        const std::string side = offset > 0 ? "[up]" : "[down]";
                        if (!(*productKey(v, request) == *refKey))
                            note(keyMoved, side);
                        if (differingSamples(renderOf(v).audio, ref.audio) != 0)
                            note(bitsMoved, side);
                    }
                }
                // The converse: the next step, and a different key whenever a bit differs.
                const float step = s.type == ParamType::Float ? s.step : 1.0f;
                const float from = quantise(s, base.at(i));
                ParamValues v = base;
                v.setAt(i, from + step <= s.max ? from + step : from - step);
                if (quantisedSteps(s, v.at(i)) == quantisedSteps(s, base.at(i)))
                    continue;
                if (differingSamples(renderOf(v).audio, ref.audio) != 0) {
                    {
                        const std::lock_guard<std::mutex> hold(lock);
                        ++sounding;
                    }
                    if (*productKey(v, request) == *refKey)
                        note(soundingSameKey, "");
                }
            }
        };
        const unsigned threads = std::clamp(std::thread::hardware_concurrency(), 1u, 4u);
        std::vector<std::thread> pool;
        for (unsigned t = 0; t + 1 < threads; ++t)
            pool.emplace_back(work);
        work();
        for (auto& t : pool)
            t.join();

        CHECK(failedRenders == 0);
        CHECK(jittered > 400);
        CHECK(sounding > 10);
        INFO("same step, key differs: " << keyMoved);
        INFO("same step, render differs: " << bitsMoved);
        INFO("render differs, same key: " << soundingSameKey);
        INFO("non-finite samples: " << nonFinite);
        CHECK(keyMoved.empty());
        CHECK(bitsMoved.empty());
        CHECK(soundingSameKey.empty());
        CHECK(nonFinite.empty());
    }
}

TEST_CASE("a velocity timbre depth inside the zero step keys and sounds like zero",
          "[p4-cch-001][cachekey][params][product]") {
    constexpr std::size_t kSamples = 2048;
    const std::size_t depth = indexOfKey("vel.timbreDepth");
    const ParamSpec& s = ParamRegistry::instance()[depth];
    const float step = s.step;
    ParamValues zero;
    put(zero, "vel.buckets", 4.0f);
    REQUIRE(zero.at(depth) == 0.0f);
    auto with = [&](float d) {
        ParamValues v = zero;
        v.setAt(depth, d);
        return v;
    };
    const ParamValues third = with(0.3f * step), under = with(0.49f * step), over = with(0.51f * step),
                      one = with(step);
    for (const auto* v : {&third, &under, &over})
        REQUIRE(v->at(depth) > 0.0f); // stored values that differ from 0 and from one step
    REQUIRE(over.at(depth) != one.at(depth));
    REQUIRE(quantisedSteps(s, third.at(depth)) == 0);
    REQUIRE(quantisedSteps(s, under.at(depth)) == 0);
    REQUIRE(quantisedSteps(s, over.at(depth)) == 1);
    REQUIRE(quantisedSteps(s, one.at(depth)) == 1);

    VoiceRenderer voice;
    auto timbre = [&](const ParamValues& v, int vel) {
        std::vector<float> out = voice.render(v, kSamples, kNote, vel);
        CHECK(nonFiniteSamples(out) == 0);
        return out;
    };
    for (const int vel : {1, 31, 32, 64, 96, 127}) {
        INFO("velocity " << vel);
        const KeyPtr k0 = keyOf(zero, context(kNote, vel)), k1 = keyOf(one, context(kNote, vel));
        const auto a0 = timbre(zero, vel), a1 = timbre(one, vel);
        REQUIRE(peakOf(a0) > 0.1f);
        REQUIRE(nonFiniteSamples(a0) == 0);
        REQUIRE(nonFiniteSamples(a1) == 0);
        for (const auto* v : {&third, &under}) {
            INFO("depth " << v->at(depth) << " as 0");
            const KeyPtr k = keyOf(*v, context(kNote, vel));
            INFO(differingKeyWords(*k, *k0));
            CHECK(*k == *k0);
            CHECK(k->hash == k0->hash);
            CHECK(differingSamples(timbre(*v, vel), a0) == 0);
        }
        {
            INFO("depth " << over.at(depth) << " as one step");
            const KeyPtr k = keyOf(over, context(kNote, vel));
            CHECK(*k == *k1);
            CHECK_FALSE(*k == *k0);
            CHECK(differingSamples(timbre(over, vel), a1) == 0);
        }
    }
    // One step is not inert: below the top bucket it changes the kick.
    CHECK(differingSamples(timbre(one, 1), timbre(zero, 1)) != 0);
    // Inside the zero step every velocity is one entry.
    CHECK(*keyOf(third, context(kNote, 1)) == *keyOf(third, context(kNote, 127)));
    CHECK(differingSamples(timbre(third, 1), timbre(third, 127)) == 0);
    // The cacheable product agrees.
    ReferenceRenderer renderer;
    const RenderRequest soft = requestFor(kSr, 1);
    const ProductB a = productB(renderer, zero, soft), b = productB(renderer, third, soft);
    REQUIRE(a.ok);
    REQUIRE(b.ok);
    CHECK(nonFiniteSamples(a.audio) == 0);
    CHECK(nonFiniteSamples(b.audio) == 0);
    CHECK(differingSamples(a.audio, b.audio) == 0);
    CHECK(*productKey(zero, soft) == *productKey(third, soft));
}

namespace {

struct RatePair {
    double a, b;
};

void ratesSharingAWordRenderTheSameBits(const std::vector<const char*>& states, const std::vector<RatePair>& pairs) {
    ReferenceRenderer renderer;
    for (const char* name : states) {
        INFO("state " << name);
        const auto* e = km::test::findEntry(name);
        REQUIRE(e != nullptr);
        REQUIRE(e->load.ok);
        const ParamValues v = e->effective;
        for (const RatePair& p : pairs) {
            INFO("rates " << std::to_string(p.a) << " and " << std::to_string(p.b));
            REQUIRE(p.a != p.b);
            REQUIRE(std::llround(p.a * 1000.0) == std::llround(p.b * 1000.0));
            const RenderRequest ra = requestFor(p.a), rb = requestFor(p.b);
            CHECK(*productKey(v, ra) == *productKey(v, rb));
            const ProductB a = productB(renderer, v, ra), b = productB(renderer, v, rb);
            const ProductB again = productB(renderer, v, ra);
            REQUIRE(a.ok);
            REQUIRE(b.ok);
            REQUIRE(again.ok);
            REQUIRE(peakOf(a.audio) > 0.05f);
            CHECK(nonFiniteSamples(a.audio) == 0);
            CHECK(nonFiniteSamples(b.audio) == 0);
            CHECK(nonFiniteSamples(again.audio) == 0);
            CHECK(differingSamples(again.audio, a.audio) == 0); // control: the renderer repeats itself
            CHECK(differingSamples(b.audio, a.audio) == 0);
        }
        // Control: another rate word is another key.
        CHECK_FALSE(*productKey(v, requestFor(48000.0)) == *productKey(v, requestFor(48000.001)));
    }
}

} // namespace

TEST_CASE("sample rates that share a key word render the same bits", "[p4-cch-001][cachekey][product]") {
    // Neither rate of the pair is the one its key word names.
    ratesSharingAWordRenderTheSameBits({"all_layers_default"}, {{47999.9996, 48000.0004}});
}

TEST_CASE("sample rates that share a key word render the same bits at every standard rate",
          "[p4-cch-001][cachekey][product][slow]") {
    ratesSharingAWordRenderTheSameBits({"all_layers_default", "effects_all_on"}, {{48000.0, 48000.0004},
                                                                                  {47999.9996, 48000.0004},
                                                                                  {44100.0, 44100.0004},
                                                                                  {96000.0, 95999.9996},
                                                                                  {192000.0, 192000.0004}});
}

TEST_CASE("a rate just outside the bounds is refused although it shares a key word", "[p4-cch-001][cachekey][product]") {
    // D-495: the D-257 bounds check the raw rate. A refused render leaves nothing to store under the shared key.
    struct Edge {
        double outside, bound;
    };
    constexpr std::array<Edge, 2> kEdges{{{44099.9996, 44100.0}, {384000.0004, 384000.0}}};
    const auto* e = km::test::findEntry("all_layers_default");
    REQUIRE(e != nullptr);
    REQUIRE(e->load.ok);
    for (const Edge& edge : kEdges) {
        INFO("rate " << std::to_string(edge.outside));
        CHECK(*productKey(e->effective, requestFor(edge.outside)) == *productKey(e->effective, requestFor(edge.bound)));
        ReferenceRenderer renderer;
        std::vector<float> out(16, 1.0f);
        CHECK_FALSE(renderer.render(e->effective, requestFor(edge.outside), out));
        CHECK(out.empty());
        CHECK(renderer.render(e->effective, requestFor(edge.bound), out));
        CHECK_FALSE(out.empty());
        CHECK(nonFiniteSamples(out) == 0);
    }
}
