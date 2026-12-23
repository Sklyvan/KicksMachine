// P5-PLG-001: the JUCE-free engine facade (docs/contracts/P5-PLG-001.md, D-421). The oracle is
// built here from the two parts the contract names, KickVoice at Live and dsp::TruePeakLimiter.

#include "EngineHost.h"
#include "PresetCorpus.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <thread>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

constexpr double kSr = 48000.0;

/// A patch loud enough that the output limiter works on every kick (master +12 dB).
ParamValues hotParams() {
    ParamValues v;
    v.set(pid::kMasterGain, 12.0f);
    return v;
}

void makeHot(EngineHost& h) { h.set("master.gain", 12.0f); }

/// Block sizes 1..max with zero-length blocks mixed in, reproducible.
Chunking irregular(std::uint32_t seed, std::size_t max) {
    std::mt19937 rng(seed);
    std::vector<std::size_t> p;
    for (int i = 0; i < 97; ++i) {
        const auto r = rng();
        p.push_back(r % 11 == 0 ? 0u : 1u + static_cast<std::size_t>(r >> 8) % max);
    }
    p.push_back(1);
    return Chunking::cycle(std::move(p));
}

double truePeakDb(const std::vector<float>& x, double sr) {
    km::dsp::TruePeakMeter m;
    m.prepare(sr, 4096);
    for (std::size_t i = 0; i < x.size(); i += 4096) m.process(x.data() + i, std::min<std::size_t>(4096, x.size() - i));
    return m.peakDb();
}

int limiterLatency(double sr) {
    km::dsp::TruePeakLimiter l;
    l.prepare(sr, 512);
    return l.latencySamples();
}

/// Marker m identifies one published snapshot in internal parameters, in a macro and in a value the
/// host owns (which must never show up).
EngineSnapshot markedSnapshot(int m) {
    const auto& reg = ParamRegistry::instance();
    EngineSnapshot s;
    s.values.set(pid::kVoiceLengthSec, 3.0f + static_cast<float>(m) * 0.001f);
    s.values.set(pid::layer(pid::Layer::Noise, pid::LayerSlot::NoiseSeed), static_cast<float>(m));
    s.values.set(pid::lane(7, pid::LaneSlot::Target), static_cast<float>(m));
    s.values.set(pid::layer(pid::Layer::Tok, pid::LayerSlot::FixedNote), static_cast<float>(m % 128));
    s.values.set(pid::lanePoint(7, 4, 1), static_cast<float>(m % 1000) * 0.001f);
    s.values.set(pid::kMasterGain, -static_cast<float>(1 + m % 20)); // host-owned: must be ignored
    Macro macro{"marker"};
    const float db = -static_cast<float>(1 + m % 40);
    macro.addTarget(MacroTarget{reg[*reg.indexOf("tail.level")].id, db, db, 0.0f});
    s.macros.add(macro);
    return s;
}

/// The marker the effective values carry, or -1 when they mix two snapshots; 0 for the defaults.
int markerOf(const ParamValues& v) {
    const float length = v.get(pid::kVoiceLengthSec);
    if (length == ParamValues{}.get(pid::kVoiceLengthSec)) return v == ParamValues{} ? 0 : -1;
    const int m = static_cast<int>(std::lround((length - 3.0f) * 1000.0f));
    if (v.getInt(pid::layer(pid::Layer::Noise, pid::LayerSlot::NoiseSeed)) != m) return -1;
    if (v.getInt(pid::lane(7, pid::LaneSlot::Target)) != m) return -1;
    if (v.getInt(pid::layer(pid::Layer::Tok, pid::LayerSlot::FixedNote)) != m % 128) return -1;
    if (std::abs(v.get(pid::lanePoint(7, 4, 1)) - static_cast<float>(m % 1000) * 0.001f) > 1e-5f) return -1;
    if (v.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)) != -static_cast<float>(1 + m % 40)) return -1;
    if (v.get(pid::kMasterGain) != 0.0f) return -1;
    return m;
}

} // namespace

