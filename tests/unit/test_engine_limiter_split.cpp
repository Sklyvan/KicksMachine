// The limiter split through the engine facade (docs/contracts/limiter-per-note.md, D-452): acceptance
// rows 2 to 8 as far as KickEngine shows them. Row 1 and the stage streams of row 4 are in
// test_limiter_split.cpp.

#include "LimiterSplitStages.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::split;

namespace {

/// One note alone through a fresh host.
std::vector<float> single(const State& s, int note, int velocity, std::int64_t total, double sr = kSr) {
    EngineHost host(sr);
    setUp(host, s);
    return host.render(total, {noteOn(0, note, velocity)}, Chunking::of(128));
}

/// The first sample of the output that is not zero, or the size.
std::int64_t onsetOf(const std::vector<float>& x) {
    std::size_t i = 0;
    while (i < x.size() && x[i] == 0.0f) ++i;
    return static_cast<std::int64_t>(i);
}

/// The oracle for a patch that neither stage touches: a note is its timbre times its gain, a pure
/// delay of kEntry, the mix of the contract, then a pure delay of kSumDelay.
struct PlainNote {
    std::int64_t at = 0;
    int note = 29;
    int velocity = 127;
    float master = 0.0f;
};

std::vector<float> plainOracle(const std::vector<PlainNote>& notes, std::int64_t total, float declickMs,
                               Take take = Take::AtEntry) {
    std::vector<Layered> layered;
    for (const auto& n : notes) {
        const ParamValues effective = effectiveOf({"default", n.master, declickMs});
        const Timbre t = timbreOf(effective, n.note, n.velocity, total - n.at);
        Layered l{n.at, n.at + kEntry, declickSamples(declickMs), {}};
        l.stream.assign(static_cast<std::size_t>(kEntry), 0.0f);
        for (const float v : t.samples) l.stream.push_back(v * t.gain);
        layered.push_back(std::move(l));
    }
    const auto mix = mixNotes(layered, total, take);
    std::vector<float> out(static_cast<std::size_t>(total), 0.0f);
    for (std::int64_t i = kSumDelay; i < total; ++i)
        out[static_cast<std::size_t>(i)] = mix[static_cast<std::size_t>(i - kSumDelay)];
    return out;
}

/// Where D-460 reads the end of a lone note: the first 32-sample grid point at which the voice is no
/// longer active.
std::int64_t voiceEndOnGrid(const ParamValues& effective) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, km::dsp::RenderQuality::Live);
    voice->setParams(effective);
    voice->setTempo(150.0);
    voice->noteOn(29, 127);
    std::vector<float> buffer(32);
    std::int64_t n = 0;
    do {
        voice->process(buffer.data(), 32);
        n += 32;
    } while (voice->isActive());
    return n;
}

/// The state of row 7 and of rule 2: the one state in which the verification stage has work to do.
const State kExtreme{"eq_stack_extreme", 12.0f, 3.0f};

} // namespace

// ---- Row 2 ----

namespace {

constexpr const char* kStylePresets[] = {"euphoric_01", "frenchcore_01", "gabber_01",
                                         "raw_01",      "uptempo_01",    "zaag_01"};
// The block sizes of the P5-PLG-001 and P5-PLG-002 tests, and the note offsets of the P5-PLG tests.
constexpr std::size_t kBlocks[] = {1, 7, 32, 64, 128, 256, 333, 512, 2048, 4096};
constexpr std::int64_t kNoteAt[] = {0, 1, 31, 32, 33, 100, 511, 512};

/// The lone note at `offset` in blocks of `block` is the oracle shifted by `offset`.
void checkLone(const State& s, int note, int velocity, const std::vector<float>& want, std::size_t block,
               std::int64_t offset, double sr = kSr) {
    INFO(s.preset << " note " << note << " velocity " << velocity << " master " << s.master << " block " << block
                  << " offset " << offset << " at " << sr << " Hz");
    EngineHost host(sr, static_cast<int>(block));
    setUp(host, s);
    const auto length = static_cast<std::int64_t>(want.size());
    const auto got = host.render(offset + length, {noteOn(offset, note, velocity)}, Chunking::of(block));
    CHECK(isSilent(slice(got, 0, offset)));
    const Difference d = compare(got, offset, want, 0, length);
    INFO(d.samples << " samples differ, first " << d.first << " after the note, peak " << d.peakDbfs() << " dBFS");
    CHECK(d.samples == 0);
}

std::vector<float> loneOracle(const State& s, int note, int velocity, double sr = kSr) {
    const ParamValues v = effectiveOf(s);
    const std::int64_t len = kickLength(v, note, sr);
    return splitOracle({{0, note, velocity, v}}, len + 600, sr);
}

} // namespace

