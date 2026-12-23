// P4-ENG-001 acceptance tests that need interfaces main does not have (contract docs/contracts/
// P4-ENG-001.md, rows 2, 8 and 9; row 6 falls away with Amendment 1). Until they exist this file does
// not compile: that is its failing state, not a mistake. It may not be skipped, guarded by #if or by a
// requires-expression.
//
// EXPECTED INTERFACES (exact; the static_asserts below pin them):
//
//   engine/LayerGraph.h, namespace km::engine
//     enum GraphWarning { ..., kWarnLiveStagesReduced = <a free bit> };
//         Set in GraphDesc::warnings by describeGraph when an enabled disperser asks for more than
//         dsp::AllpassDisperser::kMaxLiveStages stages. describeGraph does not know the quality, so
//         the bit says "a live render runs fewer stages", like kWarnLiveQualityReduced.
//     struct BellBoundCache {
//         std::uint32_t lastEvaluated = 0; // bit b set: the last call evaluated bell b's bound
//         ...                              // four fields and the bound of each bell, plain arrays
//     };
//         Caller owned, default constructed empty, trivially copyable, no heap.
//     GraphDesc describeGraph(const ParamValues& values, const CurveSet& curves,
//                             BellBoundCache& cache) noexcept KM_REALTIME;
//         Same result as the pure overload, which stays. lastEvaluated is rewritten by every call.

#include "AllocCounter.h"
#include "PresetCorpus.h"

#include "dsp/AllpassDisperser.h"
#include "dsp/Realtime.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <type_traits>
#include <utility>

using namespace km::test;
using namespace km::engine;
using pid::BellSlot;
using pid::Fx;
using pid::fx;

static_assert(std::is_trivially_copyable_v<BellBoundCache>);
static_assert(std::is_nothrow_default_constructible_v<BellBoundCache>);
static_assert(std::is_same_v<decltype(BellBoundCache::lastEvaluated), std::uint32_t>);
static_assert(std::is_same_v<GraphDesc, decltype(describeGraph(std::declval<const ParamValues&>(), std::declval<const CurveSet&>(),
                                                              std::declval<BellBoundCache&>()))>);
static_assert(noexcept(describeGraph(std::declval<const ParamValues&>(), std::declval<const CurveSet&>(),
                                     std::declval<BellBoundCache&>())));
static_assert(std::has_single_bit(static_cast<std::uint32_t>(kWarnLiveStagesReduced)));
static_assert((static_cast<std::uint32_t>(kWarnLiveStagesReduced) & static_cast<std::uint32_t>(kWarnLiveQualityReduced)) == 0u);

namespace {

/// Field by field with the bounds compared as bits (GraphDesc has padding, so no memcmp).
bool sameDescription(const GraphDesc& a, const GraphDesc& b) {
    if (a.count != b.count || a.issues != b.issues || a.warnings != b.warnings) return false;
    for (std::size_t r = 0; r < kNumRoutes; ++r)
        for (std::size_t i = 0; i < kMaxChainBlocks; ++i) {
            const GraphBlock &x = a.blocks[r][i], &y = b.blocks[r][i];
            if (!(x == y) || std::bit_cast<std::uint32_t>(x.bound) != std::bit_cast<std::uint32_t>(y.bound)) return false;
        }
    return true;
}

/// A random value of the parameter's own range.
float draw(ParamId id, std::mt19937& rng) {
    const auto& reg = ParamRegistry::instance();
    const auto& s = reg[*reg.indexOf(id)];
    return s.min + std::uniform_real_distribution<float>(0.0f, 1.0f)(rng) * (s.max - s.min);
}

} // namespace

// ------------------------------------------------------------------------------------------- row 9