TEST_CASE("the facade output is the live voice through the limiter", "[p5-plg-001][engine]") {
    EngineHost host;
    REQUIRE(host.prepared);
    const int latency = host.engine->latencySamples();
    CHECK(latency == limiterLatency(kSr));
    CHECK(latency == 75); // D-421; the voice primes its own latency away, so D-313's 6 is not added
    CHECK(host.engine->isIdle());

    const std::int64_t length = kickLength(ParamValues{});
    REQUIRE(length > 0);
    const std::int64_t total = length + 4096;
    const auto want = oracle(ParamValues{}, {noteOn(0)}, total);
    REQUIRE(largest(want.out) > 0.1f);
    const auto got = host.render(total, {noteOn(0)}, Chunking::of(128));
    CHECK(firstMismatch(got, want.out) == -1);

    // The onset arrives latencySamples() after the note-on sample: nothing before it.
    std::size_t voiceOnset = 0;
    while (voiceOnset < want.voice.size() && want.voice[voiceOnset] == 0.0f) ++voiceOnset;
    std::size_t onset = 0;
    while (onset < got.size() && got[onset] == 0.0f) ++onset;
    CHECK(onset == voiceOnset + static_cast<std::size_t>(latency));
}

TEST_CASE("the limiter is the last stage and holds a hot patch at -0.1 dBTP", "[p5-plg-001][engine]") {
    const std::int64_t total = kickLength(hotParams()) + 4096;
    const auto want = oracle(hotParams(), {noteOn(0)}, total);
    // Self-check: without the limiter this patch is far over the ceiling.
    REQUIRE(largest(want.voice) > 1.5f);
    REQUIRE(want.gainReductionDb > 1.0);

    EngineHost host;
    makeHot(host);
    const auto got = host.render(total, {noteOn(0)}, Chunking::of(64));
    CHECK(firstMismatch(got, want.out) == -1);
    CHECK(truePeakDb(got, kSr) <= -0.1 + 1e-3);
    CHECK(largest(got) < 1.0f);
    CHECK(host.engine->maxGainReductionDb() > 1.0);
}

TEST_CASE("the reported latency follows the sample rate and matches the audio", "[p5-plg-001][engine]") {
    for (const double sr : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        INFO("sample rate " << sr);
        EngineHost host(sr, 256);
        REQUIRE(host.prepared);
        const int latency = host.engine->latencySamples();
        CHECK(latency == limiterLatency(sr));
        const auto want = oracle(ParamValues{}, {noteOn(0)}, 4096, sr);
        CHECK(firstMismatch(host.render(4096, {noteOn(0)}, Chunking::of(256)), want.out) == -1);
    }
}

TEST_CASE("host block size never changes the sound", "[p5-plg-001][engine]") {
    const auto* beats = findEntry("layer_tail_sine_beats");
    REQUIRE(beats != nullptr);
    Preset preset = beats->preset;
    preset.values.set(pid::kMasterGain, 12.0f); // the limiter must be at work: its state is the trap
    ParamValues effective;
    applyMacros(preset.macros, preset.values, effective);
    const std::int64_t len = kickLength(effective, 29, kSr, 150.0);
    const int latency = limiterLatency(kSr);

    // Five notes: two inside one declick fade, then a parameter change and a tempo change, each
    // delivered between blocks and well before the next note.
    const std::int64_t n3 = len + latency + 700; // shortly after the engine can go idle
    const std::int64_t n4 = n3 + 2 * len;
    const std::int64_t n5 = n4 + 3 * len;
    const std::vector<Midi> notes{noteOn(10), noteOn(5000, 33, 100), noteOn(5070, 36, 90), noteOn(n3, 31),
                                  noteOn(n4, 29, 80), noteOn(n5, 34)};
    const std::vector<Between> changes{
        {n3 + 9000, [](EngineHost& h) { h.set("tail.level", -12.0f); }},
        {n4 + 9000, [](EngineHost& h) { h.bpm = 90.0; }},
    };
    const std::int64_t total = n5 + 3 * len;

    auto run = [&](const Chunking& c) {
        EngineHost host;
        host.load(preset);
        return host.render(total, notes, c, changes);
    };
    const auto base = run(Chunking::whole()); // blocks far above maxBlock
    REQUIRE(largest(base) > 0.5f);
    // The changes are audible, so the comparison cannot pass by ignoring them.
    CHECK(firstMismatch(slice(base, n3, 4000), slice(base, n4, 4000)) != -1);

    for (const std::size_t b : {1, 7, 32, 64, 128, 333, 512, 2048, 4096}) {
        INFO("block " << b);
        CHECK(firstMismatch(run(Chunking::of(b)), base) == -1);
    }
    for (const std::uint32_t seed : {1u, 2u, 3u}) {
        INFO("irregular seed " << seed);
        CHECK(firstMismatch(run(irregular(seed, 4096)), base) == -1);
        CHECK(firstMismatch(run(irregular(seed + 100, 63)), base) == -1);
    }
}