TEST_CASE("a lone live note follows the oracle", "[limiter-split][engine]") {
    // All 54 states, each at one block size and offset that take turns (the slow case has the full
    // cross), and for one limited preset every block size and every offset.
    std::size_t turn = 0;
    for (const char* name : kStylePresets)
        for (const float master : {0.0f, -6.0f, 12.0f})
            for (const int velocity : {127, 100, 64}) {
                const State s{name, master};
                const int note = turn % 2 ? 36 : 29;
                const auto want = loneOracle(s, note, velocity);
                REQUIRE(largest(want) > 0.02f);
                checkLone(s, note, velocity, want, kBlocks[2 + turn % 8], kNoteAt[(turn + turn / 8) % 8]);
                ++turn;
            }
    const State limited{"raw_01", -6.0f};
    const auto full = loneOracle(limited, 29, 64);
    for (const std::size_t block : kBlocks) checkLone(limited, 29, 64, full, block, 33);
    for (const std::int64_t offset : kNoteAt) checkLone(limited, 29, 64, full, 512, offset);
    for (const double sr : {44100.0, 96000.0, 192000.0}) {
        const State s{"raw_01"};
        const auto want = loneOracle(s, 29, 64, sr);
        for (const std::size_t block : {std::size_t{1}, std::size_t{64}, std::size_t{512}})
            checkLone(s, 29, 64, want, block, 33, sr);
    }
}

TEST_CASE("a lone live note follows the oracle: every block size at every offset",
          "[limiter-split][engine][slow]") {
    constexpr int kVelocities[] = {127, 100, 64};
    std::size_t turn = 0;
    for (const char* name : kStylePresets)
        for (const float master : {0.0f, -6.0f, 12.0f}) {
            const State s{name, master};
            std::array<std::vector<float>, 3> want;
            for (std::size_t v = 0; v < 3; ++v) want[v] = loneOracle(s, 29, kVelocities[v]);
            // The velocities take turns over the cross, so every block size and offset meets each.
            for (const std::size_t block : kBlocks)
                for (const std::int64_t offset : kNoteAt) {
                    const std::size_t v = turn++ % 3;
                    checkLone(s, 29, kVelocities[v], want[v], block, offset);
                }
        }
}

TEST_CASE("two overlapping notes follow the oracle bit for bit", "[limiter-split][engine]") {
    // The second note inside the entry delay, on its edges, inside the fade and long after it. Two
    // notes add up to the same bits in either order.
    struct Pair {
        const char* preset;
        float master1, master2, fade1, fade2;
        int note2, velocity1, velocity2;
    };
    const Pair pairs[] = {{"raw_01", 0, 0, 3, 3, 29, 127, 127},        {"raw_01", 0, -12, 3, 5, 36, 127, 64},
                          {"zaag_01", -6, 12, 5, 2, 33, 100, 127},     {"frenchcore_01", 12, 0, 2, 2, 36, 64, 100},
                          {"euphoric_01", 0, -6, 4, 3, 29, 64, 127},   {"gabber_01", 12, 12, 3, 3, 36, 127, 100},
                          {"uptempo_01", 0, 12, 5, 5, 31, 127, 127}};
    for (const Pair& p : pairs) {
        const State first{p.preset, p.master1, p.fade1}, second{p.preset, p.master2, p.fade2};
        for (const std::int64_t gap : {1, 35, 36, 37, 100, 144, 4801}) {
            INFO(p.preset << ", second note after " << gap);
            const std::int64_t total = gap + 2400;
            const auto want = splitOracle({{0, 29, p.velocity1, effectiveOf(first)},
                                           {gap, p.note2, p.velocity2, effectiveOf(second)}},
                                          total);
            EngineHost host;
            setUp(host, first);
            const auto got = host.render(total, {noteOn(0, 29, p.velocity1), noteOn(gap, p.note2, p.velocity2)},
                                         Chunking::of(333), {{gap, [&](EngineHost& h) {
                                             h.set("master.gain", p.master2);
                                             h.setInternal("voice.declickMs", p.fade2);
                                         }}});
            const Difference d = compare(got, 0, want, 0, total);
            INFO(d.samples << " samples differ, first at " << d.first << ", peak " << d.peakDbfs() << " dBFS");
            CHECK(d.samples == 0);
        }
    }
}

TEST_CASE("a preset change between overlapping notes leaves the first note as it was",
          "[limiter-split][engine]") {
    const State first{"frenchcore_01"}, second{"zaag_01"};
    for (const std::int64_t gap : {20, 36, 90, 2000}) {
        INFO("second note after " << gap);
        const std::int64_t total = gap + 2400;
        const auto want = splitOracle({{0, 29, 64, effectiveOf(first)}, {gap, 36, 127, effectiveOf(second)}}, total);
        EngineHost host;
        setUp(host, first);
        // Loaded between blocks, while the first note has not entered the mix (gap 20) or is sounding.
        const auto got = host.render(total, {noteOn(0, 29, 64), noteOn(gap, 36)}, Chunking::of(64),
                                     {{gap / 2, [&](EngineHost& h) { setUp(h, second); }}});
        const Difference d = compare(got, 0, want, 0, total);
        INFO(d.samples << " samples differ, first at " << d.first << ", peak " << d.peakDbfs() << " dBFS");
        CHECK(d.samples == 0);
    }
}

