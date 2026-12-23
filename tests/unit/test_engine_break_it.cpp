// Break-it pass over the engine facade (P5-PLG-001, P5-PAR-001, P5-PLG-002): whole random sessions,
// every registry parameter included, on one engine that keeps its state from session to session.

#include "EngineHost.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <random>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

#ifndef KM_BREAK_IT_SESSIONS
#define KM_BREAK_IT_SESSIONS 40
#endif
constexpr std::uint32_t kSessions = KM_BREAK_IT_SESSIONS; // the local pass ran far more

struct Session {
    double sampleRate = 48000.0;
    std::int64_t total = 0;
    std::vector<Midi> notes;
    std::vector<Between> changes;
};

float drawValue(const ParamSpec& spec, std::mt19937& rng) {
    switch (rng() % 8) {
    case 0: return spec.min;
    case 1: return spec.max;
    case 2:
    case 3:
    case 4: return spec.def;
    default: return fromNormalised(spec, static_cast<float>(rng() % 1001) / 1000.0f);
    }
}

/// A random preset, retrigger bursts, host automation, tempo gaps and resets.
Session drawSession(std::uint32_t seed) {
    std::mt19937 rng(seed);
    const auto& reg = ParamRegistry::instance();
    constexpr double rates[] = {44100.0, 48000.0, 88200.0, 96000.0, 192000.0};
    Session s;
    s.sampleRate = rates[rng() % std::size(rates)];
    s.total = 12000;
    Preset preset;
    for (std::size_t i = 0; i < reg.size(); ++i) preset.values.setAt(i, drawValue(reg[i], rng));
    preset.values.set(pid::kVoiceLengthSec, 0.05f + static_cast<float>(rng() % 100) * 0.001f);
    preset.macros = styleMacros(styles()[rng() % styles().size()].id);
    s.changes.push_back({0, [preset](EngineHost& h) { h.load(preset); }});

    std::int64_t at = static_cast<std::int64_t>(rng() % 300);
    while (at < s.total) {
        const int burst = rng() % 4 == 0 ? 6 : 1;
        for (int k = 0; k < burst; ++k)
            s.notes.push_back(noteOn(at + static_cast<std::int64_t>(rng() % 90), static_cast<int>(rng() % 128),
                                     1 + static_cast<int>(rng() % 127)));
        at += 200 + static_cast<std::int64_t>(rng() % 6000);
    }
    for (int k = 0; k < 6; ++k) {
        const auto when = static_cast<std::int64_t>(rng() % static_cast<std::uint32_t>(s.total));
        const std::size_t slot = rng() % hostParams().size();
        const float value = drawValue(reg[hostParams()[slot].index], rng);
        const double bpm = rng() % 3 == 0 ? std::numeric_limits<double>::quiet_NaN() : 20.0 + rng() % 980;
        s.changes.push_back({when, [slot, value, bpm](EngineHost& h) {
                                 h.values[slot] = value;
                                 h.bpm = bpm;
                             }});
    }
    if (rng() % 3 == 0)
        s.changes.push_back({static_cast<std::int64_t>(rng() % 12000), [](EngineHost& h) { h.engine->reset(); }});
    return s;
}

} // namespace

TEST_CASE("random sessions on one engine: finite, bounded, and the same for every block size",
          "[p5-plg-001][engine][breakit]") {
    EngineHost small, large, mixed; // reused: every session starts on what the last one left behind
    std::mt19937 rng(77);
    std::uint32_t audible = 0;
    for (std::uint32_t seed = 1; seed <= kSessions; ++seed) {
        INFO("session " << seed);
        const Session s = drawSession(seed);
        for (EngineHost* h : {&small, &large, &mixed}) {
            h->bpm = 120.0;
            REQUIRE(h->prepare(s.sampleRate, h == &small ? 1 : 512));
        }
        std::vector<std::size_t> cuts;
        for (int i = 0; i < 40; ++i) cuts.push_back(rng() % 9 == 0 ? 0 : 1 + rng() % 4096);
        cuts.push_back(1);
        const auto a = small.render(s.total, s.notes, Chunking::of(1), s.changes);
        const auto b = large.render(s.total, s.notes, Chunking::of(4096), s.changes);
        const auto c = mixed.render(s.total, s.notes, Chunking::cycle(cuts), s.changes);
        CHECK(firstMismatch(a, b) == -1);
        CHECK(firstMismatch(a, c) == -1);
        CHECK(largest(a) < 1.0f);
        audible += largest(a) > 0.01f ? 1 : 0;
    }
    CHECK(audible > kSessions / 2);
}

// The limiter is reset by a note that finds the engine idle and carries on for one that comes just
// before. With a kick cut off at full level the two sound different, so the idle point must be the same
// sample for every block size: every gap around it is tried.
TEST_CASE("the idle point is the same sample for every block size", "[p5-plg-001][engine][breakit]") {
    auto setUp = [](EngineHost& h) {
        h.set("master.gain", 12.0f);
        h.set("tail.ampHold", 4000.0f);
        h.setInternal("voice.length", 0.1f);
    };
    ParamValues held;
    held.set(pid::kMasterGain, 12.0f);
    held.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHold), 4000.0f);
    held.set(pid::kVoiceLengthSec, 0.1f);
    const std::int64_t len = kickLength(held);

    auto run = [&](std::int64_t gap, std::size_t block) {
        EngineHost host;
        setUp(host);
        const auto out = host.render(len + gap + 2000, {noteOn(0), noteOn(len + gap)}, Chunking::of(block));
        return slice(out, len + gap, 2000);
    };
    const auto fresh = run(5000, 512);
    int carried = 0, restarted = 0;
    for (std::int64_t gap = 60; gap < 160; ++gap) {
        INFO("gap " << gap);
        const auto base = run(gap, 1);
        for (const std::size_t block : {7, 32, 50, 512}) CHECK(firstMismatch(run(gap, block), base) == -1);
        (firstMismatch(base, fresh) == -1 ? restarted : carried) += 1;
    }
    // Self-check: the range holds the idle point, and which side a note falls on is audible.
    CHECK(carried > 0);
    CHECK(restarted > 0);
}