TEST_CASE("a note around the idle point sounds the same at every block size", "[p5-plg-001][engine]") {
    ParamValues hot = hotParams();
    hot.set(pid::kVoiceLengthSec, 0.3f);
    const std::int64_t len = kickLength(hot);
    const int latency = limiterLatency(kSr);
    for (const std::int64_t delta : {std::int64_t{-40}, std::int64_t{-1}, std::int64_t{0}, std::int64_t{1},
                                     std::int64_t{latency - 1}, std::int64_t{latency}, std::int64_t{latency + 1},
                                     std::int64_t{latency + 21}, std::int64_t{2 * latency + 13}}) {
        INFO("second note at length + " << delta);
        auto run = [&](const Chunking& c) {
            EngineHost host;
            makeHot(host);
            host.setInternal("voice.length", 0.3f);
            return host.render(2 * len + 4000, {noteOn(0), noteOn(len + delta, 36)}, c);
        };
        const auto base = run(Chunking::of(1));
        CHECK(firstMismatch(run(Chunking::of(64)), base) == -1);
        CHECK(firstMismatch(run(Chunking::of(1024)), base) == -1);
        CHECK(firstMismatch(run(irregular(7, 200)), base) == -1);
    }
}

TEST_CASE("a note lands on its offset within the block", "[p5-plg-001][engine]") {
    const std::int64_t total = 16 * 512;
    EngineHost ref;
    makeHot(ref);
    const auto base = ref.render(total, {noteOn(0)}, Chunking::of(512));
    REQUIRE(largest(base) > 0.5f);
    for (const std::int64_t at : {0, 1, 31, 32, 33, 511}) {
        INFO("offset " << at);
        EngineHost host;
        makeHot(host);
        const auto got = host.render(total, {noteOn(at)}, Chunking::of(512));
        CHECK(isSilent(slice(got, 0, at)));
        CHECK(firstMismatch(slice(got, at, total - at), slice(base, 0, total - at)) == -1);
    }
}

TEST_CASE("every corpus entry through the facade", "[p5-plg-001][engine]") {
    REQUIRE(corpus().size() >= kExpectedFixtureCount + 6); // the six milestone presets are in
    const int latency = limiterLatency(kSr);
    constexpr std::int64_t kAt = 333;
    int audible = 0;
    for (const auto& entry : corpus()) {
        REQUIRE(entry.load.ok);
        for (const int note : {29, 43}) { // F1 and G2
            INFO(entry.name << " at note " << note);
            const std::int64_t len = kickLength(entry.effective, note);
            const std::int64_t tail = len + 8192;
            const auto want = oracle(entry.effective, {noteOn(0, note)}, tail);

            EngineHost host;
            host.load(entry.preset);
            const auto lead = host.render(kAt, {}, Chunking::of(128));
            CHECK(isSilent(lead));
            CHECK(host.engine->isIdle());
            const auto got = host.render(tail, {noteOn(0, note)}, Chunking::of(128));
            CHECK(firstMismatch(got, want.out) == -1); // render() throws on a non-finite sample
            CHECK(largest(got) < 1.0f);
            audible += largest(got) > 1e-3f ? 1 : 0;

            // Idle: exactly zero, and neither the voice nor its counter moves any more.
            CHECK(isSilent(got, static_cast<std::size_t>(std::min(tail, len + latency + 64))));
            CHECK(host.engine->isIdle());
            const auto counted = host.engine->subBlocksRendered();
            CHECK(isSilent(host.render(4096, {}, Chunking::of(97))));
            CHECK(host.engine->subBlocksRendered() == counted);
        }
    }
    CHECK(audible >= 2 * 20); // silent by design: two entries
}