TEST_CASE("notes stacked in a fade follow the oracle", "[limiter-split][engine]") {
    // Three notes use the three players, five spaced 130 apart reuse them as they fall free. The order
    // of three additions is not fixed, hence the rounding allowance.
    const std::vector<std::vector<std::int64_t>> patterns{{0, 500, 530}, {0, 500, 501}, {0, 40, 80},
                                                          {0, 300, 430, 560, 690}};
    for (const char* name : kRollPresets) {
        for (const auto& at : patterns) {
            INFO(name << ", " << at.size() << " notes, second at " << at[1] << ", third at " << at[2]);
            const State s{name, 0.0f, 3.0f};
            const ParamValues v = effectiveOf(s);
            const std::int64_t total = at.back() + 2400;
            std::vector<OracleNote> notes;
            std::vector<Midi> midi;
            constexpr std::array<int, 5> kNotes{29, 36, 33, 31, 29};
            constexpr std::array<int, 5> kVelocities{127, 64, 100, 127, 64};
            for (std::size_t i = 0; i < at.size(); ++i) {
                notes.push_back({at[i], kNotes[i], kVelocities[i], v});
                midi.push_back(noteOn(at[i], kNotes[i], kVelocities[i]));
            }
            const auto want = splitOracle(notes, total);
            EngineHost host;
            setUp(host, s);
            const auto got = host.render(total, midi, Chunking::of(128));
            const Difference d = compare(got, 0, want, 0, total, 2e-6);
            INFO(d.samples << " samples differ, first at " << d.first << ", peak " << d.peakDbfs() << " dBFS");
            CHECK(d.samples == 0);
        }
    }
}

// ---- Row 3 ----

TEST_CASE("every hit of a roll is the first hit", "[limiter-split][engine]") {
    struct Level {
        int velocity;
        float master;
    };
    for (const char* name : kRollPresets) {
        REQUIRE(isLimited(effectiveOf({name})));
        for (const Level level : {Level{127, 0.0f}, Level{64, 0.0f}, Level{127, 12.0f}}) {
            const State s{name, level.master};
            const std::int64_t len = kickLength(effectiveOf(s));
            const std::int64_t fade = static_cast<std::int64_t>(declickSamples(s.declickMs));
            const auto alone = single(s, 29, level.velocity, len + 8192);
            REQUIRE(largest(alone) > 0.05f);
            for (const std::int64_t period : {4801, 9600, 19200, 19207}) {
                EngineHost host;
                setUp(host, s);
                const std::int64_t total = 2 * period + len + 4096;
                const auto roll = host.render(total,
                                              {noteOn(0, 29, level.velocity), noteOn(period, 29, level.velocity),
                                               noteOn(2 * period, 29, level.velocity)},
                                              Chunking::of(128));
                for (const std::int64_t hit : {0, 1, 2}) {
                    INFO(name << " velocity " << level.velocity << " master " << level.master << " period " << period
                              << " hit " << hit + 1);
                    // From the first sample after the fade to where the next hit is heard.
                    const std::int64_t from = hit == 0 ? 0 : kLatency + fade;
                    const std::int64_t to = hit < 2 ? std::min(period + kLatency, len + kLatency + 200)
                                                    : len + kLatency + 200;
                    const Difference d = compare(roll, hit * period + from, alone, from, to - from);
                    INFO(d.samples << " samples differ, first at " << from + d.first << " after the note, peak "
                                   << d.peakDbfs() << " dBFS");
                    CHECK(d.samples == 0);
                }
            }
        }
    }
}

TEST_CASE("after the fade every note is its own single hit, whatever sounded before", "[limiter-split][engine]") {
    // Not a roll: other notes, other velocities, uneven gaps, one note inside the entry delay of the
    // note before it, and block sizes that cut the fades.
    struct Hit {
        std::int64_t at;
        int note;
        int velocity;
    };
    const std::vector<Hit> hits{{11, 36, 127},   {2000, 29, 64},  {2020, 33, 127},
                                {5557, 31, 100}, {6001, 29, 127}, {15000, 36, 64}};
    for (const char* name : kRollPresets) {
        const State s{name};
        const std::int64_t len = kickLength(effectiveOf(s));
        const auto fade = static_cast<std::int64_t>(declickSamples(s.declickMs));
        std::vector<Midi> notes;
        for (const auto& h : hits) notes.push_back(noteOn(h.at, h.note, h.velocity));
        EngineHost host;
        setUp(host, s);
        const auto got = host.render(hits.back().at + len + 4096, notes, Chunking::of(333));
        for (std::size_t i = 0; i < hits.size(); ++i) {
            const Hit& h = hits[i];
            const std::int64_t from = kLatency + fade;
            const std::int64_t to = i + 1 < hits.size() ? hits[i + 1].at - h.at + kLatency : len + kLatency + 200;
            if (to <= from) continue; // cut short by the next note
            INFO(name << " hit " << i + 1 << " at " << h.at);
            const auto alone = single(s, h.note, h.velocity, len + 8192);
            const Difference d = compare(got, h.at + from, alone, from, to - from);
            INFO(d.samples << " samples differ, peak " << d.peakDbfs() << " dBFS");
            CHECK(d.samples == 0);
        }
    }
}

