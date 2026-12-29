// The real-time rules on the whole facade (docs/contracts/P4-CI-001.md rows 1 and 5). Under RTSan every
// block here is checked for allocations, locks and system calls, because KickEngine::processBlock() is
// KM_REALTIME; in a KM_ALLOC_GUARD build an allocation aborts; elsewhere the counter must stay at zero.

#include "EngineHost.h"
#include "PresetCorpus.h"

#include "engine/AudioThreadGuard.h"
#include "engine/InstanceRenderThread.h"
#include "engine/RenderCache.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderPool.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace std::chrono_literals;

namespace {

/// Who renders: the thread of one instance, or a pool as the plugin has it (P4-CCH-008).
enum class Worker { InstanceThread, Pool };

/// The real worker; it only remembers whom it serves.
class KnownClient final : public RenderExecutor {
public:
    explicit KnownClient(Worker which) {
        if (which == Worker::Pool) worker_ = std::make_unique<PooledExecutor>();
        else worker_ = std::make_unique<InstanceRenderThread>();
    }
    bool start(RenderClient& c) noexcept override {
        client = &c;
        return worker_->start(c);
    }
    void stop(RenderClient& c) noexcept override { worker_->stop(c); }
    RenderClient* client = nullptr;

private:
    std::unique_ptr<RenderExecutor> worker_;
};

/// Keys that are no note's.
RenderKey fillerKey(std::uint64_t n) {
    RenderKey key;
    key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
    key.data[0] = -1;
    key.data[1] = static_cast<std::int64_t>(n);
    key.hash = 0x9E3779B97F4A7C15ull * (n + 1);
    return key;
}

constexpr std::size_t kFillers = 255;

/// Leaves room for about 1 MiB, so that every few renders evict something. Between blocks.
void fillCache(RenderCache& cache) {
    const std::size_t each = (cache.capBytes() - (std::size_t{1} << 20)) / kFillers;
    const std::size_t frames = (each - CachedRender::bytesFor(0, 1)) / sizeof(float);
    RetiredList retired;
    for (std::size_t i = 0; i < kFillers; ++i) {
        CachedRender* e = CachedRender::create(fillerKey(i), frames, 1);
        REQUIRE(e != nullptr);
        cache.insert(e, retired);
        while (CachedRender* r = retired.popFront()) CachedRender::destroy(r);
    }
}

struct Totals {
    std::uint64_t hits = 0, misses = 0, evicted = 0;
    long allocations = 0, frees = 0;
};

/// 3000 blocks of a host that changes something at every one of them.
void play(const CorpusEntry& entry, int maxBlock, Totals& totals, Worker which = Worker::InstanceThread) {
    INFO(entry.name << " in blocks of " << maxBlock);
    KnownClient worker(which);
    EngineHost host(48000.0, maxBlock, &worker);
    REQUIRE(host.prepared);
    host.load(entry.preset);
    REQUIRE(worker.client != nullptr);
    fillCache(worker.client->cache());

    const auto seedIndex = ParamRegistry::instance().indexOf(std::string_view("noise.seed"));
    REQUIRE(seedIndex.has_value());
    std::atomic<bool> stop{false};
    std::thread publisher([&, snapshot = host.snapshot, seed = *seedIndex]() mutable {
        for (int i = 0; !stop; ++i) {
            snapshot.values.setAt(seed, static_cast<float>(i / 200 % 3));
            host.engine->publish(snapshot);
            std::this_thread::sleep_for(500us);
        }
    });

    const long allocations = audioThreadAllocations(), frees = audioThreadDeallocations();
    const std::size_t gain = hostSlot("master.gain"), level = hostSlot("tail.level");
    const float gainWas = host.values[gain], levelWas = host.values[level];
    std::mt19937 random(static_cast<std::uint32_t>(maxBlock));
    std::string failure;
    try {
        for (int b = 0; b < 3000; ++b) {
            const int phase = b / 250 % 4;
            // Phases 0 and 1: few states, so that renders arrive and are played. 2 and 3: a new state every block.
            host.values[gain] = gainWas + (b % 2 == 0 ? 0.0f : -0.5f);
            host.values[level] = phase < 2 ? levelWas : -static_cast<float>(random() % 200) * 0.1f;
            host.bpm = phase < 2 ? 150.0 + static_cast<double>(b % 2) * 1e-9 : 60.0 + static_cast<double>(random() % 2000) * 0.1;
            std::size_t n = static_cast<std::size_t>(maxBlock);
            if (b % 97 == 0) n *= 2;
            if (b % 89 == 0) n = 0;
            std::vector<MidiEvent> events;
            const auto offset = [&] { return n == 0 ? 0 : static_cast<int>(random() % n); };
            if (phase == 3) // a storm: up to 300 notes in one block
                for (int i = 0; i < (b % 50 == 0 ? 300 : 3); ++i) events.push_back(noteAt(offset(), 24 + static_cast<int>(random() % 40)));
            else if (b % 12 == 0) events.push_back(noteAt(offset(), 29 + b / 12 % 6));
            events.push_back(midiAt(offset(), 0x80, 29, 0));
            (void)host.block(n, events);
            if (b % 500 == 499) host.engine->reset();
            if (phase < 2 && b % 8 == 0) std::this_thread::sleep_for(1ms); // the worker gets a turn
        }
    } catch (const std::exception& e) {
        failure = e.what();
    }
    stop = true;
    publisher.join();
    CHECK(failure == "");
    totals.allocations += audioThreadAllocations() - allocations;
    totals.frees += audioThreadDeallocations() - frees;
    totals.hits += host.engine->cacheHits();
    totals.misses += host.engine->cacheMisses();
    for (std::size_t i = 0; i < kFillers; ++i)
        if (worker.client->cache().find(fillerKey(i)) == nullptr) ++totals.evicted;
}

/// Every bundled preset and two heavy fixtures.
void playAll(int maxBlock, Worker which = Worker::InstanceThread) {
    Totals totals;
    int entries = 0;
    for (const CorpusEntry& entry : corpus()) {
        if (entry.fixture && entry.name != "effects_all_on" && entry.name != "heavy_drive_chain") continue;
        ++entries;
        play(entry, maxBlock, totals, which);
    }
    CHECK(entries >= 8); // six bundled presets and two fixtures
    INFO(totals.hits << " hits, " << totals.misses << " misses, " << totals.evicted << " evictions");
    CHECK(totals.hits > 50u);
    CHECK(totals.misses > 500u);
    CHECK(totals.evicted > 0u);
    // Under a sanitizer nothing is counted; RTSan has ended the process by now if a block broke a rule
    // (rtsan.selftest.engine: it does see the built engine).
    CHECK(totals.allocations == 0);
    CHECK(totals.frees == 0);
}

/// Eight lanes on the entry (P4-ENG-003): four layer levels and the four shaper output gains, lifting and
/// lowering, half of them in beats, one with its breakpoints out of order.
CorpusEntry withLevelLanes(CorpusEntry entry) {
    ParamValues& v = entry.preset.values;
    static constexpr pid::Layer kLayers[] = {pid::Layer::Tok, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Noise};
    static constexpr float kValues[] = {0.0f, 1.0f, 0.3f, 0.8f, 0.1f};
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        const ParamId target =
            i < 4 ? pid::layer(kLayers[i], pid::LayerSlot::Level) : pid::shaper(i - 4, pid::ShaperSlot::OutGain);
        v.set(pid::lane(i, pid::LaneSlot::Enabled), 1.0f);
        v.set(pid::lane(i, pid::LaneSlot::Target), static_cast<float>(target));
        v.set(pid::lane(i, pid::LaneSlot::Depth), i % 3 == 0 ? 0.1f : -0.4f);
        v.set(pid::lane(i, pid::LaneSlot::SyncMode), static_cast<float>(i % 2));
        v.set(pid::lane(i, pid::LaneSlot::LengthMs), 250.0f);
        v.set(pid::lane(i, pid::LaneSlot::LengthBeats), 1.0f);
        v.set(pid::lane(i, pid::LaneSlot::PointCount), static_cast<float>(pid::kMaxLanePoints));
        for (std::uint32_t p = 0; p < pid::kMaxLanePoints; ++p) {
            v.set(pid::lanePoint(i, p, 0), i == 5 && p == 2 ? 0.1f : 0.25f * static_cast<float>(p));
            v.set(pid::lanePoint(i, p, 1), kValues[p]);
            v.set(pid::lanePoint(i, p, 2), 0.3f);
        }
    }
    entry.name += " with level lanes";
    return entry;
}

