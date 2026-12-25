// The memo of the render key (docs/contracts/note-on-cost.md, rows 1 to 3 and 9). A stale key plays the
// wrong cached kick, so the oracle is always a key made from nothing, and memos with a planted fault run
// through the same script to show that it finds them.
#include "AllocCounter.h"
#include "PresetCorpus.h"
#include "engine/RenderKeyMemo.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

// The level lanes come in as parameters (D-563). Something new in the context of a key has to be varied in script() below,
// and needs a planted memo that forgets it.
struct KnownContext {
    int note, velocity;
    double sampleRate;
    RenderQuality quality;
    double bpm;
    std::uint64_t curvesHash;
};
static_assert(sizeof(RenderContext) == sizeof(KnownContext), "a new field of RenderContext: extend script()");

std::size_t indexOf(const char* key) {
    const auto i = ParamRegistry::instance().indexOf(std::string_view(key));
    REQUIRE(i.has_value());
    return *i;
}

using Make = std::function<void(const ParamValues&, const RenderContext&, RenderKey&)>;

/// Plays every kind of change through `make`. Returns the first step whose key is not the fresh one,
/// empty when all are right.
std::string script(const Make& make) {
    const auto& reg = ParamRegistry::instance();
    auto fresh = std::make_unique<RenderKey>();
    auto got = std::make_unique<RenderKey>();
    std::string wrong;
    auto check = [&](const std::string& step, const ParamValues& v, const RenderContext& c) {
        if (!wrong.empty()) return;
        makeRenderKey(v, c, *fresh);
        make(v, c, *got);
        if (!(*got == *fresh)) wrong = step;
    };

    ParamValues v;
    RenderContext c;
    c.quality = RenderQuality::Reference;
    check("first note", v, c);

    // Each parameter alone, there and back.
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        const float old = v.at(i);
        const float step = s.type == ParamType::Float ? s.step : 1.0f;
        v.setAt(i, old + step <= s.max ? old + step : old - step);
        check(s.key + " moved", v, c);
        v.setAt(i, old);
        check(s.key + " back", v, c);
    }

    // Velocity counts only through its bucket, and only with a timbre depth.
    for (const float depth : {0.0f, 1.0f}) {
        v.setAt(indexOf("vel.timbreDepth"), depth);
        for (int velocity = 1; velocity <= 127; ++velocity) {
            c.velocity = velocity;
            check("velocity " + std::to_string(velocity), v, c);
        }
    }
    // The tempo counts only with a synced layer.
    for (const char* mode : {"tail.lengthMode", "punch.lengthMode"}) {
        for (const float beats : {0.0f, 1.0f, 0.0f}) {
            v.setAt(indexOf(mode), beats);
            for (const double bpm : {150.0, 150.001, 174.0, 150.0}) {
                c.bpm = bpm;
                check(std::string(mode) + " at " + std::to_string(bpm), v, c);
            }
        }
    }
    v.setAt(indexOf("tail.lengthMode"), 0.0f);
    // A lane that acts, then each of its fields and breakpoints alone, there and back.
    v.setAt(indexOf("lane2.target"), static_cast<float>(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
    check("lane target", v, c);
    v.setAt(indexOf("lane2.enabled"), 1.0f);
    check("lane on", v, c);
    int fields = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const ParamSpec& s = reg[i];
        if (s.key.rfind("lane2.", 0) != 0 || s.key == "lane2.enabled") continue;
        const float old = v.at(i), step = s.type == ParamType::Float ? s.step : 1.0f;
        v.setAt(i, old + step <= s.max ? old + step : old - step);
        check(s.key + " of a running lane moved", v, c);
        v.setAt(i, old);
        check(s.key + " of a running lane back", v, c);
        ++fields;
    }
    REQUIRE(fields >= 6 + 3 * 3);
    // A lane in beats is all that makes this kick depend on the tempo.
    for (const float beats : {1.0f, 0.0f}) {
        v.setAt(indexOf("lane2.syncMode"), beats);
        for (const double bpm : {150.0, 174.0, 150.0}) {
            c.bpm = bpm;
            check("lane at " + std::to_string(bpm), v, c);
        }
    }
    v.setAt(indexOf("tail.lengthMode"), 1.0f);
    for (const std::uint64_t hash : {1ull, 2ull, 0ull, 0xFFFFFFFFFFFFFFFFull}) {
        c.curvesHash = hash;
        check("curves", v, c);
    }
    for (int note = 0; note < 128; ++note) {
        c.note = note;
        check("note " + std::to_string(note), v, c);
    }
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0, 48000.0}) {
        c.sampleRate = rate;
        check("rate", v, c);
    }
    for (const auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        c.quality = q;
        check("quality", v, c);
    }

    // Preset after preset, then each one restored from the end to the start.
    const auto& corpus = km::test::corpus();
    REQUIRE(corpus.size() > 10);
    for (const auto& e : corpus) check("load " + e.name, e.effective, c);
    for (auto e = corpus.rbegin(); e != corpus.rend(); ++e) check("restore " + e->name, e->effective, c);

    // Several things at once.
    std::mt19937_64 rng(0x574u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (int k = 0; k < 500; ++k) {
        for (int n = static_cast<int>(rng() % 4); n > 0; --n) {
            const std::size_t i = rng() % reg.size();
            v.setAt(i, reg[i].min + unit(rng) * (reg[i].max - reg[i].min));
        }
        c.note = static_cast<int>(rng() % 128);
        c.velocity = 1 + static_cast<int>(rng() % 127);
        if (rng() % 3 == 0) c.bpm = 60.0 + 140.0 * static_cast<double>(unit(rng));
        check("random " + std::to_string(k), v, c);
    }
    return wrong;
}