// ---- Row 5 ----

TEST_CASE("the loudness step follows the velocity", "[limiter-split][engine]") {
    for (const char* name : kLimitedPresets) {
        const State s{name};
        const ParamValues effective = effectiveOf(s);
        REQUIRE(isLimited(effective));
        for (const int note : {29, 36}) {
            const std::int64_t len = kickLength(effective, note);
            const Timbre full = timbreOf(effective, note, 127, len);
            const auto reference = single(s, note, 127, len + 4096);
            const double peak = largest(reference);
            REQUIRE(peak > 0.5);
            for (const int velocity : {100, 64}) {
                INFO(name << " note " << note << " velocity " << velocity);
                const Timbre t = timbreOf(effective, note, velocity, len);
                REQUIRE(t.gain < 1.0f);
                // Self-check: these velocities change the level only, so the peaks must scale.
                REQUIRE(compare(t.samples, 0, full.samples, 0, len).samples == 0);
                const double ratio = static_cast<double>(t.gain) / static_cast<double>(full.gain);
                const double got = largest(single(s, note, velocity, len + 4096));
                const double error = 20.0 * std::log10(got / (peak * ratio));
                INFO("louder than the gain says by " << error << " dB");
                CHECK(std::abs(error) <= 0.01);
            }
        }
        // The same below unity gain by the master fader.
        const std::int64_t len = kickLength(effective);
        const double peak = largest(single(s, 29, 127, len + 4096));
        for (const float master : {-6.0f, -12.0f}) {
            INFO(name << " master " << master);
            const double ratio = static_cast<double>(timbreOf(effectiveOf({name, master}), 29, 127, 1).gain) /
                                 static_cast<double>(timbreOf(effective, 29, 127, 1).gain);
            const double got = largest(single({name, master}, 29, 127, len + 4096));
            const double error = 20.0 * std::log10(got / (peak * ratio));
            INFO("louder than the gain says by " << error << " dB");
            CHECK(std::abs(error) <= 0.01);
        }
    }
}

// ---- Row 6 ----

TEST_CASE("the latency does not move", "[limiter-split][engine]") {
    struct Rate {
        double sr;
        int latency;
    };
    for (const Rate r : {Rate{44100.0, 73}, Rate{48000.0, 75}, Rate{96000.0, 92}, Rate{192000.0, 125}}) {
        for (const State& s : {State{}, State{"raw_01"}, State{"frenchcore_01", 12.0f}}) {
            for (const int velocity : {127, 64}) {
                INFO(s.preset << " at " << r.sr << " Hz, velocity " << velocity);
                EngineHost host(r.sr, 256);
                REQUIRE(host.prepared);
                setUp(host, s);
                CHECK(host.engine->latencySamples() == r.latency);
                const Timbre t = timbreOf(effectiveOf(s), 29, velocity, 4096, r.sr);
                REQUIRE(onsetOf(t.samples) < 4096);
                constexpr std::int64_t kAt = 5;
                const auto got = host.render(8192, {noteOn(kAt, 29, velocity)}, Chunking::of(256));
                CHECK(onsetOf(got) == kAt + onsetOf(t.samples) + r.latency);
            }
        }
    }
}

// ---- Row 4, through the engine (the dense grid is over the stage streams) ----

namespace {

/// Overlapping pairs and bursts of five through the engine. Every `stride`-th offset of the list,
/// starting in turn with the fade, at each of `fades`; bursts starting at each of `burstAt`.
void checkEngineOverlaps(const std::vector<float>& fades, std::size_t stride, const std::vector<std::int64_t>& burstAt) {
    constexpr std::int64_t kOffsets[] = {1, 2, 35, 36, 37, 38, 95, 96, 143, 145, 1201, 4801};
    double worst = -1000.0;
    std::string where;
    auto check = [&](const State& s, const std::vector<Midi>& notes, const std::string& tag) {
        EngineHost host;
        setUp(host, s);
        const auto got = host.render(notes.back().at + kLatency + 900, notes, Chunking::of(512));
        const double peak = truePeakDb(got);
        if (!(peak <= worst)) {
            worst = peak;
            where = tag;
        }
    };
    for (const char* name : kLimitedPresets)
        for (const float master : {0.0f, 12.0f})
            for (const float ms : fades)
                for (std::size_t k = static_cast<std::size_t>(ms) % stride; k < std::size(kOffsets); k += stride) {
                    const std::int64_t d = kOffsets[k];
                    const State s{name, master, ms};
                    const std::string tag = std::string(name) + " master " + std::to_string(master) + " fade " +
                                            std::to_string(ms) + " ms offset " + std::to_string(d);
                    check(s, {noteOn(0), noteOn(d)}, tag);
                    check(s, {noteOn(0), noteOn(d, 36)}, tag + " F1 then C2");
                    check(s, {noteOn(0, 36), noteOn(d, 29, 64)}, tag + " C2 then F1 at 64");
                }
    // Bursts of five notes inside one fade.
    for (const char* name : kRollPresets)
        for (const float master : {0.0f, 12.0f})
            for (const float ms : {2.0f, 5.0f})
                for (const std::int64_t d : burstAt)
                    for (const std::int64_t e1 : {1, 17, 64})
                        for (const std::int64_t e2 : {1, 31}) {
                            check({name, master, ms},
                                  {noteOn(0), noteOn(d, 36), noteOn(d + e1), noteOn(d + e1 + e2, 29),
                                   noteOn(d + e1 + e2 + 2, 36)},
                                  std::string(name) + " master " + std::to_string(master) + " burst at " +
                                      std::to_string(d));
                        }
    INFO("worst " << worst << " dBTP at " << where);
    CHECK(worst <= kBoundDb);
}

} // namespace

