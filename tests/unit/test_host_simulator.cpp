// P4-PRF-001 rows 2 and 4 to 7: the host simulator of bench/ (docs/contracts/P4-PRF-001.md). No case
// judges how long a block takes: shared machines cannot hold such a limit.

#include "CaseParts.h"
#include "HostSimulator.h"

#include "engine/BundledPresets.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <thread>
#include <vector>

using km::bench::HostMode;
using km::bench::HostSimulator;
using km::bench::NoteTimeline;
using km::test::Part;
using km::test::thisPart;

// Row 2. Serial under ctest: it compares the thread clock with wall time.
TEST_CASE("the host simulator's timer counts running time, not waiting", "[p4-prf-001][timing]") {
    using clock = std::chrono::steady_clock;
    (void)km::bench::timedUs([] {}); // calibrates on Windows

    const double asleep = km::bench::timedUs([] { std::this_thread::sleep_for(std::chrono::milliseconds(60)); });
    CHECK(asleep >= 0.0);
    CHECK(asleep < 10e3);

    const auto w0 = clock::now();
    const double busy = km::bench::timedUs([&] {
        volatile double sink = 0.0;
        while (clock::now() - w0 < std::chrono::milliseconds(40)) sink = sink + 1.0;
    });
    const double wall = std::chrono::duration<double, std::micro>(clock::now() - w0).count();
    CHECK(busy > 0.25 * wall);
    CHECK(busy < 1.1 * wall + 2e3);
}

TEST_CASE("the percentile is the nearest rank", "[p4-prf-001]") {
    using km::bench::percentile;
    std::vector<double> v;
    for (int i = 200; i >= 1; --i) v.push_back(i);
    CHECK(percentile(v, 99.0) == 198.0);
    CHECK(percentile(v, 50.0) == 100.0);
    CHECK(percentile(v, 100.0) == 200.0);
    CHECK(percentile({7.0}, 99.0) == 7.0);
    CHECK(percentile({}, 99.0) == 0.0);
}

TEST_CASE("the note timeline is the one the contract describes", "[p4-prf-001]") {
    // Written from the contract: 160 BPM at 48 kHz is 18000 samples a beat.
    const auto expected = [](std::int64_t k) {
        const std::int64_t i = k % 19;
        return k / 19 * 16 * 18000 + (i < 15 ? i * 18000 : 15 * 18000 + (i - 15) * 4500);
    };
    const std::int64_t first = NoteTimeline::sampleOf(0);
    CHECK(first >= 0);
    CHECK(first < 64);
    std::set<std::int64_t> offsets128, offsets64;
    for (std::int64_t k = 0; k < 19 * 6; ++k) {
        INFO("note " << k);
        const std::int64_t at = NoteTimeline::sampleOf(k);
        CHECK(at == expected(k) + first);
        offsets128.insert(at % 128);
        offsets64.insert(at % 64);
        const auto a = NoteTimeline::kick(k), b = NoteTimeline::kick(k + 1);
        CHECK((a.note != b.note && a.velocity != b.velocity));
    }
    CHECK(offsets128.size() > 4);
    CHECK(offsets64.size() > 1);
}

namespace {
struct Totals {
    std::int64_t notes = 0, sounding = 0;
    bool finite = true;
};
Totals play(HostSimulator& sim, std::int64_t blocks) {
    Totals t;
    for (std::int64_t i = 0; i < blocks; ++i) {
        const auto b = sim.step();
        t.notes += b.noteOn ? 1 : 0;
        t.sounding += b.sounding ? 1 : 0;
        t.finite = t.finite && std::isfinite(b.us) && b.us >= 0.0;
    }
    return t;
}
} // namespace

namespace {

void checkModes(const Part& part) {
    REQUIRE_FALSE(km::engine::bundledPresets().empty());
    std::size_t index = 0;
    for (const auto& preset : km::engine::bundledPresets()) {
        if (!part.has(index++)) continue;
        for (const std::size_t block : {std::size_t{128}, std::size_t{64}}) {
            const auto phrase = static_cast<std::int64_t>(HostSimulator::blocksFor(1, block));
            CHECK(phrase * static_cast<std::int64_t>(block) == 16 * 18000);
            for (const HostMode mode : {HostMode::Live, HostMode::Cached, HostMode::Idle}) {
                INFO(preset.id << ", block " << block << ", mode " << km::bench::modeName(mode));
                HostSimulator sim(preset.id, mode, block);
                REQUIRE(sim.problem() == "");
                const Totals t = play(sim, phrase);
                CHECK(sim.problem() == "");
                CHECK(t.finite);
                CHECK(t.notes == (mode == HostMode::Idle ? 0 : 19));
                CHECK(sim.hits() == (mode == HostMode::Cached ? 19u : 0u));
                CHECK(sim.misses() == (mode == HostMode::Live ? 19u : 0u));
                CHECK(sim.jobs() == (mode == HostMode::Live ? 19u : 0u));
                if (mode == HostMode::Idle) {
                    CHECK(t.sounding == 0);
                    CHECK(sim.peak() == 0.0f);
                } else {
                    CHECK(t.sounding > phrase / 4);
                    CHECK(sim.peak() > 0.1f);
                }
            }
        }
    }
}

} // namespace

TEST_CASE("each mode measures what its name says, for every bundled preset, part 1 of 3", "[p4-prf-001]") { checkModes(thisPart()); }
TEST_CASE("each mode measures what its name says, for every bundled preset, part 2 of 3", "[p4-prf-001]") { checkModes(thisPart()); }
TEST_CASE("each mode measures what its name says, for every bundled preset, part 3 of 3", "[p4-prf-001]") { checkModes(thisPart()); }

TEST_CASE("split cases: the parts in km_host_sim_tests cover every preset once", "[parts]") {
    const std::string group = "each mode measures what its name says, for every bundled preset";
    const auto cases = km::test::registeredCases();
    const std::vector<std::string> none;
    CHECK(km::test::partProblems(cases, group, km::engine::bundledPresets().size()) == none);
    CHECK(km::test::unguardedGroups(cases, {group}) == none);
}

TEST_CASE("a run that does not measure its mode says so", "[p4-prf-001]") {
    const auto id = km::engine::bundledPresets().front().id;
    HostSimulator cold(id, HostMode::Cached, 128, HostSimulator::Warmup::WithoutRenders);
    play(cold, 200);
    CHECK_FALSE(cold.problem().empty());

    HostSimulator unknown("no_such_preset", HostMode::Live, 128);
    CHECK_FALSE(unknown.problem().empty());
}