/// A memo as someone might write it, with one thing forgotten.
struct Faulty {
    std::function<bool(const ParamValues&, const ParamValues&)> same; ///< "the parameters did not change"
    std::function<void(RenderContext&, const RenderContext&)> forget; ///< leaves an old field in the context
    bool have = false;
    ParamValues last{};
    RenderContext context{};

    void operator()(const ParamValues& v, const RenderContext& c, RenderKey& out) {
        if (!have || !same(last, v)) last = v;
        RenderContext now = c;
        if (have) forget(now, context);
        context = now;
        have = true;
        makeRenderKey(last, now, out);
    }
};

bool equal(const ParamValues& a, const ParamValues& b) { return a == b; }
void nothing(RenderContext&, const RenderContext&) {}
bool equalWhere(const ParamValues& a, const ParamValues& b, const std::function<bool(std::size_t)>& looked) {
    for (std::size_t i = 0; i < ParamRegistry::instance().size(); ++i)
        if (looked(i) && a.at(i) != b.at(i)) return false;
    return true;
}

} // namespace

TEST_CASE("the memo makes the key a fresh walk makes, after every kind of change", "[note-on-cost][cachekey]") {
    const auto memo = std::make_unique<RenderKeyMemo>();
    REQUIRE(script([&](const ParamValues& v, const RenderContext& c, RenderKey& k) { memo->make(v, c, k); }) == "");
}

TEST_CASE("a memo that misses a change is caught", "[note-on-cost][cachekey][control]") {
    const auto& reg = ParamRegistry::instance();
    struct Case {
        const char* name;
        Faulty memo;
    };
    std::vector<Case> cases;
    cases.push_back({"never looks again", {[](auto&, auto&) { return true; }, nothing}});
    cases.push_back({"first half only", {[&](auto& a, auto& b) {
                         return equalWhere(a, b, [&](std::size_t i) { return i < reg.size() / 2; });
                     }, nothing}});
    cases.push_back({"automatable only", {[&](auto& a, auto& b) {
                         return equalWhere(a, b, [&](std::size_t i) { return reg[i].automatable; });
                     }, nothing}});
    cases.push_back({"lanes", {[&](auto& a, auto& b) {
                         return equalWhere(a, b, [&](std::size_t i) { return reg[i].key.rfind("lane", 0) != 0; });
                     }, nothing}});
    cases.push_back({"lane breakpoints", {[&](auto& a, auto& b) {
                         return equalWhere(a, b, [&](std::size_t i) { return reg[i].key.rfind("lane2.p", 0) != 0; });
                     }, nothing}});
    cases.push_back({"velocity", {equal, [](auto& c, auto& old) { c.velocity = old.velocity; }}});
    cases.push_back({"tempo", {equal, [](auto& c, auto& old) { c.bpm = old.bpm; }}});
    cases.push_back({"curves", {equal, [](auto& c, auto& old) { c.curvesHash = old.curvesHash; }}});
    cases.push_back({"note", {equal, [](auto& c, auto& old) { c.note = old.note; }}});
    for (auto& c : cases) {
        INFO("planted: " << c.name);
        CHECK(script(std::ref(c.memo)) != "");
    }
    // The same harness with nothing forgotten: it does not cry wolf.
    Faulty right{equal, nothing};
    CHECK(script(std::ref(right)) == "");
}

TEST_CASE("the parameters are walked once per state", "[note-on-cost][cachekey]") {
    const auto memo = std::make_unique<RenderKeyMemo>();
    const auto key = std::make_unique<RenderKey>();
    ParamValues v;
    RenderContext c;
    const ParamSpec& first = ParamRegistry::instance()[0];
    std::uint64_t oneState = 0, twoStates = 0;
    {
        const km::test::AudioThreadScope audio; // allocates nothing (row 9)
        for (int k = 0; k < 64; ++k) {
            c.note = 24 + k % 12;
            c.velocity = 127 - k;
            c.bpm = 150.0 + k;
            memo->make(v, c, *key);
        }
        oneState = memo->walks();
        v.setAt(0, v.at(0) == first.max ? first.min : first.max);
        memo->make(v, c, *key);
        memo->make(v, c, *key);
        twoStates = memo->walks();
    }
    CHECK(oneState == 1);
    CHECK(twoStates == 2);
}