TEST_CASE("overlapping limited kicks stay under the ceiling", "[limiter-split][engine]") {
    checkEngineOverlaps({2.0f, 5.0f}, 2, {301, 4801});
}

TEST_CASE("overlapping limited kicks stay under the ceiling: every engine offset", "[limiter-split][engine][slow]") {
    checkEngineOverlaps({2.0f, 3.0f, 4.0f, 5.0f}, 1, {301, 1507, 4801});
}

// ---- Row 7 ----

TEST_CASE("the extreme state stays bounded", "[limiter-split][engine]") {
    // The timbre of this state reaches +333 dBFS. Unclamped, a note's own stage leaves 4x peaks far
    // over the ceiling and only the stage on the sum removes them. If the input of that stage is
    // clamped to the voice's runaway guard it leaves none, and then this case holds with or without a
    // stage on the sum (tests/scripts/test_limiter_split_interface.py still asks for the call).
    const std::int64_t len = kickLength(effectiveOf(kExtreme));
    const std::vector<Midi> notes{noteOn(0),
                                  noteOn(100, 36, 64),
                                  noteOn(130, 29, 100),
                                  noteOn(5000, 36),
                                  noteOn(5036, 29),
                                  noteOn(5037, 31, 1),
                                  noteOn(20000),
                                  noteOn(20007, 36),
                                  noteOn(20029, 29),
                                  noteOn(20050, 36),
                                  noteOn(20071, 29)};
    const std::int64_t total = 20071 + len + 2000;
    auto run = [&](const Chunking& c) {
        EngineHost host;
        setUp(host, kExtreme);
        return host.render(total, notes, c); // throws on a non-finite sample
    };
    const auto base = run(Chunking::of(1));
    REQUIRE(largest(base) > 0.5f);
    CHECK(largest(base) < 1.0f);
    CHECK(truePeakDb(base) <= kBoundDb);
    for (const std::size_t block : {7, 32, 36, 64, 333, 512, 4096}) {
        INFO("block " << block);
        const auto got = run(Chunking::of(block));
        CHECK(compare(got, 0, base, 0, total).samples == 0);
    }
    const auto mixed = run(Chunking::cycle({1, 0, 37, 511, 2, 35, 0, 900, 19}));
    CHECK(compare(mixed, 0, base, 0, total).samples == 0);
}

// ---- Rule 2: the sum's stage and the idle point ----

TEST_CASE("a note that finds the engine idle finds the stage on the sum reset", "[limiter-split][engine]") {
    // Only the extreme state gives the stage on the sum anything to do, so only there can a test hear
    // whether a note found it reset: its segments are counted from the reset. Second notes around the
    // idle point, each against the same note on an engine that has never played. That the stage is not
    // reset for a note that comes earlier is heard in the overlap cases, which would lose its delay line.
    // (If the input of a note's stage is clamped to the voice's runaway guard, the stage on the sum
    // never acts in any state and this case cannot tell a reset from none.)
    ParamValues held = effectiveOf(kExtreme);
    held.set(pid::kVoiceLengthSec, 0.1f);
    const std::int64_t ended = voiceEndOnGrid(held);
    constexpr std::int64_t kHear = 6000; // the stage starts to work some 3000 to 4000 samples into this kick
    struct Second {
        std::vector<float> out;
        bool foundIdle = false;
    };
    auto run = [&](std::int64_t at, std::size_t block) {
        EngineHost host;
        setUp(host, kExtreme);
        host.setInternal("voice.length", 0.1f);
        host.render(at, {noteOn(0)}, Chunking::of(block));
        const bool idle = host.engine->isIdle();
        return Second{host.render(kHear, {noteOn(0)}, Chunking::of(block)), idle};
    };
    EngineHost untouched;
    setUp(untouched, kExtreme);
    untouched.setInternal("voice.length", 0.1f);
    const std::vector<float> fresh = untouched.render(kHear, {noteOn(0)}, Chunking::of(512));
    REQUIRE(largest(fresh) > 0.5f);
    constexpr std::int64_t kSide = 16; // second notes on each side of the idle point
    int restarted = 0;
    for (std::int64_t at = ended + kLatency - kSide; at < ended + kLatency + kSide; ++at) {
        INFO("second note " << at - ended << " samples after the voice ended");
        const Second base = run(at, 1);
        for (const std::size_t block : {50, 512}) CHECK(compare(run(at, block).out, 0, base.out, 0, kHear).samples == 0);
        CHECK(base.foundIdle == (at >= ended + kLatency));
        if (base.foundIdle) {
            CHECK(compare(base.out, 0, fresh, 0, kHear).samples == 0);
            ++restarted;
        }
    }
    CHECK(restarted == kSide);
}