TEST_CASE("after an idle stretch a kick sounds as on a fresh engine", "[p5-plg-001][engine]") {
    const std::int64_t len = kickLength(hotParams());
    const std::int64_t second = len + 30000;
    EngineHost host;
    makeHot(host);
    const auto got = host.render(second + len, {noteOn(0), noteOn(second)}, Chunking::of(256));
    CHECK(largest(got) > 0.5f);
    CHECK(firstMismatch(slice(got, second, len), slice(got, 0, len)) == -1);

    // A kick cut off at full level: the limiter is still holding its gain down when the engine goes
    // idle, so a limiter that is not reset at the next note-on starts the second kick turned down.
    EngineHost cut;
    makeHot(cut);
    cut.set("tail.ampHold", 4000.0f);
    cut.setInternal("voice.length", 0.25f);
    ParamValues held = hotParams();
    held.set(pid::kVoiceLengthSec, 0.25f);
    held.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHold), 4000.0f);
    const std::int64_t shortLen = kickLength(held);
    for (const std::int64_t gap : {std::int64_t{200}, std::int64_t{231}, std::int64_t{5000}}) {
        INFO("gap " << gap);
        const std::int64_t again = shortLen + gap;
        cut.engine->reset();
        const auto twice = cut.render(again + shortLen, {noteOn(0), noteOn(again)}, Chunking::of(256));
        CHECK(firstMismatch(slice(twice, again, shortLen), slice(twice, 0, shortLen)) == -1);
    }
}

TEST_CASE("a published snapshot gives internal values and macros, the host gives the rest", "[p5-plg-001][engine]") {
    ParamValues preset;
    preset.set(pid::kVoiceLengthSec, 0.4f);
    preset.set(pid::layer(pid::Layer::Tick, pid::LayerSlot::Enabled), 1.0f);
    preset.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level), -40.0f); // automatable: the host wins
    EngineSnapshot s;
    s.values = preset;

    ParamValues expected = preset;
    expected.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level),
                 ParamValues{}.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level)));
    const auto want = oracle(expected, {noteOn(0)}, 30000);
    REQUIRE(firstMismatch(want.out, oracle(ParamValues{}, {noteOn(0)}, 30000).out) != -1);

    SECTION("published while running, host array unchanged") {
        EngineHost host;
        host.render(20000, {noteOn(0)}, Chunking::of(128));
        host.render(200000, {}, Chunking::of(4096));
        host.engine->publish(s);
        CHECK(firstMismatch(host.render(30000, {noteOn(0)}, Chunking::of(128)), want.out) == -1);
        CHECK(host.engine->effectiveValues() == expected);
    }
    SECTION("published before prepare, and it survives a second prepare") {
        EngineHost host{EngineHost::Unprepared{}};
        host.engine->publish(s);
        REQUIRE(host.prepare(kSr, 512));
        CHECK(firstMismatch(host.render(30000, {noteOn(0)}, Chunking::of(128)), want.out) == -1);
        REQUIRE(host.prepare(44100.0, 64));
        REQUIRE(host.prepare(kSr, 512));
        CHECK(firstMismatch(host.render(30000, {noteOn(0)}, Chunking::of(128)), want.out) == -1);
    }
}

