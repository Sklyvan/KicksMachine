// A layer chain at rest is skipped (docs/contracts/note-on-cost.md, rows 5 to 9). The oracle is the same
// graph with the skip switched off, which runs every sample; every comparison is of bits.
#include "AllocCounter.h"
#include "engine/LayerGraph.h"
#include "engine/LevelLanes.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr std::size_t kPunch = static_cast<std::size_t>(Route::Punch), kTail = static_cast<std::size_t>(Route::Tail);
using Blocks = std::vector<std::size_t>;
using Signal = std::vector<float>;

/// Punch and tail on, the chain under test on the punch; a plain shaper keeps the tail busy.
std::string patch(const std::string& chain) {
    return R"({"format":"kicksmachine.preset","schema_version":2,"params":{"tok.enabled":false,"tick.enabled":false,)"
           R"("rumble.enabled":false,"noise.enabled":false,"punch.enabled":true,"tail.enabled":true,)"
           R"("shpD.enabled":true,"shpD.route":"tail","shpD.position":0,"shpD.type":"tanh","shpD.drive":9)" +
           (chain.empty() ? "" : "," + chain) + "}}";
}
std::string shaper(const std::string& g, int position, const std::string& type, const std::string& more = "", int driveDb = 13) {
    return "\"" + g + ".enabled\":true,\"" + g + ".route\":\"punch\",\"" + g + ".position\":" + std::to_string(position) +
           ",\"" + g + ".type\":\"" + type + "\",\"" + g + ".drive\":" + std::to_string(driveDb) + (more.empty() ? "" : ",\"" + g + "." + more);
}
std::string bell(const std::string& e, int position, const std::string& type, int hz, double q, int db = 6) {
    return "\"" + e + ".enabled\":true,\"" + e + ".route\":\"punch\",\"" + e + ".position\":" + std::to_string(position) +
           ",\"" + e + ".type\":\"" + type + "\",\"" + e + ".freq\":" + std::to_string(hz) + ",\"" + e +
           ".gain\":" + std::to_string(db) + ",\"" + e + ".q\":" + std::to_string(q);
}

/// A lane of three points on the output gain of group g (D-563): a dip, and a rise to the full depth only at
/// the end, so it moves while the chain sleeps and when it wakes.
std::string lane(int i, std::uint32_t g, double depth, int ms) {
    const std::string k = "\"lane" + std::to_string(i);
    const auto target = static_cast<int>(pid::shaper(g, pid::ShaperSlot::OutGain));
    return k + ".enabled\":true," + k + ".target\":" + std::to_string(target) + "," + k + ".depth\":" + std::to_string(depth) +
           "," + k + ".lengthMs\":" + std::to_string(ms) + "," + k + ".p1.value\":0.4," + k + ".p2.time\":0.1," + k +
           ".p2.value\":0," + k + ".p3.time\":1," + k + ".p3.value\":1," + k + ".p2.tension\":0.4";
}