TEST_CASE("the engine goes idle where D-460 put it", "[limiter-split][engine]") {
    // The voice's activity, read on a 32-sample grid from the last note-on, then the latency.
    auto expected = [](const ParamValues& effective, std::int64_t second) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, km::dsp::RenderQuality::Live);
        voice->setParams(effective);
        voice->setTempo(150.0);
        voice->noteOn(29, 127);
        std::vector<float> buffer(32);
        for (std::int64_t i = 0; i < second; ++i) voice->process(buffer.data(), 1);
        if (second > 0) voice->noteOn(29, 127);
        std::int64_t n = 0;
        do {
            voice->process(buffer.data(), 32);
            n += 32;
        } while (voice->isActive());
        return second + n + kLatency;
    };
    for (const State& s : {State{}, State{"zaag_01"}, State{"raw_01", 12.0f}, kExtreme}) {
        for (const std::int64_t second : {0, 1, 33, 36, 1000}) {
            INFO(s.preset << ", second note at " << second);
            EngineHost host;
            setUp(host, s);
            const std::int64_t want = expected(effectiveOf(s), second);
            std::vector<Midi> notes{noteOn(0)};
            if (second > 0) notes.push_back(noteOn(second));
            host.render(want - 1, notes, Chunking::of(1));
            CHECK_FALSE(host.engine->isIdle());
            host.block(1);
            CHECK(host.engine->isIdle());
        }
    }
}

// ---- Fixtures for rules 1 and 4 that are not shaped like the design ----

TEST_CASE("a note inside the entry delay of the one before it is mixed, not dropped", "[limiter-split][engine]") {
    for (const std::int64_t gap : {1, 2, 17, 35, 36, 37, 74, 75, 76}) {
        for (const float ms : {2.0f, 5.0f}) {
            INFO("gap " << gap << ", fade " << ms << " ms");
            const std::int64_t total = gap + 2400;
            const auto want = plainOracle({{0, 29, 127}, {gap, 36, 64}}, total, ms);
            REQUIRE(largest(want) > 0.1f);
            EngineHost host;
            host.setInternal("voice.declickMs", ms);
            const auto got = host.render(total, {noteOn(0), noteOn(gap, 36, 64)}, Chunking::of(64));
            REQUIRE(host.engine->maxGainReductionDb() == 0.0); // neither stage has worked
            const Difference d = compare(got, 0, want, 0, total);
            INFO(d.samples << " samples differ, first at " << d.first);
            CHECK(d.samples == 0);
        }
    }
}

TEST_CASE("a note keeps the gain of its own note-on while the fader moves", "[limiter-split][engine]") {
    // master.gain changes inside the first note's entry delay, then a second note takes the new value.
    for (const std::int64_t second : {20, 36, 500}) {
        INFO("second note at " << second);
        const std::int64_t total = second + 2400;
        const auto want = plainOracle({{0, 29, 127, 0.0f}, {second, 29, 127, -12.0f}}, total, 3.0f);
        EngineHost host;
        const auto got = host.render(total, {noteOn(0), noteOn(second)}, Chunking::of(64),
                                     {{10, [](EngineHost& h) { h.set("master.gain", -12.0f); }}});
        const Difference d = compare(got, 0, want, 0, total);
        INFO(d.samples << " samples differ, first at " << d.first);
        CHECK(d.samples == 0);
    }
}

TEST_CASE("with no player free the one quietest at the new note's entry is taken", "[limiter-split][engine]") {
    // Four notes inside one 5 ms fade. At the fourth note-on the third is the quietest (it has only
    // started), at the fourth note's entry the second is (weights 0.419, 0.206 and 0.290): rule 4 takes
    // the player of the second.
    const std::vector<PlainNote> notes{{0, 29, 127}, {70, 33, 127}, {140, 36, 127}, {210, 31, 127}};
    constexpr std::int64_t kTotal = 3000;
    const auto want = plainOracle(notes, kTotal, 5.0f);
    const auto wrong = plainOracle(notes, kTotal, 5.0f, Take::AtNoteOn);
    constexpr double kRounding = 2e-6; // three players: the order of the additions is free
    // How the taken player ends between the fourth note-on and its entry is not fixed, so that stretch
    // of the output is left out.
    constexpr std::int64_t kCutFrom = 210 + kSumDelay, kCutTo = 210 + kLatency;
    REQUIRE(compare(wrong, kCutTo, want, kCutTo, kTotal - kCutTo, kRounding).samples > 50);
    for (const std::size_t block : {1, 64, 512}) {
        INFO("block " << block);
        EngineHost host;
        host.setInternal("voice.declickMs", 5.0f);
        const auto got = host.render(kTotal, {noteOn(0), noteOn(70, 33), noteOn(140, 36), noteOn(210, 31)},
                                     Chunking::of(block));
        REQUIRE(host.engine->maxGainReductionDb() == 0.0);
        CHECK(compare(got, 0, want, 0, kCutFrom, kRounding).samples == 0);
        const Difference d = compare(got, kCutTo, want, kCutTo, kTotal - kCutTo, kRounding);
        INFO(d.samples << " samples differ, peak " << d.peakDbfs() << " dBFS");
        CHECK(d.samples == 0);
    }
}