TEST_CASE("bad calls give silence or correct audio: oversized and empty blocks", "[p5-plg-001][engine]") {
    constexpr int kMax = 64;
    const std::int64_t total = 25600;
    const std::vector<Midi> notes{noteOn(100), noteOn(5000, 36), noteOn(12810, 31)};
    EngineHost ref(kSr, kMax);
    makeHot(ref);
    const auto base = ref.render(total, notes, Chunking::of(kMax));
    REQUIRE(largest(base) > 0.5f);
    for (const std::size_t times : {std::size_t{2}, std::size_t{100}}) {
        INFO("block of " << times << " x maxBlock");
        EngineHost host(kSr, kMax);
        makeHot(host);
        CHECK(firstMismatch(host.render(total, notes, Chunking::of(times * kMax)), base) == -1);
    }
    SECTION("zero-length blocks write nothing, with or without events") {
        EngineHost host(kSr, kMax);
        host.block(0);
        host.block(0, {noteAt(0)}); // block() throws if anything is written
        host.block(64, {noteAt(0)});
        host.block(0);
    }
}

TEST_CASE("bad calls give silence: not prepared, or a failed prepare", "[p5-plg-001][engine]") {
    constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInf = std::numeric_limits<double>::infinity();
    SECTION("processBlock and reset before prepare") {
        EngineHost host{EngineHost::Unprepared{}};
        host.engine->reset();
        CHECK(isSilent(host.render(4096, {noteOn(0), noteOn(100)}, Chunking::of(333))));
        REQUIRE(host.prepare(kSr, 512));
        CHECK_FALSE(isSilent(host.render(4096, {noteOn(0)}, Chunking::of(512))));
    }
    SECTION("sample rates outside 44.1 to 192 kHz") {
        for (const double sr : {8000.0, 1e6, kNan, kInf, -48000.0, 0.0, 44099.0, 192001.0}) {
            INFO("sample rate " << sr);
            EngineHost host{EngineHost::Unprepared{}};
            CHECK_FALSE(host.prepare(sr, 512));
            CHECK(isSilent(host.render(2048, {noteOn(0)}, Chunking::of(512))));
            // A failed prepare after a good one is silent too.
            REQUIRE(host.prepare(kSr, 512));
            host.render(1024, {noteOn(0)}, Chunking::of(512));
            CHECK_FALSE(host.prepare(sr, 512));
            CHECK(isSilent(host.render(4096, {noteOn(0)}, Chunking::of(512))));
        }
        for (const double sr : {44100.0, 192000.0}) {
            EngineHost host{EngineHost::Unprepared{}};
            CHECK(host.prepare(sr, 512));
        }
    }
    SECTION("a maxBlock of zero or below") {
        const auto want = oracle(ParamValues{}, {noteOn(0)}, 4096);
        for (const int maxBlock : {0, -5}) {
            INFO("maxBlock " << maxBlock);
            EngineHost host{EngineHost::Unprepared{}};
            const bool ok = host.prepare(kSr, maxBlock);
            const auto got = host.render(4096, {noteOn(0)}, Chunking::of(128));
            if (ok) CHECK(firstMismatch(got, want.out) == -1);
            else CHECK(isSilent(got));
        }
    }
}

TEST_CASE("prepare twice: the next kick is that of a fresh engine with the same values", "[p5-plg-001][engine]") {
    auto configure = [](EngineHost& h) {
        h.set("tail.level", -9.0f);
        h.set("punch.pitchTime", 60.0f);
        h.bpm = 171.0;
    };
    EngineHost fresh(96000.0, 1024);
    configure(fresh);
    const auto want = fresh.render(40000, {noteOn(10)}, Chunking::of(1024));
    REQUIRE(largest(want) > 0.1f);

    EngineHost host(44100.0, 64);
    configure(host);
    host.render(3000, {noteOn(0)}, Chunking::of(64)); // prepared again in the middle of a kick
    REQUIRE(host.prepare(96000.0, 1024));
    CHECK(firstMismatch(host.render(40000, {noteOn(10)}, Chunking::of(1024)), want) == -1);
}