namespace {

/// A hot kick cut off at full level after 0.1 s: whether the limiter was reset is audible.
void makeCutOff(EngineHost& h) {
    h.set("master.gain", 12.0f);
    h.set("tail.ampHold", 4000.0f);
    h.setInternal("voice.length", 0.1f);
}

/// Renders sample by sample until the engine is idle, then checks that it stays idle and that the
/// voice does no more work. Returns how many samples it took, or -1.
std::int64_t samplesToIdle(EngineHost& h) {
    std::int64_t n = 0;
    while (!h.engine->isIdle()) {
        if (++n > 20000) return -1;
        h.block(1);
    }
    const auto work = h.engine->subBlocksRendered();
    for (int i = 0; i < 100; ++i) h.block(1);
    CHECK(h.engine->isIdle());
    CHECK(h.engine->subBlocksRendered() == work);
    return n;
}

} // namespace

// The grid of D-460 is counted from the last note-on: neither an earlier note nor what sounded before
// a reset may move the idle point.
TEST_CASE("the idle point is counted from the last note-on", "[p5-plg-001][engine][breakit]") {
    auto start = [](EngineHost& h) {
        makeCutOff(h);
        h.block(1, {noteAt(0)});
    };
    EngineHost fresh;
    start(fresh);
    const std::int64_t want = samplesToIdle(fresh);
    REQUIRE(want > 4800);

    for (const std::size_t offset : {1, 17, 31, 33}) {
        INFO("offset " << offset);
        EngineHost retriggered;
        makeCutOff(retriggered);
        retriggered.block(offset, {noteAt(0)});
        retriggered.block(1, {noteAt(0)});
        CHECK(samplesToIdle(retriggered) == want);

        EngineHost restarted;
        makeCutOff(restarted);
        restarted.block(offset, {noteAt(0)});
        restarted.engine->reset();
        restarted.block(1, {noteAt(0)});
        CHECK(samplesToIdle(restarted) == want);
    }
}

TEST_CASE("a retrigger in front does not move the idle point", "[p5-plg-001][engine][breakit]") {
    ParamValues held;
    held.set(pid::kMasterGain, 12.0f);
    held.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHold), 4000.0f);
    held.set(pid::kVoiceLengthSec, 0.1f);
    const std::int64_t len = kickLength(held);

    // The note after the gap, as it sounds after one kick at `last`, or after a kick at 0 and one at `last`.
    auto run = [&](bool retrigger, std::int64_t last, std::int64_t gap, std::size_t block) {
        EngineHost host;
        makeCutOff(host);
        std::vector<Midi> notes{noteOn(last), noteOn(last + len + gap)};
        if (retrigger) notes.push_back(noteOn(0));
        return slice(host.render(last + len + gap + 2000, notes, Chunking::of(block)), last + len + gap, 2000);
    };
    const auto fresh = run(false, 17, 5000, 512);
    for (const std::int64_t last : {17, 33}) {
        int carried = 0, restarted = 0;
        for (std::int64_t gap = 60; gap < 160; ++gap) {
            INFO("last note at " << last << ", gap " << gap);
            const auto got = run(true, last, gap, 1);
            CHECK(firstMismatch(run(true, last, gap, 50), got) == -1);
            CHECK(firstMismatch(run(true, last, gap, 512), got) == -1);
            const bool idle = firstMismatch(got, fresh) == -1;
            CHECK(idle == (firstMismatch(run(false, last, gap, 512), fresh) == -1));
            (idle ? restarted : carried) += 1;
        }
        CHECK(carried > 0); // self-check, as above
        CHECK(restarted > 0);
    }
}

TEST_CASE("a failed prepare reports no latency", "[p5-plg-001][engine][breakit]") {
    EngineHost host;
    REQUIRE(host.engine->latencySamples() == 75);
    CHECK_FALSE(host.prepare(8000.0, 512));
    CHECK(host.engine->latencySamples() == 0);
    REQUIRE(host.prepare(48000.0, 512));
    CHECK(host.engine->latencySamples() == 75);
}

TEST_CASE("notes that share a sample cost one note-on", "[p5-plg-002][engine][breakit]") {
    // The voice primes its latency at every note-on it gets, which its sub-block counter shows.
    auto work = [](std::size_t notes) {
        EngineHost host;
        host.block(64, {noteAt(0)});
        const auto before = host.engine->subBlocksRendered();
        std::vector<MidiEvent> events;
        for (std::size_t i = 0; i < notes; ++i) events.push_back(noteAt(5, 20 + static_cast<int>(i % 40)));
        events.push_back(noteAt(5));
        host.block(64, events);
        return host.engine->subBlocksRendered() - before;
    };
    CHECK(work(200) == work(0));
}