TEST_CASE("a note after a kick that has ended starts at full weight", "[limiter-split][engine]") {
    // Between the end of a kick and the idle point its smoothing stage still empties. A note there has
    // nothing to fade against: it is a lone hit from its first sample, plus what is left of the old kick.
    for (const State& s : {State{}, State{"raw_01"}, State{"zaag_01", -6.0f, 5.0f}}) {
        EngineHost first;
        setUp(first, s);
        std::int64_t idle = 1;
        std::vector<float> old = first.block(1, {noteAt(0)});
        while (!first.engine->isIdle()) {
            REQUIRE(idle < 200000);
            old.push_back(first.block(1)[0]);
            ++idle;
        }
        constexpr std::int64_t kHear = 3000;
        const auto lone = single(s, 36, 127, kHear);
        REQUIRE(largest(lone, 0, 200) > 0.1f); // the attack a fade-in would take away
        for (std::int64_t back = 1; back < kLatency; ++back) {
            INFO(s.preset << ", second note " << back << " samples before the idle point");
            const std::int64_t at = idle - back;
            EngineHost host;
            setUp(host, s);
            const auto got = slice(host.render(at + kHear, {noteOn(0), noteOn(at, 36)}, Chunking::of(512)), at, kHear);
            auto want = lone;
            for (std::int64_t i = 0; i < back; ++i)
                want[static_cast<std::size_t>(i)] += old[static_cast<std::size_t>(at + i)];
            const Difference d = compare(got, 0, want, 0, kHear, 1e-6);
            INFO(d.samples << " samples differ, first at " << d.first << ", peak " << d.peak);
            CHECK(d.samples == 0);
            // The default kick has settled below -120 dBFS by then, so this is the lone hit itself.
            if (s.preset == "default") CHECK(compare(got, 0, lone, 0, kHear, 2e-6).samples == 0);
        }
    }
}

TEST_CASE("a taken player ends without a step", "[limiter-split][engine]") {
    // D-455. A smooth patch and four notes inside one fade, so that the fourth takes a player. A cut of
    // that player, at the note-on or at the new note's entry, is a sample step of 0.21 to 0.29.
    constexpr double kStep = 0.12;
    auto stepsOver = [](const std::vector<float>& x, std::int64_t from, std::int64_t to, double& worst) {
        int over = 0;
        for (std::int64_t i = from; i < to; ++i) {
            const double step = std::abs(static_cast<double>(x[static_cast<std::size_t>(i)]) -
                                         static_cast<double>(x[static_cast<std::size_t>(i - 1)]));
            if (!(step <= kStep)) ++over; // a NaN counts
            worst = std::max(worst, step);
        }
        return over;
    };
    double worst = 0.0;
    REQUIRE(stepsOver(single({}, 29, 127, 3000), 1, 3000, worst) == 0); // the patch has no such step itself
    for (const std::int64_t base : {0, 1000, 4801})
        for (const std::int64_t gap : {1, 5, 20, 37, 50, 70, 90, 120})
            for (const std::int64_t extra : {0, 17, 35, 60}) {
                const std::int64_t fourth = base + 3 * gap + extra, end = fourth + kLatency + 300;
                std::vector<Midi> notes{noteOn(base), noteOn(base + gap, 33), noteOn(base + 2 * gap, 36), noteOn(fourth, 31)};
                if (base > 0) notes.push_back(noteOn(0));
                INFO("notes from " << base << ", " << gap << " apart, the fourth " << extra << " later");
                EngineHost host;
                const auto got = host.render(end, notes, Chunking::of(64));
                double step = 0.0;
                const int over = stepsOver(got, fourth, end, step);
                worst = std::max(worst, step);
                INFO("largest step " << step);
                CHECK(over == 0);
            }
    INFO("largest step of all " << worst);
    CHECK(worst > 0.0);
}

TEST_CASE("of two notes on one sample in two calls only the second is heard", "[limiter-split][engine]") {
    // A note in a zero-length block starts on the next sample, and so does one at offset 0 of the block
    // after it. From idle, over a sounding kick, and with every player in use.
    const std::vector<std::vector<Midi>> before{{}, {noteOn(0)}, {noteOn(0), noteOn(1930), noteOn(1960, 33)},
                                                {noteOn(0), noteOn(1930), noteOn(1960, 33), noteOn(1990, 31)}};
    for (const State& s : {State{}, State{"raw_01", -6.0f, 5.0f}})
        for (const auto& earlier : before) {
            INFO(s.preset << ", " << earlier.size() << " notes before");
            constexpr std::int64_t kAt = 2000, kTotal = 6000;
            auto notes = earlier;
            notes.push_back(noteOn(kAt, 36, 100));
            auto run = [&](bool twice) {
                EngineHost host;
                setUp(host, s);
                return host.render(kTotal, notes, Chunking::of(128), {{kAt, [&](EngineHost& h) {
                                       h.block(0, twice ? std::vector<MidiEvent>{noteAt(0, 40)} : std::vector<MidiEvent>{});
                                   }}});
            };
            const Difference d = compare(run(true), 0, run(false), 0, kTotal);
            INFO(d.samples << " samples differ, first at " << d.first << ", peak " << d.peak);
            CHECK(d.samples == 0);
        }
}