/// The entry with eight macros of eight mappings that add (P5-PAR-006), on the two parameters play()
/// automates and on two others, the knobs half way.
CorpusEntry withAddingMacros(CorpusEntry entry) {
    static constexpr const char* kKeys[] = {"master.gain", "tail.level", "punch.fine", "busClip.drive"};
    const auto& registry = ParamRegistry::instance();
    entry.preset.macros = MacroSet{};
    for (std::uint32_t m = 0; m < kMaxMacros; ++m) {
        Macro knob("Adds");
        for (std::size_t t = 0; t < kMaxMacroTargets; ++t) {
            MacroTarget target;
            target.param = registry[*registry.indexOf(std::string_view(kKeys[t % 4]))].id;
            target.from = 0.0f;
            target.to = t < 4 ? 0.5f : -0.25f;
            target.mode = MacroMode::Add;
            REQUIRE(knob.addTarget(target));
        }
        REQUIRE(entry.preset.macros.add(knob));
        entry.preset.values.set(pid::macro(m), 0.5f);
    }
    entry.name += " with adding macros";
    return entry;
}

/// One kick of the live voice, 0.4 s.
std::vector<float> oneKick(const CorpusEntry& entry) {
    EngineHost host(48000.0, 64);
    REQUIRE(host.prepared);
    host.load(entry.preset);
    std::vector<float> out;
    for (int b = 0; b < 300; ++b) {
        std::vector<MidiEvent> events;
        if (b == 0) events.push_back(noteAt(0));
        const auto block = host.block(64, events);
        out.insert(out.end(), block.begin(), block.end());
    }
    return out;
}