struct Chain {
    const char* name;
    std::string params;
};
const std::vector<Chain>& chains() {
    static const std::vector<Chain> all{
        {"bell, hard", bell("eq01", 0, "bell", 500, 0.8) + "," + shaper("shpA", 1, "hard")},
        {"low cut behind overdrive", shaper("shpA", 0, "overdrive") + "," + bell("eq01", 1, "lowCut", 60, 0.707)},
        {"resonant low bell", bell("eq01", 0, "bell", 40, 8.0)},
        {"bell between two shapers", shaper("shpA", 0, "tanh", "", 0) + "," + bell("eq01", 1, "bell", 900, 2.0, 3) + "," +
                                         shaper("shpB", 2, "hard", "", 0)},
        {"three passes", shaper("shpA", 0, "tanh", "passes\":3")},
        {"half dry", shaper("shpA", 0, "cubic", "mix\":0.5")},
        {"cubic, all wet", shaper("shpA", 0, "cubic")},
        {"diode", shaper("shpA", 0, "diode")},
        {"moved output gain", shaper("shpA", 0, "tanh") + "," + lane(1, 0, -0.6, 1200)},
        {"two moved gains, half dry", shaper("shpA", 0, "hard", "mix\":0.5", 0) + "," + bell("eq01", 1, "bell", 300, 4.0, 3) + "," +
                                          shaper("shpB", 2, "tanh", "", 0) + "," + lane(1, 0, -0.5, 900) + "," + lane(2, 1, 0.3, 1100) +
                                          "," + lane(3, 1, -0.4, 300)},
        {"moved gain without a shaper", shaper("shpA", 0, "tanh", "mix\":0") + "," + bell("eq01", 1, "bell", 500, 0.8) + "," +
                                            lane(1, 0, -0.5, 1000)},
        {"two runs behind a gain", shaper("shpA", 0, "tanh") + "," + shaper("shpB", 1, "hard", "mix\":0") + "," + shaper("shpC", 2, "hard", "", 0)},
        {"ring modulator", shaper("shpA", 0, "tanh") + R"(,"ring.enabled":true,"ring.route":"punch","ring.position":1,"ring.mix":1)"},
        {"flanger", shaper("shpA", 0, "hard") + R"(,"flanger.enabled":true,"flanger.route":"punch","flanger.position":1)"},
    };
    return all;
}

Signal burst(double sr, std::size_t total, std::size_t length, std::size_t at = 0, float amp = 0.8f) {
    Signal x(total, 0.0f);
    for (std::size_t i = 0; i < length && at + i < total; ++i)
        x[at + i] = amp * static_cast<float>(std::cos(2.0 * std::numbers::pi * 110.0 * static_cast<double>(i) / sr));
    return x;
}
Signal sum(Signal a, const Signal& b) {
    for (std::size_t i = 0; i < a.size(); ++i) a[i] += b[i];
    return a;
}

struct Rig {
    std::unique_ptr<LayerGraph> graph = std::make_unique<LayerGraph>();
    std::unique_ptr<LevelLanes> lanes = std::make_unique<LevelLanes>();
    Preset preset;
    GraphDesc desc;

    Rig(const std::string& chain, double sr, RenderQuality q, bool skip) {
        const auto loaded = loadGraphJson(patch(chain), preset, desc);
        INFO(loaded.error);
        REQUIRE(loaded.ok);
        for (const auto& w : loaded.warnings) FAIL("warning: " << w); // a misspelt key tests another chain
        graph->setRestSkip(skip);
        graph->prepare(sr, 512, q);
        lanes->prepare(sr);
        configure();
    }
    void configure() { // a note-on: the lanes start again
        const ParamValues values = preset.values.quantised();
        lanes->start(values, 150.0);
        graph->configure(values, preset.curves, desc, 41, lanes.get());
    }

    Signal play(const Signal& punch, const Signal& tail, const Blocks& blocks) {
        Signal out(punch.size(), 0.0f);
        const km::test::AudioThreadScope audio; // allocates nothing (row 9)
        for (std::size_t pos = 0, k = 0; pos < out.size(); ++k) {
            const std::size_t n = std::min(blocks[k % blocks.size()], out.size() - pos);
            std::array<const float*, kNumSources> src{};
            src[kPunch] = punch.data() + pos;
            src[kTail] = tail.data() + pos;
            graph->process(src, out.data() + pos, n);
            pos += n;
        }
        return out;
    }
};

/// First sample whose bits differ, or -1.
std::ptrdiff_t firstDifference(const Signal& a, const Signal& b) {
    REQUIRE(a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::bit_cast<std::uint32_t>(a[i]) != std::bit_cast<std::uint32_t>(b[i])) return static_cast<std::ptrdiff_t>(i);
    return -1;
}

const std::vector<Blocks>& patterns() {
    static const std::vector<Blocks> all{{1}, {7}, {32}, {64}, {128}, {512}, {31, 1, 100, 33, 5}};
    return all;
}

} // namespace