TEST_CASE("retriggers on block edges are sample accurate", "[limiter-split][engine]") {
    // A note on the last sample of a block, one 36 samples before a block's end (it enters on the next
    // block's first sample), one in a zero-length block, against the stream rendered sample by sample.
    for (const State& s : {State{"raw_01"}, State{"zaag_01", 12.0f}}) {
        INFO(s.preset);
        EngineHost ref;
        setUp(ref, s);
        const auto want = ref.render(6000,
                                     {noteOn(511), noteOn(512, 36), noteOn(1475, 33, 64), noteOn(2047, 31),
                                      noteOn(3000), noteOn(3000 + 36, 36)},
                                     Chunking::of(1));
        EngineHost host;
        setUp(host, s);
        std::vector<float> got;
        auto add = [&](std::size_t n, const std::vector<MidiEvent>& events = {}) {
            const auto part = host.block(n, events);
            got.insert(got.end(), part.begin(), part.end());
        };
        add(512, {noteAt(511)});          // last sample of the block
        add(1, {noteAt(0, 36)});          // the very next sample
        add(998, {noteAt(962, 33, 64)});  // 1475: 36 samples before this block's end
        add(537, {noteAt(536, 31)});      // 2047
        add(952);                         // up to 3000
        add(0, {noteAt(0)});              // starts on the next sample
        add(36);
        add(1, {noteAt(0, 36)});
        add(6000 - got.size());
        REQUIRE(got.size() == want.size());
        CHECK(compare(got, 0, want, 0, 6000).samples == 0);
    }
}

TEST_CASE("a reset or a new rate leaves no note behind", "[limiter-split][engine]") {
    // Mid-crossfade, and with a note still in its entry delay.
    const State s{"raw_01"};
    for (const std::int64_t when : {110, 135, 137, 400}) {
        INFO("at " << when);
        for (const double newRate : {44100.0, 48000.0, 96000.0}) {
            EngineHost fresh(newRate);
            setUp(fresh, s);
            const auto want = fresh.render(9000, {noteOn(7, 33, 100)}, Chunking::of(128));

            EngineHost host;
            setUp(host, s);
            host.render(when, {noteOn(0), noteOn(100, 36)}, Chunking::of(64));
            if (newRate == kSr) host.engine->reset();
            else REQUIRE(host.prepare(newRate, 512));
            CHECK(isSilent(host.render(4096, {}, Chunking::of(97))));
            const auto got = host.render(9000, {noteOn(7, 33, 100)}, Chunking::of(128));
            INFO("rate " << newRate);
            CHECK(compare(got, 0, want, 0, 9000).samples == 0);
        }
    }
}

// ---- Row 8 ----

TEST_CASE("the split allocates nothing", "[limiter-split][engine][realtime]") {
    for (const State& s : {State{"raw_01", 12.0f, 5.0f}, State{"frenchcore_01", -6.0f, 2.0f}, kExtreme}) {
        INFO(s.preset);
        EngineHost host(kSr, 256);
        setUp(host, s);
        std::mt19937 rng(20261223);
        // Drawn before the counting starts.
        std::vector<std::pair<std::size_t, std::vector<MidiEvent>>> blocks;
        for (int b = 0; b < 400; ++b) {
            const std::size_t n = 1 + rng() % 700;
            std::vector<MidiEvent> events;
            if (b % 3 == 0) {
                const int burst = 1 + static_cast<int>(rng() % 8);
                int at = static_cast<int>(rng() % n);
                for (int k = 0; k < burst; ++k) {
                    events.push_back(noteAt(std::min(at, static_cast<int>(n) - 1), 24 + static_cast<int>(rng() % 36),
                                            1 + static_cast<int>(rng() % 127)));
                    at += static_cast<int>(rng() % 50);
                }
            }
            blocks.emplace_back(n, std::move(events));
        }
        const long allocs = audioThreadAllocations();
        const long frees = audioThreadDeallocations();
        float peak = 0.0f;
        for (std::size_t b = 0; b < blocks.size(); ++b) {
            peak = std::max(peak, largest(host.block(blocks[b].first, blocks[b].second)));
            if (b % 97 == 96) {
                const AudioThreadScope audio;
                host.engine->reset();
            }
        }
        CHECK(peak > 0.05f);
        CHECK(peak < 1.0f);
        if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build); RTSan checks this path");
        CHECK(audioThreadAllocations() - allocs == 0);
        CHECK(audioThreadDeallocations() - frees == 0);
    }
}
