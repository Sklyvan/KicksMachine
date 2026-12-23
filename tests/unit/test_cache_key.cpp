// P4-CCH-001 acceptance tests (docs/contracts/P4-CCH-001.md): the render cache
// key. Row 1 equal states, row 2 every keyed parameter, row 3 display steps,
// row 4 velocity, row 5 tempo, row 6 context, row 7 forced collision, row 8 the
// exact list of keyed parameters that are not audible ([slow]), row 10 real
// time. Row 9 (a consumer of km::engine alone compiles) is the ctest
// compile_fail.dsp_version.engine_only of tests/CMakeLists.txt and is not
// repeated here. Synthetic parameter states only, every random draw seeded.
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

float peakOf(const std::vector<float>& a) {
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
        {1, 5, 9, 10}, {0, 2, 3, 4}, {6, 7, 8, 1}, {10, 9, 5, 0}, {1, 1, 1, 1}};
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
        put(v, k + ".enabled", 1.0f);
        put(v, k + ".target", static_cast<float>(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
        put(v, k + ".syncMode", (n % 2) ? 1.0f : 0.0f);
        put(v, k + ".points", 4.0f);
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
/// first groups are docs/BLOCKERS.md "NOTE P6"; the stereo stages, the lanes and the normaliser are
/// the rest of contract row 8 (KickVoice.h: "Lanes are not processed here yet"). out.normalise and
/// out.targetLufs are inert in the voice only: ReferenceRenderer applies them, checked in the case.
std::set<std::string> expectedInert() {
    std::set<std::string> s;
    auto add = [&](const std::string& prefix, std::initializer_list<const char*> names) {
        for (const char* n : names)
            s.insert(prefix + n);
    };
    // Shaper bias and shape (Character) of the four groups.
    for (const char* g : kShaperKeys)
        add(g, {".bias", ".shape"});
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
    // Contract row 8, not in NOTE P6. Not in the voice: stereo stages, the lanes, the loudness normaliser
    // (ReferenceRenderer only).
    add("widener", {".enabled", ".width", ".lowBypass"});
    add("monoBelow", {".enabled", ".freq"});
    add("out", {".normalise", ".targetLufs"});
    for (std::uint32_t n = 0; n < pid::kNumLanes; ++n) {
        const std::string k = "lane" + std::to_string(n + 1);
        add(k, {".enabled", ".target", ".depth", ".syncMode", ".lengthMs", ".lengthBeats", ".points"});
        for (std::uint32_t p = 0; p < pid::kMaxLanePoints; ++p)
            add(k + ".p" + std::to_string(p + 1), {".time", ".value", ".tension"});
    }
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
    auto velocityWord = [&](const ParamValues& v) -> std::int64_t {
        return v.get(pid::kVelTimbreDepth) > 0.0f ? velocityBucket(ctx.velocity, v.getInt(pid::kVelBuckets)) : -1;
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

TEST_CASE("the key follows the display step, exactly as the render does", "[p4-cch-001][cachekey][params]") {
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
    std::size_t floats = 0, equalPairs = 0, unequalPairs = 0;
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
        voice.start(va);
        voice.voice->processTimbre(outA.data(), kSamples);
        voice.start(vb);
        voice.voice->processTimbre(outB.data(), kSamples);
        CHECK(sameBits(outA, outB));
        vb.setAt(i, z);
        makeRenderKey(vb, ctx, *kb);
        CHECK_FALSE(*ka == *kb);
        CHECK(ka->hash != kb->hash);
    }
    CHECK(floats > 300);
    CHECK(equalPairs > floats); // both directions of "if and only if" were exercised
    CHECK(unequalPairs > floats);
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
    ParamValues flat; // timbre depth 0 (the gain depth stays at its default, 1)
    REQUIRE(flat.get(pid::kVelTimbreDepth) == 0.0f);
    REQUIRE(flat.get(pid::kVelGainDepth) > 0.0f);
    const KeyPtr flatRef = keyOf(flat, context(kNote, 127));
    const auto flatAudio = voice.render(flat, kSamples, kNote, 127);
    REQUIRE(peakOf(flatAudio) > 0.1f);
    CHECK(flatRef->data[kWordVelocity] == -1);
    for (int vel = 1; vel <= 127; ++vel) {
        INFO("velocity " << vel);
        CHECK(*keyOf(flat, context(kNote, vel)) == *flatRef);
        CHECK(sameBits(voice.render(flat, kSamples, kNote, vel), flatAudio));
    }

    ParamValues shaped;
    shaped.set(pid::kVelTimbreDepth, 0.5f);
    shaped.set(pid::kVelBuckets, 4.0f);
    std::vector<KeyPtr> keys;
    std::vector<std::vector<float>> audio;
    for (int vel = 1; vel <= 127; ++vel) {
        keys.push_back(keyOf(shaped, context(kNote, vel)));
        audio.push_back(voice.render(shaped, kSamples, kNote, vel));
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
    auto render = [&](const ParamValues& v, double bpm) { return voice.render(v, kSamples, kNote, kVelocity, bpm); };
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
        bool audible; ///< the voice renders it (lanes are not rendered yet)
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

    // Notch and band-pass are reserved bell types: the bell passes through, the
    // key still moves.
    {
        VoiceRenderer voice;
        const RenderContext ctx = context();
        for (std::uint32_t i = 0; i < pid::kNumEqBells; ++i) {
            const std::string k = eqKey(i);
            INFO(k);
            ParamValues off = bases[0];
            put(off, k + ".enabled", 0.0f);
            const auto without = voice.render(off, kSamples);
            for (const float type : {5.0f, 6.0f}) {
                ParamValues v = bases[0];
                put(v, k + ".type", type);
                CHECK(sameBits(voice.render(v, kSamples), without));
                CHECK_FALSE(*keyOf(v, ctx) == *keyOf(bases[0], ctx));
            }
            CHECK_FALSE(sameBits(without, refs[0]));
        }
    }

    // Playback-only and macro parameters: neither the key nor the cacheable
    // product (B) moves.
    std::vector<std::string> outside{"master.gain", "vel.gainDepth", "voice.declickMs"};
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