TEST_CASE("the cached description equals the pure one", "[p4-eng-001][fast][live][bell-bound]") {
    // 2000 seeded steps from a graph with bells of every type, passes and effects on. Every step
    // changes one thing: a field of one bell (Q walks through 0.5, where the poles turn from real to
    // complex) or something that is no bell field. The cache must give the pure result and evaluate no
    // bell but the changed one.
    std::mt19937 rng(4009u);
    ParamValues v;
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
        v.set(pid::bell(b, BellSlot::Enabled), 1.0f);
        v.set(pid::bell(b, BellSlot::Type), static_cast<float>(b % 7u));
        v.set(pid::bell(b, BellSlot::Route), static_cast<float>(b % 2 == 0 ? Route::Tail : Route::Bus));
        for (const auto s : {BellSlot::Freq, BellSlot::Gain, BellSlot::Q}) v.set(pid::bell(b, s), draw(pid::bell(b, s), rng));
    }
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) {
        v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Passes), 5.0f);
    }
    v.set(fx(Fx::Flanger, pid::kFxEnabled), 1.0f);

    // Types 0 to 4 have a bound; notch and band-pass are reserved and pass through.
    auto hasBound = [&](std::uint32_t b) {
        return v.getBool(pid::bell(b, BellSlot::Enabled)) && v.getInt(pid::bell(b, BellSlot::Type)) < 5;
    };
    BellBoundCache cache;
    CHECK(cache.lastEvaluated == 0u);
    const CurveSet curves;
    ParamValues q = v.quantised();
    CHECK(sameDescription(describeGraph(q, curves, cache), describeGraph(q, curves)));
    std::uint32_t expected = 0;
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) expected |= hasBound(b) ? 1u << b : 0u;
    CHECK((cache.lastEvaluated & expected) == expected); // an empty cache evaluates every bell that has one
    CHECK(sameDescription(describeGraph(q, curves, cache), describeGraph(q, curves)));
    CHECK(cache.lastEvaluated == 0u); // the same snapshot again: nothing

    const auto& reg = ParamRegistry::instance();
    std::size_t different = 0, extra = 0, missed = 0, bellSteps = 0, otherSteps = 0, qBelow = 0, qAbove = 0;
    for (int step = 0; step < 2000; ++step) {
        const ParamValues before = q;
        std::uint32_t allowed = 0, required = 0;
        if (rng() % 3u != 0u) {
            const std::uint32_t b = rng() % pid::kNumEqBells;
            const std::array<BellSlot, 4> fields{BellSlot::Type, BellSlot::Freq, BellSlot::Gain, BellSlot::Q};
            const BellSlot s = fields[rng() % fields.size()];
            if (s == BellSlot::Q && rng() % 2u == 0u) v.set(pid::bell(b, s), 0.45f + 0.01f * static_cast<float>(rng() % 11u));
            else v.set(pid::bell(b, s), draw(pid::bell(b, s), rng));
            q = v.quantised();
            // Required: the bell had a bound a step ago (so the cache holds that one) and has another
            // now. Coming back from a reserved type may find the old bound still right. The gain of a
            // cut is not part of its bound: evaluating it again is allowed, not required.
            const bool changed = !(q == before) && before.getInt(pid::bell(b, BellSlot::Type)) < 5;
            allowed = 1u << b;
            const int type = q.getInt(pid::bell(b, BellSlot::Type));
            required = changed && hasBound(b) && !(s == BellSlot::Gain && (type == 1 || type == 2)) ? 1u << b : 0u;
            qBelow += q.get(pid::bell(b, BellSlot::Q)) < 0.5f ? 1u : 0u;
            qAbove += q.get(pid::bell(b, BellSlot::Q)) > 0.5f ? 1u : 0u;
            ++bellSteps;
        } else {
            // Any parameter outside the bell section: drives, routes, layers, effects, the clipper.
            std::size_t i = rng() % reg.size();
            while (reg[i].id >= pid::bell(0, BellSlot::Enabled) && reg[i].id < pid::bell(pid::kNumEqBells, BellSlot::Enabled))
                i = rng() % reg.size();
            v.setAt(i, draw(reg[i].id, rng));
            q = v.quantised();
            ++otherSteps;
        }
        const GraphDesc cached = describeGraph(q, curves, cache);
        const std::uint32_t did = cache.lastEvaluated;
        different += sameDescription(cached, describeGraph(q, curves)) ? 0u : 1u;
        extra += (did & ~allowed) != 0u ? 1u : 0u;
        missed += (did & required) != required ? 1u : 0u;
    }
    INFO(bellSteps << " bell steps, " << otherSteps << " others");
    CHECK(different == 0);
    CHECK(extra == 0);
    CHECK(missed == 0);
    CHECK(bellSteps > 1000);
    CHECK(otherSteps > 500);
    CHECK(qBelow > 50);
    CHECK(qAbove > 50);
}