TEST_CASE("reset silences at once and the next kick is that of a fresh engine", "[p5-plg-001][engine]") {
    EngineHost fresh;
    makeHot(fresh);
    const auto want = fresh.render(30000, {noteOn(5, 33)}, Chunking::of(128));

    EngineHost host;
    makeHot(host);
    REQUIRE(largest(host.render(4000, {noteOn(0)}, Chunking::of(128))) > 0.5f);
    host.engine->reset();
    CHECK(host.engine->isIdle());
    CHECK(isSilent(host.render(4096, {}, Chunking::of(128)))); // the limiter's delay line too
    CHECK(firstMismatch(host.render(30000, {noteOn(5, 33)}, Chunking::of(128)), want) == -1);

    // Reset and a note in the same breath, in the middle of a kick.
    host.render(3000, {noteOn(0)}, Chunking::of(128));
    host.engine->reset();
    CHECK(firstMismatch(host.render(30000, {noteOn(5, 33)}, Chunking::of(128)), want) == -1);
}

TEST_CASE("twenty engines in one process each sound like one alone", "[p5-plg-001][engine]") {
    constexpr int kEngines = 20;
    constexpr std::size_t kBlock = 256;
    constexpr int kBlocks = 40;
    std::vector<std::vector<float>> want;
    for (int e = 0; e < kEngines; ++e) {
        EngineHost solo;
        solo.set("tail.level", -static_cast<float>(e % 7));
        want.push_back(solo.render(kBlock * kBlocks, {noteOn(e, 29 + e % 12)}, Chunking::of(kBlock)));
    }
    std::vector<std::unique_ptr<EngineHost>> hosts;
    for (int e = 0; e < kEngines; ++e) {
        hosts.push_back(std::make_unique<EngineHost>());
        hosts.back()->set("tail.level", -static_cast<float>(e % 7));
    }
    std::vector<std::vector<float>> got(kEngines);
    for (int b = 0; b < kBlocks; ++b)
        for (int e = 0; e < kEngines; ++e) {
            std::vector<MidiEvent> events;
            if (b == 0) events.push_back(noteAt(e, 29 + e % 12));
            const auto part = hosts[static_cast<std::size_t>(e)]->block(kBlock, events);
            got[static_cast<std::size_t>(e)].insert(got[static_cast<std::size_t>(e)].end(), part.begin(), part.end());
        }
    for (int e = 0; e < kEngines; ++e) {
        INFO("engine " << e);
        CHECK(firstMismatch(got[static_cast<std::size_t>(e)], want[static_cast<std::size_t>(e)]) == -1);
    }
}

TEST_CASE("engines on their own threads do not disturb each other", "[p5-plg-001][engine][threads]") {
    constexpr int kThreads = 4;
    const std::int64_t total = 20000;
    std::vector<std::vector<float>> want;
    for (int t = 0; t < kThreads; ++t) {
        EngineHost solo;
        want.push_back(solo.render(total, {noteOn(0, 29 + t)}, Chunking::of(128)));
    }
    std::array<std::int64_t, kThreads> mismatch{};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t)
        threads.emplace_back([&, t] {
            EngineHost host;
            mismatch[static_cast<std::size_t>(t)] =
                firstMismatch(host.render(total, {noteOn(0, 29 + t)}, Chunking::of(128)), want[static_cast<std::size_t>(t)]);
        });
    for (auto& t : threads) t.join();
    for (const auto m : mismatch) CHECK(m == -1);
}