TEST_CASE("every block of the chains under test runs", "[note-on-cost][graph][control]") {
    // The layout rule may switch a second shaper off, and the chain would then not test what its name says.
    for (const auto& chain : chains()) {
        INFO(chain.name);
        const Rig rig(chain.params, 48000.0, RenderQuality::Live, true);
        std::size_t wanted = 0;
        for (std::size_t at = 0; (at = chain.params.find(".route\":\"punch\"", at)) != std::string::npos; ++at) ++wanted;
        CHECK(rig.desc.activeCount(Route::Punch) == wanted);
    }
}

namespace {

/// Every chain with every source and in three qualities at one rate: the skip on against the skip off.
void sleepingChangesNoBit(double sr) {
    const std::size_t total = 60000;
    const std::vector<std::pair<const char*, Signal>> sources{
        {"one burst", burst(sr, total, 3000)},
        {"rises again after a long silence", sum(burst(sr, total, 3000), burst(sr, total, 2000, 43007))},
        {"rises again at once", sum(burst(sr, total, 3000), burst(sr, total, 2000, 3001))},
        {"tiny restart", sum(burst(sr, total, 3000), burst(sr, total, 9000, 40013, 1e-12f))},
        {"single samples", sum(burst(sr, total, 1, 5), burst(sr, total, 1, 50021))},
        {"silent at first", burst(sr, total, 3000, 20011)},
        {"never sounds", Signal(total, -0.0f)},
    };
    for (const auto q : {RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        for (std::size_t c = 0; c < chains().size(); ++c) {
            Rig with(chains()[c].params, sr, q, true), without(chains()[c].params, sr, q, false);
            for (std::size_t s = 0; s < sources.size(); ++s) {
                // Every chain and source, the block pattern in turn.
                const Blocks& blocks = patterns()[(c + s) % patterns().size()];
                // The tail is silent too in every other case, so nothing masks a tiny difference.
                const Signal tail = (c + s) % 2 == 0 ? Signal(total, 0.0f) : burst(sr, total, total, 0, 0.5f);
                with.configure();
                without.configure();
                const auto a = with.play(sources[s].second, tail, blocks);
                const auto b = without.play(sources[s].second, tail, blocks);
                INFO(chains()[c].name << ", " << sources[s].first << ", " << sr << " Hz, quality " << static_cast<int>(q)
                                      << ", first block " << blocks[0]);
                CHECK(firstDifference(a, b) == -1);
            }
        }
    }
}

} // namespace

// One case per rate: together they take minutes in a Debug build.
TEST_CASE("a sleeping chain changes no bit at 44.1 kHz", "[note-on-cost][graph]") { sleepingChangesNoBit(44100.0); }
TEST_CASE("a sleeping chain changes no bit at 48 kHz", "[note-on-cost][graph]") { sleepingChangesNoBit(48000.0); }
TEST_CASE("a sleeping chain changes no bit at 192 kHz", "[note-on-cost][graph]") { sleepingChangesNoBit(192000.0); }

TEST_CASE("a chain wakes at every offset of the grid", "[note-on-cost][graph]") {
    const double sr = 48000.0;
    const std::size_t total = 44000;
    const Signal silent(total, 0.0f);
    for (const std::size_t c : {std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{9}}) {
        Rig with(chains()[c].params, sr, RenderQuality::Live, true), without(chains()[c].params, sr, RenderQuality::Live, false);
        for (std::size_t k = 0; k < 40; ++k) {
            const std::size_t gap = k < 8 ? 1 + 37 * k : 40000 + k; // every offset in 32, and short gaps
            const Signal punch = sum(burst(sr, total, 700), burst(sr, total, 900, 700 + gap));
            with.configure();
            without.configure();
            const Blocks& blocks = patterns()[k % patterns().size()];
            const auto a = with.play(punch, silent, blocks);
            INFO(chains()[c].name << ", silent for " << gap << " samples, first block " << blocks[0]);
            REQUIRE(firstDifference(a, without.play(punch, silent, blocks)) == -1);
            // Control: a chain that slept through the second burst would be seen.
            without.configure();
            REQUIRE(firstDifference(a, without.play(burst(sr, total, 700), silent, blocks)) >= 0);
        }
    }
}

TEST_CASE("a chain does not sleep while a state is only nearly zero", "[note-on-cost][graph]") {
    // While a tail is below what the next filter flushes, its states show only against a restart that is
    // just as faint. The restarts step through the time in which the states of these chains run out.
    const double sr = 48000.0;
    const std::size_t total = 9000;
    const Signal silent(total, 0.0f);
    const std::vector<Chain> faint{
        {"shaper alone", shaper("shpA", 0, "tanh")},
        {"half dry", shaper("shpA", 0, "tanh", "mix\":0.5")},
        {"bell inside a segment", shaper("shpA", 0, "tanh", "", 0) + "," + bell("eq01", 1, "bell", 300, 4.0, 3) + "," + shaper("shpB", 2, "tanh", "", 0)},
    };
    for (const auto& chain : faint) {
        Rig with(chain.params, sr, RenderQuality::Live, true), without(chain.params, sr, RenderQuality::Live, false);
        for (const float amp : {1e-13f, 3e-15f, 1e-17f}) {
            for (std::size_t gap = 16; gap < 6000; gap += 32) {
                const Signal punch = sum(burst(sr, total, 700), burst(sr, total, 400, 700 + gap, amp));
                with.configure();
                without.configure();
                INFO(chain.name << ", restart at " << amp << " after " << gap << " samples");
                REQUIRE(firstDifference(with.play(punch, silent, {128}), without.play(punch, silent, {128})) == -1);
            }
        }
    }
}

TEST_CASE("a chain whose layer has ended is skipped, and only then", "[note-on-cost][graph]") {
    const double sr = 48000.0;
    const std::size_t total = 48000, sounding = 4800;
    const Signal tail = burst(sr, total, total, 0, 0.5f);
    Rig rig(chains()[0].params, sr, RenderQuality::Live, true);
    rig.play(burst(sr, sounding, sounding), Signal(tail.begin(), tail.begin() + sounding), {128});
    CHECK(rig.graph->restSkippedSamples() == 0);
    rig.play(Signal(total - sounding, 0.0f), Signal(tail.begin() + sounding, tail.end()), {128});
    CHECK(rig.graph->restSkippedSamples() >= total / 2);
    CHECK(rig.graph->restSkippedSamples() <= total - sounding); // the tail never rests

    // A lane that still runs does not keep the chain awake.
    REQUIRE(std::string(chains()[8].name) == "moved output gain");
    Rig moved(chains()[8].params, sr, RenderQuality::Live, true);
    moved.play(burst(sr, total, sounding), tail, {128});
    CHECK(moved.graph->restSkippedSamples() >= total / 2);

    Rig effect(chains().back().params, sr, RenderQuality::Live, true); // a chain with an effect always runs
    effect.play(burst(sr, total, sounding), tail, {128});
    CHECK(effect.graph->restSkippedSamples() == 0);

    Rig off(chains()[0].params, sr, RenderQuality::Live, false);
    off.play(burst(sr, total, sounding), tail, {128});
    CHECK(off.graph->restSkippedSamples() == 0);
}

TEST_CASE("a note or a reset on a sleeping graph starts like a fresh one", "[note-on-cost][graph]") {
    const double sr = 48000.0;
    const std::size_t total = 30011; // ends inside a grid step
    const Signal punch = burst(sr, total, 2000), silent(total, 0.0f);
    for (const auto& chain : chains()) {
        INFO(chain.name);
        Rig fresh(chain.params, sr, RenderQuality::Live, true), used(chain.params, sr, RenderQuality::Live, true);
        const auto expected = fresh.play(punch, silent, {128});
        used.play(punch, silent, {128});
        used.configure();
        CHECK(firstDifference(used.play(punch, silent, {128}), expected) == -1);
        used.graph->reset();
        if (chain.params.find("lane") != std::string::npos) used.configure(); // the lanes belong to the note, not to the graph
        CHECK(firstDifference(used.play(punch, silent, {128}), expected) == -1);
    }
}

TEST_CASE("another chain on a sleeping graph does not sleep on", "[note-on-cost][graph]") {
    // The ring modulator's phase moves on while its input is still silent, so a sleep taken over from the
    // note before would be heard.
    const double sr = 48000.0;
    const std::size_t total = 20000;
    const Signal silent(total, 0.0f), late = burst(sr, total, 4000, 5003);
    const std::string ring = R"("ring.enabled":true,"ring.route":"punch","ring.position":0,"ring.mix":1)";
    Rig used(chains()[0].params, sr, RenderQuality::Live, true), next(ring, sr, RenderQuality::Live, true);
    used.play(burst(sr, total, 1000), silent, {128});
    used.preset = next.preset;
    used.desc = next.desc;
    used.configure();
    CHECK(firstDifference(used.play(late, silent, {128}), next.play(late, silent, {128})) == -1);
}

TEST_CASE("a lane goes on while its chain sleeps", "[note-on-cost][graph][control]") {
    // The control of the lane chains above: the second burst comes while the lane is on its way, so a clock
    // that stood still in the sleep, or a gain joined up from its old value, is heard.
    const double sr = 48000.0;
    const std::size_t total = 60000;
    const Signal silent(total, 0.0f), late = sum(burst(sr, total, 700), burst(sr, total, 2000, 40007));
    for (std::size_t c = 8; c <= 10; ++c) {
        INFO(chains()[c].name);
        Rig moving(chains()[c].params, sr, RenderQuality::Live, true), standing(chains()[c].params, sr, RenderQuality::Live, true);
        const auto a = moving.play(late, silent, {128});
        CHECK(moving.graph->restSkippedSamples() > 20000);
        for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
            standing.preset.values.set(pid::lane(i, pid::LaneSlot::Enabled), 0.0f);
        standing.configure();
        const auto b = standing.play(late, silent, {128});
        double change = 0.0, last = 0.0;
        for (std::size_t i = 40100; i < 42000; ++i) {
            if (std::abs(b[i]) < 0.1f) continue;
            const double ratio = static_cast<double>(a[i]) / static_cast<double>(b[i]);
            if (last != 0.0) change = std::max(change, std::abs(ratio / last - 1.0));
            else last = ratio;
        }
        CHECK(change > 0.005); // the two opposed lanes of the second chain: 0.0096
    }
}

TEST_CASE("processChain() on a sleeping chain wakes it", "[note-on-cost][graph]") {
    // processChain() runs one chain on its own (tests and diagnostics). What it leaves in the states has to
    // be heard in the next process().
    const double sr = 48000.0;
    const std::size_t total = 24000;
    const Signal silent(total, 0.0f), loud = burst(sr, 256, 256);
    Rig with(shaper("shpA", 0, "tanh"), sr, RenderQuality::Live, true), without(shaper("shpA", 0, "tanh"), sr, RenderQuality::Live, false);
    std::array<Signal, 2> after;
    for (std::size_t k = 0; k < 2; ++k) {
        Rig& rig = k == 0 ? with : without;
        rig.play(burst(sr, total, 2000), silent, {128});
        Signal out(loud.size());
        rig.graph->processChain(Route::Punch, loud.data(), out.data(), loud.size());
        after[k] = rig.play(silent, silent, {128});
    }
    REQUIRE(with.graph->restSkippedSamples() > 0);
    CHECK(firstDifference(after[0], after[1]) == -1);
    CHECK(std::any_of(after[1].begin(), after[1].end(), [](float x) { return x != 0.0f; }));

    with.graph->prepare(sr, 512, RenderQuality::Live);
    CHECK(with.graph->restSkippedSamples() == 0);
}