TEST_CASE("a bell switched off, moved or rerouted keeps the cached description right", "[p4-eng-001][fast][live][bell-bound]") {
    // Not shaped like the cache: enabled, route and position are not among its four fields, two caches
    // must not share state, and a bell changed while it is off must not come back with its old bound.
    ParamValues v;
    v.set(pid::bell(3, BellSlot::Enabled), 1.0f);
    v.set(pid::bell(3, BellSlot::Freq), 200.0f);
    v.set(pid::bell(3, BellSlot::Gain), 12.0f);
    v.set(pid::bell(3, BellSlot::Q), 4.0f);
    BellBoundCache a, b;
    const CurveSet curves;
    auto check = [&](BellBoundCache& c, const char* what) {
        const ParamValues q = v.quantised();
        INFO(what);
        CHECK(sameDescription(describeGraph(q, curves, c), describeGraph(q, curves)));
    };
    check(a, "first call");
    CHECK(a.lastEvaluated == (1u << 3));
    v.set(pid::bell(3, BellSlot::Route), static_cast<float>(Route::Bus));
    v.set(pid::bell(3, BellSlot::Position), 7.0f);
    check(a, "rerouted and moved");
    CHECK(a.lastEvaluated == 0u);
    v.set(pid::bell(3, BellSlot::Enabled), 0.0f);
    check(a, "off");
    CHECK(a.lastEvaluated == 0u);
    v.set(pid::bell(3, BellSlot::Gain), -9.0f);
    check(a, "changed while off");
    v.set(pid::bell(3, BellSlot::Enabled), 1.0f);
    check(a, "back on with another gain");
    check(b, "a second, empty cache");
    CHECK(b.lastEvaluated == (1u << 3));
    BellBoundCache copy = a;
    v.set(pid::bell(3, BellSlot::Freq), 90.0f);
    check(copy, "a copy moves on alone");
    v.set(pid::bell(3, BellSlot::Freq), 200.0f);
    check(a, "the original kept its state");
    CHECK(a.lastEvaluated == 0u);
}

// ------------------------------------------------------------------------------------------- row 2

TEST_CASE("the cached describeGraph allocates nothing", "[p4-eng-001][fast][live][realtime]") {
    // The second half of row 2: the voice part is "the live path allocates nothing after prepare" in
    // test_live_renderer.cpp. The cache is filled on the audio thread, so its first call counts too.
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    const CorpusEntry* e = findEntry("eq_stack_extreme");
    REQUIRE(e != nullptr);
    std::array<ParamValues, 4> rounds;
    for (std::size_t r = 0; r < rounds.size(); ++r) {
        rounds[r] = e->effective.quantised();
        for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
            rounds[r].set(pid::bell(b, BellSlot::Enabled), 1.0f);
            rounds[r].set(pid::bell(b, BellSlot::Freq), 50.0f * static_cast<float>(b + 1) + 7.0f * static_cast<float>(r));
        }
    }
    const CurveSet curves;
    BellBoundCache cache;
    GraphDesc last;
    std::array<std::uint32_t, 4> evaluated{};
    long allocations = 0;
    {
        const long before = audioThreadAllocations();
        const AudioThreadScope audio;
        auto run = [&]() noexcept KM_REALTIME {
            for (std::size_t r = 0; r < rounds.size(); ++r) {
                last = describeGraph(rounds[r], curves, cache);
                evaluated[r] = cache.lastEvaluated;
            }
        };
        run();
        allocations = audioThreadAllocations() - before;
    }
    CHECK(allocations == 0);
    CHECK(sameDescription(last, describeGraph(rounds.back(), curves)));
    for (const std::uint32_t m : evaluated) CHECK(m != 0u); // every round moved every bell
}

// ------------------------------------------------------------------------------------------- row 8

TEST_CASE("more than 32 disperser stages carry the live warning", "[p4-eng-001][fast][live][disperser]") {
    for (const int stages : {1, 16, 31, 32, 33, 64, 128}) {
        ParamValues v;
        v.set(fx(Fx::Disperser, 4), static_cast<float>(stages));
        INFO(stages << " stages");
        CHECK((describeGraph(v.quantised(), CurveSet{}).warnings & kWarnLiveStagesReduced) == 0u); // off: no warning
        v.set(fx(Fx::Disperser, pid::kFxEnabled), 1.0f);
        const ParamValues q = v.quantised();
        const GraphDesc d = describeGraph(q, CurveSet{});
        BellBoundCache cache;
        CHECK(((d.warnings & kWarnLiveStagesReduced) != 0u) == (stages > km::dsp::AllpassDisperser::kMaxLiveStages));
        CHECK(describeGraph(q, CurveSet{}, cache).warnings == d.warnings);
        CHECK(d.issues == static_cast<std::uint32_t>(kIssueNone)); // a warning, not an issue: the block runs
        CHECK(d.activeCount(Route::Punch) == 1);                   // the disperser's default route
    }
}