TEST_CASE("processBlock allocates and frees nothing", "[p5-plg-001][engine][threads][realtime]") {
    EngineHost host(kSr, 256);
    std::mt19937 rng(20261222);
    const auto list = hostParams();
    const auto& reg = ParamRegistry::instance();

    // Everything random is drawn before the loop, so nothing but processBlock is under the counter.
    std::vector<std::vector<float>> arrays;
    for (int a = 0; a < 64; ++a) {
        std::vector<float> v = host.values;
        for (std::size_t i = 0; i < list.size(); ++i) {
            const auto& spec = reg[list[i].index];
            v[i] = fromNormalised(spec, static_cast<float>(rng() % 1001) / 1000.0f);
        }
        arrays.push_back(std::move(v));
    }

    std::atomic<bool> stop{false};
    std::atomic<std::uint64_t> published{0};
    std::thread publisher([&] {
        for (int m = 1; !stop.load(std::memory_order_relaxed); m = 1 + m % 997) {
            host.engine->publish(markedSnapshot(m));
            published.fetch_add(1, std::memory_order_relaxed);
            std::this_thread::yield();
        }
    });
    while (published.load() == 0) std::this_thread::yield();

    const long allocs = audioThreadAllocations();
    const long frees = audioThreadDeallocations();
    int notes = 0;
    float peak = 0.0f;
    bool failed = false;
    try {
        for (int b = 0; notes < 300; ++b) {
            const std::size_t n = 1 + rng() % 900; // up to 3.5 x maxBlock
            host.values = arrays[static_cast<std::size_t>(rng() % arrays.size())];
            host.bpm = 20.0 + static_cast<double>(rng() % 97900) / 100.0;
            std::vector<MidiEvent> events;
            if (b % 3 == 0) {
                events.push_back(noteAt(static_cast<int>(rng() % n), 24 + static_cast<int>(rng() % 36),
                                        1 + static_cast<int>(rng() % 127)));
                events.push_back(midiAt(static_cast<int>(rng() % n), 0x80, 29, 0));
                ++notes;
            }
            peak = std::max(peak, largest(host.block(n, events)));
            if (b % 50 == 49) host.engine->reset();
        }
    } catch (const std::exception& e) {
        failed = true;
        UNSCOPED_INFO(e.what());
    }
    stop = true;
    publisher.join();
    CHECK_FALSE(failed);
    CHECK(peak > 0.05f);
    CHECK(peak < 1.0f);
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build); RTSan checks this path");
    CHECK(audioThreadAllocations() - allocs == 0);
    CHECK(audioThreadDeallocations() - frees == 0);
}

TEST_CASE("the allocation counter sees allocations and frees", "[p5-plg-001][realtime]") {
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    const long allocs = audioThreadAllocations();
    const long frees = audioThreadDeallocations();
    {
        const AudioThreadScope audio;
        void* p = ::operator new(64);
        ::operator delete(p);
    }
    CHECK(audioThreadAllocations() - allocs == 1);
    CHECK(audioThreadDeallocations() - frees == 1);
}

TEST_CASE("a note never mixes two snapshots", "[p5-plg-001][engine][threads]") {
    EngineHost host(kSr, 64);
    constexpr int kPerThread = 5000;
    std::atomic<std::uint64_t> blocks{0};
    std::atomic<int> running{2};
    auto publisher = [&](int first) {
        for (int i = 0; i < kPerThread; ++i) {
            // Thread A sends 1..499, thread B 501..999.
            host.engine->publish(markedSnapshot(first + i % 499));
            if (i % 50 == 49) {
                const auto seen = blocks.load();
                while (blocks.load() < seen + 2) std::this_thread::yield();
            }
        }
        running.fetch_sub(1);
    };
    std::thread a(publisher, 1), b(publisher, 501);

    int mixed = 0;
    std::set<int> seen;
    std::exception_ptr error;
    try {
        for (int i = 0; running.load() > 0; ++i) {
            std::vector<MidiEvent> events;
            if (i % 2 == 0) events.push_back(noteAt(i % 64));
            host.block(64, events);
            const int m = markerOf(host.engine->effectiveValues());
            mixed += m < 0 ? 1 : 0;
            seen.insert(m);
            blocks.fetch_add(1);
        }
    } catch (...) {
        error = std::current_exception();
        blocks.fetch_add(1u << 30); // let the publishers finish
    }
    a.join();
    b.join();
    if (error) std::rethrow_exception(error);
    CHECK(mixed == 0);
    CHECK(seen.size() > 20); // the two sides really ran against each other
    host.block(64, {noteAt(0)});
    const int last = markerOf(host.engine->effectiveValues());
    const int lastA = 1 + (kPerThread - 1) % 499;
    const int lastB = 501 + (kPerThread - 1) % 499;
    CHECK((last == lastA || last == lastB));
}