/// The heavy fixture (four shaper groups, one on the bus) and a bundled preset, with moving lanes.
void playLanes(int maxBlock) {
    Totals totals;
    int entries = 0;
    for (const CorpusEntry& entry : corpus()) {
        if (entry.name != "heavy_drive_chain" && entry.name != "effects_all_on" && entry.name != "uptempo_01") continue;
        ++entries;
        const CorpusEntry moving = withLevelLanes(entry);
        INFO(moving.name);
        CHECK(oneKick(moving) != oneKick(entry)); // the lanes do run
        if (entry.name == "heavy_drive_chain") {
            // The layer lanes alone would pass the line above. Each output gain by itself: a group that the
            // layout rule rejects, or that the graph skips, would not move the kick.
            const std::vector<float> still = oneKick(entry);
            CorpusEntry outputs = moving;
            for (std::uint32_t i = 0; i < 4; ++i) outputs.preset.values.set(pid::lane(i, pid::LaneSlot::Enabled), 0.0f);
            CHECK(oneKick(outputs) != still);
            for (std::uint32_t group = 0; group < pid::kNumShaperGroups; ++group) {
                CorpusEntry one = outputs;
                for (std::uint32_t i = 4; i < pid::kNumLanes; ++i)
                    if (i != 4 + group) one.preset.values.set(pid::lane(i, pid::LaneSlot::Enabled), 0.0f);
                INFO("only the output gain of group " << group);
                CHECK(oneKick(one) != still);
            }
        }
        play(moving, maxBlock, totals);
    }
    CHECK(entries == 3);
    INFO(totals.hits << " hits, " << totals.misses << " misses");
    CHECK(totals.hits > 10u);
    CHECK(totals.misses > 100u);
    CHECK(totals.allocations == 0);
    CHECK(totals.frees == 0);
}

} // namespace

TEST_CASE("the host simulator keeps the real-time rules: blocks of 64", "[p4-ci-001][engine][threads][realtime]") {
    playAll(64);
}
TEST_CASE("the host simulator keeps the real-time rules: blocks of 128", "[p4-ci-001][engine][threads][realtime]") {
    playAll(128);
}

TEST_CASE("the host simulator keeps the real-time rules: on the render pool",
          "[p4-ci-001][p4-cch-008][engine][threads][realtime]") {
    playAll(64, Worker::Pool);
    playAll(128, Worker::Pool);
}

TEST_CASE("the host simulator keeps the real-time rules: level lanes", "[p4-ci-001][p4-eng-003][engine][threads][realtime]") {
    playLanes(64);
    playLanes(128);
}

TEST_CASE("the host simulator keeps the real-time rules: macros that add",
          "[p4-ci-001][p5-par-006][engine][threads][realtime]") {
    Totals totals;
    const CorpusEntry* base = findEntry("heavy_drive_chain");
    REQUIRE(base != nullptr);
    const CorpusEntry adds = withAddingMacros(*base);
    CorpusEntry none = adds;
    none.preset.macros = MacroSet{};
    CHECK(oneKick(adds) != oneKick(none)); // the mappings are heard
    play(adds, 64, totals);
    play(adds, 128, totals);
    INFO(totals.hits << " hits, " << totals.misses << " misses");
    CHECK(totals.misses > 100u);
    CHECK(totals.allocations == 0);
    CHECK(totals.frees == 0);
}

TEST_CASE("the counter of this program sees the C allocator", "[p4-ci-001][realtime]") {
#if defined(__GLIBC__)
    if (!allocCounterActive()) SKIP("allocation counter compiled out under this sanitizer");
    const long allocations = audioThreadAllocations(), frees = audioThreadDeallocations();
    void* volatile p = nullptr;
    {
        const AudioThreadScope audio;
        p = std::malloc(8);
        p = std::realloc(p, 4096);
        std::free(p);
        p = std::calloc(2, 8);
        std::free(p);
        p = std::aligned_alloc(64, 64);
        std::free(p);
        p = ::operator new(8); // once, not twice
        ::operator delete(p);
    }
    CHECK(audioThreadAllocations() - allocations == 5);
    CHECK(audioThreadDeallocations() - frees == 4);
#else
    SKIP("only operator new and delete are counted here");
#endif
}

TEST_CASE("the facade marks its own audio calls", "[p4-ci-001][engine][realtime]") {
#if defined(KM_ALLOC_GUARD)
    KickEngine engine;
    REQUIRE(engine.prepare(48000.0, 64));
    const EngineHost values; // only its host array is used
    float out[64];
    const MidiEvent note = noteAt(0);
    for (int b = 0; b < 100; ++b) {
        const auto before = allocguard::scopesEntered();
        engine.processBlock(out, 64, values.values.data(), 150.0, &note, b % 10 == 0 ? 1u : 0u);
        REQUIRE(allocguard::scopesEntered() == before + 1);
        REQUIRE_FALSE(allocguard::onAudioThread());
    }
#else
    SKIP("needs a build with KM_ALLOC_GUARD");
#endif
}
