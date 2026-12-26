// P4-CCH-007 acceptance tests (docs/contracts/P4-CCH-007.md, D-420): the SPSC
// queue, the handoff of finished renders to the audio side and of retired ones
// back, and the per-instance render thread.
//
// Threading rules of this file: Catch2 macros run on the main thread only,
// never inside an AudioThreadScope that another thread could count, and never
// inside a KM_REALTIME lambda. Other threads record into atomics or into locals
// that are read after the join. Every wait has a deadline (TSan is 10 times
// slower or more), so a broken queue or worker ends the case with a failure
// instead of hanging it. Back-off (yield) always happens outside the
// KM_REALTIME lambda under test.
//
// "Created equals destroyed" is proved without hooks in the product code: by
// counting what a test worker made against what it destroyed plus what the
// cache still holds, by LeakSanitizer in the ASan job, and in plain glibc
// builds by the heap in use (large entries, so one leaked entry shows).

#include "AllocCounter.h"
#include "BenchGate.h"
#include "IdleBudget.h"
#include "TestUtils.h"
#include "ThreadCpuTime.h"
#include "dsp/Denormals.h"
#include "dsp/Realtime.h"
#include "engine/InstanceRenderThread.h"
#include "engine/RenderCache.h"
#include "engine/RenderExecutor.h"
#include "engine/RenderHandoff.h"
#include "engine/SpscQueue.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#if defined(__GLIBC__)
#include <malloc.h>
#endif
#if defined(__APPLE__)
#include <sys/event.h>
#include <unistd.h>
#endif

// The guard of the use-after-push case below: page protection and single-step traps. RealtimeSanitizer
// would report the handlers' system calls inside drain.
#if defined(__linux__) && defined(__x86_64__) && !defined(KM_RTSAN)
#define KM_TEST_PUBLISH_GUARD 1
#include <csignal>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#endif

namespace {

using km::engine::CachedRender;
using km::engine::InstanceRenderThread;
using km::engine::RenderCache;
using km::engine::RenderClient;
using km::engine::RenderHandoff;
using km::engine::RenderKey;
using km::engine::SpscQueue;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

// ---- compile-time part of row 5 ----------------------------------------------------------------

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

template <class T>
concept QueueAccepts = requires { typename SpscQueue<T>; };

struct NonTrivialCopy {
    int value = 0;
    NonTrivialCopy() = default;
    NonTrivialCopy(const NonTrivialCopy& other) : value(other.value) {}
    NonTrivialCopy& operator=(const NonTrivialCopy&) = default;
};

static_assert(QueueAccepts<std::uint64_t>);
static_assert(QueueAccepts<CachedRender*>);
static_assert(!QueueAccepts<std::string>);
static_assert(!QueueAccepts<std::unique_ptr<int>>);
static_assert(!QueueAccepts<std::vector<float>>);
static_assert(!QueueAccepts<NonTrivialCopy>);

// ---- waiting -----------------------------------------------------------------------------------

/// No progress for this long is a failure. Generous: progress takes
/// microseconds, TSan included.
constexpr auto kStall = std::chrono::seconds(30);

/// Back-off of a polling loop: spins a little, then yields. pause() is false
/// once nothing has moved (no reset()) for kStall. Allocates nothing.
class Backoff {
public:
    bool pause() noexcept {
        if (++tries_ < 64) return true;
        std::this_thread::yield();
        if ((tries_ & 255u) != 0) return true;
        const auto now = Clock::now();
        if (!armed_) {
            armed_ = true;
            since_ = now;
            return true;
        }
        return now - since_ < kStall;
    }
    void reset() noexcept {
        tries_ = 0;
        armed_ = false;
    }

private:
    std::uint32_t tries_ = 0;
    bool armed_ = false;
    Clock::time_point since_{};
};

template <class Predicate> bool waitUntil(Predicate done) {
    const auto start = Clock::now();
    while (!done()) {
        const auto waited = Clock::now() - start;
        if (waited > kStall) return false;
        if (waited < 5ms)
            std::this_thread::yield();
        else
            std::this_thread::sleep_for(1ms);
    }
    return true;
}

/// Short delay without the coarse sleep granularity of some platforms.
void spinFor(std::chrono::microseconds duration) {
    const auto end = Clock::now() + duration;
    while (Clock::now() < end) std::this_thread::yield();
}

// ---- entries -----------------------------------------------------------------------------------

std::uint64_t mix(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

/// A key that names the instance and the sequence number of its entry.
RenderKey tagKey(std::uint64_t instance, std::uint64_t sequence) noexcept {
    RenderKey key;
    key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
    key.data[0] = static_cast<std::int64_t>(instance);
    key.data[1] = static_cast<std::int64_t>(sequence);
    key.data[3] = 48'000'000; // sample rate word, mHz
    key.hash = mix(mix(instance) ^ sequence);
    return key;
}

/// Not real-time safe. The first two samples repeat the tag (frames at least
/// 2).
CachedRender* makeEntry(std::uint64_t instance, std::uint64_t sequence, std::size_t frames) noexcept {
    CachedRender* entry = CachedRender::create(tagKey(instance, sequence), frames, 1);
    if (entry != nullptr && frames >= 2) {
        entry->samples()[0] = static_cast<float>(instance);
        entry->samples()[1] = static_cast<float>(sequence);
    }
    return entry;
}

/// One entry through one handoff. Every case that uses a handoff runs this
/// first, so a missing implementation fails here at once and no thread is
/// started.
void requireHandoffWorks() {
    RenderHandoff handoff(2, 2);
    RenderCache cache;
    CachedRender* entry = makeEntry(999, 0, 16);
    REQUIRE(entry != nullptr);
    const bool delivered = handoff.tryDeliver(entry);
    if (!delivered) CachedRender::destroy(entry);
    REQUIRE(delivered);
    REQUIRE(handoff.drain(cache) == 1u);
    REQUIRE(cache.size() == 1u);
}

/// Bytes the C heap has in use. Only plain glibc builds: a sanitizer replaces
/// malloc, and there LeakSanitizer judges instead.
std::optional<long long> heapInUse() {
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 33)
    if (km::test::allocCounterActive()) {
        const auto info = ::mallinfo2();
        return static_cast<long long>(info.uordblks) + static_cast<long long>(info.hblkhd);
    }
#endif
#endif
    return std::nullopt;
}

/// Frames of the large entries of the leak checks: 256 KiB of samples each.
constexpr std::size_t kLargeFrames = std::size_t{1} << 16;
constexpr long long kLeakLimit = 128 * 1024; // half of one large entry

// ---- the worker side double --------------------------------------------------------------------

/// A RenderClient whose work callback is `job`. Set `job` before start() and
/// leave it alone.
class TestClient final : public RenderClient {
public:
    explicit TestClient(std::size_t capBytes = RenderCache::kDefaultCapBytes,
                        std::size_t finishedCapacity = RenderHandoff::kDefaultQueueCapacity,
                        std::size_t freeCapacity = RenderHandoff::kDefaultQueueCapacity)
        : handoff_(finishedCapacity, freeCapacity), cache_(capBytes) {}

    CachedRender* renderNext() noexcept override {
        if (inside.fetch_add(1) != 0) overlapped.store(true);
        const std::thread::id me = std::this_thread::get_id();
        std::thread::id expected{};
        if (!worker.compare_exchange_strong(expected, me) && expected != me) secondThread.store(true);
        if (!km::dsp::denormalsFlushed()) unflushed.fetch_add(1);
#if defined(_WIN32)
        priority.store(GetThreadPriority(GetCurrentThread()));
#endif
        calls.fetch_add(1);
        CachedRender* result = job ? job() : nullptr;
        inside.fetch_sub(1);
        return result;
    }
    RenderHandoff& handoff() noexcept override { return handoff_; }
    RenderCache& cache() noexcept override { return cache_; }

    /// A job that makes entries numbered from 0, `limit` of them.
    void produceNumbered(std::uint64_t instance, std::size_t frames, std::uint64_t limit) {
        job = [this, instance, frames, limit]() -> CachedRender* {
            const std::uint64_t next = produced.load();
            if (next >= limit) return nullptr;
            CachedRender* entry = makeEntry(instance, next, frames);
            if (entry != nullptr) produced.store(next + 1);
            return entry;
        };
    }

    std::function<CachedRender*()> job;
    std::atomic<std::uint64_t> calls{0};
    std::atomic<std::uint64_t> produced{0};
    std::atomic<int> inside{0};
    std::atomic<bool> overlapped{false};
    std::atomic<std::thread::id> worker{}; ///< reset between two starts
    std::atomic<bool> secondThread{false};
    std::atomic<std::uint64_t> unflushed{0};
#if defined(_WIN32)
    std::atomic<int> priority{THREAD_PRIORITY_NORMAL};
#endif

private:
    RenderHandoff handoff_;
    RenderCache cache_;
};

// ---- row 1 -------------------------------------------------------------------------------------

/// The capacity 1024 run of contract row 1: never reduced.
constexpr std::uint64_t kItems = 10'000'000;
/// Capacities 1 and 2 hand every item or two from one core to the other: ten million took 7.0 s and 3.3 s
/// on a quiet 4-core machine (0.4 s at capacity 1024), past the 5 s native budget of row 1. The fast suite
/// runs a million; the full count runs in the [slow] cases, which the TSan job runs too ([threads-long]).
constexpr std::uint64_t kSmallQueueItems = 1'000'000;

struct StreamResult {
    std::uint64_t received = 0;
    std::uint64_t wrong = 0;
    std::uint64_t firstWrong = 0;
    std::uint64_t sizeAboveCapacity = 0;
    bool stalled = false;
    bool extraItem = false;
    std::size_t sizeAtEnd = 0;
};

/// A producer thread pushes make(0) to make(items - 1); this thread pops and
/// checks each.
template <class T, class Make, class Check>
StreamResult stream(std::size_t capacity, std::uint64_t items, Make make, Check check) {
    SpscQueue<T> queue(capacity);
    StreamResult result;
    std::atomic<bool> abort{false};
    std::uint64_t producerAbove = 0; // read after the join

    std::thread producer([&] {
        Backoff backoff;
        std::uint64_t tries = 0;
        for (std::uint64_t i = 0; i < items; ++i) {
            const T item = make(i);
            while (!queue.tryPush(item)) {
                if ((++tries & 1023u) == 0 && queue.size() > queue.capacity()) ++producerAbove;
                if (abort.load(std::memory_order_relaxed)) return;
                if (!backoff.pause()) {
                    abort.store(true);
                    return;
                }
            }
            backoff.reset();
        }
    });

    Backoff backoff;
    T item{};
    std::uint64_t tries = 0;
    while (result.received < items) {
        if ((++tries & 1023u) == 0 && queue.size() > queue.capacity()) ++result.sizeAboveCapacity;
        if (queue.tryPop(item)) {
            if (!check(item, result.received)) {
                if (result.wrong == 0) result.firstWrong = result.received;
                ++result.wrong;
            }
            ++result.received;
            backoff.reset();
        } else if (abort.load(std::memory_order_relaxed) || !backoff.pause()) {
            abort.store(true);
            break;
        }
    }
    producer.join();
    result.stalled = abort.load();
    result.sizeAboveCapacity += producerAbove;
    result.extraItem = queue.tryPop(item);
    result.sizeAtEnd = queue.size();
    return result;
}

void checkStream(const StreamResult& result, std::uint64_t items) {
    INFO("first wrong item at position " << result.firstWrong);
    CHECK_FALSE(result.stalled);
    CHECK(result.received == items);
    CHECK(result.wrong == 0u);
    CHECK_FALSE(result.extraItem);
    CHECK(result.sizeAtEnd == 0u);
    CHECK(result.sizeAboveCapacity == 0u);
}

/// One item there and back on the calling thread: a queue that does nothing
/// fails here.
void requireQueueWorks(std::size_t capacity) {
    SpscQueue<std::uint64_t> queue(capacity);
    std::uint64_t out = 0;
    REQUIRE(queue.tryPush(7u));
    REQUIRE(queue.tryPop(out));
    REQUIRE(out == 7u);
}

void streamNumbers(std::size_t capacity, std::uint64_t items) {
    requireQueueWorks(capacity);
    const StreamResult result = stream<std::uint64_t>(
        capacity, items, [](std::uint64_t i) { return i; },
        [](std::uint64_t got, std::uint64_t expected) { return got == expected; });
    checkStream(result, items);
}

struct Packet {
    std::uint64_t sequence;
    std::array<std::uint64_t, 6> payload;
    std::uint64_t checksum;
};
static_assert(sizeof(Packet) == 64 && std::is_trivially_copyable_v<Packet>);

std::uint64_t checksumOf(const Packet& p) noexcept {
    std::uint64_t sum = mix(p.sequence);
    for (std::size_t k = 0; k < p.payload.size(); ++k) sum = (sum ^ p.payload[k]) * 0x100000001B3ull;
    return sum;
}

} // namespace

TEST_CASE("ten million items cross the queue in order", "[p4-cch-007][threads]") { streamNumbers(1024, kItems); }

TEST_CASE("a million items cross a one-slot queue in order", "[p4-cch-007][threads]") {
    streamNumbers(1, kSmallQueueItems);
}

TEST_CASE("a million items cross a two-slot queue in order", "[p4-cch-007][threads]") {
    streamNumbers(2, kSmallQueueItems);
}

TEST_CASE("ten million items cross a one-slot queue in order", "[p4-cch-007][slow][threads-long]") {
    streamNumbers(1, kItems);
}

TEST_CASE("ten million items cross a two-slot queue in order", "[p4-cch-007][slow][threads-long]") {
    streamNumbers(2, kItems);
}

TEST_CASE("ten million 64-byte items cross the queue whole and in order", "[p4-cch-007][threads]") {
    requireQueueWorks(64);
    const StreamResult result = stream<Packet>(
        64, kItems,
        [](std::uint64_t i) {
            Packet p{};
            p.sequence = i;
            for (std::size_t k = 0; k < p.payload.size(); ++k) p.payload[k] = (i + 1) * (0x9E3779B97F4A7C15ull + 2 * k);
            p.checksum = checksumOf(p);
            return p;
        },
        [](const Packet& p, std::uint64_t expected) { return p.sequence == expected && p.checksum == checksumOf(p); });
    checkStream(result, kItems);
}

// ---- row 2 -------------------------------------------------------------------------------------

TEST_CASE("the audio side of the handoff neither allocates nor frees", "[p4-cch-007][threads]") {
    constexpr std::uint64_t kEntries = 1'000'000;
    constexpr std::size_t kCapBytes = std::size_t{1} << 20;
    requireHandoffWorks();

    RenderHandoff handoff;
    RenderCache cache(kCapBytes);
    std::atomic<bool> producedAll{false};
    std::atomic<bool> audioDone{false};
    std::atomic<bool> abort{false};
    // Worker's, read after the join.
    std::uint64_t created = 0;
    std::uint64_t delivered = 0;
    std::uint64_t destroyedByWorker = 0;
    // Audio side's, read after the join.
    std::uint64_t arrivals = 0;
    std::size_t largestDrain = 0;

    const long allocationsBefore = km::test::audioThreadAllocations();
    const long deallocationsBefore = km::test::audioThreadDeallocations();

    std::thread worker([&] {
        std::mt19937 rng(20'070'002u);
        Backoff backoff;
        for (std::uint64_t i = 0; i < kEntries && !abort.load(std::memory_order_relaxed); ++i) {
            destroyedByWorker += handoff.freeRetired();
            const std::size_t frames = 16 + rng() % (4096 - 16 + 1);
            CachedRender* entry = makeEntry(1, i, frames);
            if (entry == nullptr) {
                abort.store(true);
                break;
            }
            ++created;
            while (!handoff.tryDeliver(entry)) {
                destroyedByWorker += handoff.freeRetired();
                if (abort.load(std::memory_order_relaxed) || !backoff.pause()) {
                    abort.store(true);
                    CachedRender::destroy(entry);
                    ++destroyedByWorker;
                    entry = nullptr;
                    break;
                }
            }
            if (entry != nullptr) ++delivered;
            backoff.reset();
        }
        producedAll.store(true, std::memory_order_release);
        while (!audioDone.load(std::memory_order_acquire)) {
            destroyedByWorker += handoff.freeRetired();
            std::this_thread::yield();
        }
        destroyedByWorker += handoff.freeRetired();
    });

    std::thread audio([&] {
        const auto block = [&]() noexcept KM_REALTIME { return handoff.drain(cache); };
        const auto waiting = [&]() noexcept KM_REALTIME { return handoff.retiredWaiting(); };
        {
            const km::test::AudioThreadScope scope;
            Backoff backoff;
            while (!abort.load(std::memory_order_relaxed)) {
                const bool all = producedAll.load(std::memory_order_acquire);
                const std::size_t taken = block();
                arrivals += taken;
                largestDrain = std::max(largestDrain, taken);
                if (taken != 0) {
                    backoff.reset();
                    std::this_thread::yield();
                } else if (all && waiting() == 0) {
                    break;
                } else if (!backoff.pause()) {
                    abort.store(true);
                }
            }
        }
        audioDone.store(true, std::memory_order_release);
    });

    audio.join();
    worker.join();
    const long allocations = km::test::audioThreadAllocations() - allocationsBefore;
    const long deallocations = km::test::audioThreadDeallocations() - deallocationsBefore;

    CHECK_FALSE(abort.load());
    CHECK(created == kEntries);
    CHECK(delivered == kEntries);
    CHECK(arrivals == kEntries);
    CHECK(largestDrain <= RenderHandoff::kMaxArrivalsPerDrain);
    CHECK(handoff.retiredWaiting() == 0u);
    CHECK(handoff.freeRetired() == 0u);
    CHECK(cache.size() > 0u);
    CHECK(cache.bytesUsed() <= kCapBytes);
    // Created equals destroyed: whatever the worker has not destroyed is exactly
    // what the cache holds.
    CHECK(destroyedByWorker + cache.size() == created);
    handoff.releaseAll(cache);
    CHECK(cache.size() == 0u);

    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out: the sanitizer of this build judges "
             "the same code");
    CHECK(allocations == 0);
    CHECK(deallocations == 0);

    // Control: a consumer that destroys what it takes is seen by the counter.
    SpscQueue<CachedRender*> queue(4);
    CachedRender* entry = makeEntry(1, 0, 16);
    REQUIRE(entry != nullptr);
    REQUIRE(queue.tryPush(entry));
    const long controlBefore = km::test::audioThreadDeallocations();
    {
        const km::test::AudioThreadScope scope;
        CachedRender* taken = nullptr;
        if (queue.tryPop(taken)) CachedRender::destroy(taken);
    }
    CHECK(km::test::audioThreadDeallocations() - controlBefore > 0);
}

// ---- row 3 -------------------------------------------------------------------------------------

TEST_CASE("a stalled worker never makes the audio side free or block", "[p4-cch-007][threads]") {
    constexpr std::size_t kBlocks = 2000;
    constexpr std::size_t kHeld = 6;
    constexpr std::size_t kFreeCapacity = 8;
    constexpr std::size_t kFrames = 64;
    requireHandoffWorks();

    RenderHandoff handoff(RenderHandoff::kDefaultQueueCapacity, kFreeCapacity);
    RenderCache cache(kHeld * CachedRender::bytesFor(kFrames, 1));
    for (std::size_t i = 0; i < kHeld; ++i) {
        CachedRender* entry = makeEntry(3, i, kFrames);
        REQUIRE(entry != nullptr);
        REQUIRE(handoff.tryDeliver(entry));
    }
    REQUIRE(handoff.drain(cache) == kHeld);
    REQUIRE(cache.size() == kHeld);
    REQUIRE(handoff.retiredWaiting() == 0u);

    std::vector<CachedRender*> entries(kBlocks, nullptr);
    for (std::size_t i = 0; i < kBlocks; ++i) entries[i] = makeEntry(3, kHeld + i, kFrames);
    REQUIRE(std::all_of(entries.begin(), entries.end(), [](const CachedRender* e) { return e != nullptr; }));

    std::atomic<bool> finished{false};
    std::size_t undelivered = 0;
    std::size_t wrongArrivals = 0;
    std::size_t wrongWaiting = 0;
    const long allocationsBefore = km::test::audioThreadAllocations();
    const long deallocationsBefore = km::test::audioThreadDeallocations();

    // Delivery and drain run on this one thread (one caller at a time for each
    // side); nobody frees.
    std::thread audio([&] {
        const auto block = [&]() noexcept KM_REALTIME { return handoff.drain(cache); };
        {
            const km::test::AudioThreadScope scope;
            for (std::size_t i = 0; i < kBlocks; ++i) {
                if (!handoff.tryDeliver(entries[i])) {
                    ++undelivered;
                    continue;
                }
                entries[i] = nullptr;
                if (block() != 1u) ++wrongArrivals; // one arrival, so one eviction
                const std::size_t evicted = i + 1;
                if (handoff.retiredWaiting() != evicted - std::min(evicted, kFreeCapacity)) ++wrongWaiting;
            }
        }
        finished.store(true, std::memory_order_release);
    });

    // A drain that waits for room would never end: after the deadline, free for
    // it and report.
    const bool inTime = waitUntil([&] { return finished.load(std::memory_order_acquire); });
    std::size_t destroyed = 0;
    while (!finished.load(std::memory_order_acquire)) {
        destroyed += handoff.freeRetired();
        std::this_thread::yield();
    }
    audio.join();
    const long allocations = km::test::audioThreadAllocations() - allocationsBefore;
    const long deallocations = km::test::audioThreadDeallocations() - deallocationsBefore;
    for (CachedRender* entry : entries) CachedRender::destroy(entry); // only what was not delivered

    CHECK(inTime);
    CHECK(undelivered == 0u);
    CHECK(wrongArrivals == 0u);
    CHECK(wrongWaiting == 0u);
    CHECK(handoff.retiredWaiting() == kBlocks - kFreeCapacity);
    CHECK(cache.size() == kHeld);

    // The worker resumes: everything retired comes back through the eight slots
    // and is destroyed.
    std::size_t rounds = 0;
    std::size_t largestFree = 0;
    const long resumedBefore = km::test::audioThreadDeallocations();
    while (destroyed < kBlocks && rounds < kBlocks) {
        const std::size_t freed = handoff.freeRetired();
        largestFree = std::max(largestFree, freed);
        destroyed += freed;
        const km::test::AudioThreadScope scope;
        (void)handoff.drain(cache);
        ++rounds;
    }
    const long resumedDeallocations = km::test::audioThreadDeallocations() - resumedBefore;
    CHECK(destroyed == kBlocks);
    CHECK(largestFree == kFreeCapacity);
    CHECK(rounds <= kBlocks / kFreeCapacity + 1);
    CHECK(handoff.retiredWaiting() == 0u);
    CHECK(handoff.freeRetired() == 0u);
    CHECK(cache.size() == kHeld);
    handoff.releaseAll(cache);
    CHECK(cache.size() == 0u);

    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out: the sanitizer of this build judges "
             "the same code");
    CHECK(allocations == 0);
    // freeRetired of the resume loop runs outside the scope; the drains inside it
    // free nothing.
    CHECK(deallocations == 0);
    CHECK(resumedDeallocations == 0);
}

TEST_CASE("one drain takes at most eight arrivals in the order they came", "[p4-cch-007][threads]") {
    constexpr std::size_t kEntries = 30;
    requireHandoffWorks();
    RenderHandoff handoff;
    RenderCache cache;
    for (std::size_t i = 0; i < kEntries; ++i) {
        CachedRender* entry = makeEntry(4, i, 16);
        REQUIRE(entry != nullptr);
        REQUIRE(handoff.tryDeliver(entry));
    }
    std::size_t total = 0;
    for (const std::size_t expected :
         {std::size_t{8}, std::size_t{8}, std::size_t{8}, std::size_t{6}, std::size_t{0}}) {
        CHECK(handoff.drain(cache) == expected);
        total += expected;
        CHECK(cache.size() == total);
        for (std::size_t i = 0; i < kEntries; ++i) {
            INFO("entry " << i << " after " << total << " arrivals");
            CHECK((cache.find(tagKey(4, i)) != nullptr) == (i < total));
        }
    }
}

TEST_CASE("a full finished queue keeps the result with the worker until there "
          "is room",
          "[p4-cch-007][threads]") {
    constexpr std::uint64_t kEntries = 200;
    requireHandoffWorks();

    SECTION("tryDeliver says no and the caller keeps the entry") {
        RenderHandoff handoff(4, 4);
        RenderCache cache;
        for (std::size_t i = 0; i < 4; ++i) {
            CachedRender* entry = makeEntry(5, i, 16);
            REQUIRE(entry != nullptr);
            REQUIRE(handoff.tryDeliver(entry));
        }
        CachedRender* extra = makeEntry(5, 4, 16);
        REQUIRE(extra != nullptr);
        REQUIRE_FALSE(handoff.tryDeliver(extra));
        CHECK(extra->samples()[1] == 4.0f);
        CHECK(handoff.drain(cache) == 4u);
        CHECK(cache.find(tagKey(5, 4)) == nullptr);
        REQUIRE(handoff.tryDeliver(extra));
        CHECK(handoff.drain(cache) == 1u);
        CHECK(cache.size() == 5u);
    }

    SECTION("the worker delivers every entry exactly once") {
        TestClient client(RenderCache::kDefaultCapBytes, 2, 4);
        client.produceNumbered(5, 64, kEntries);
        InstanceRenderThread thread;
        REQUIRE(thread.start(client));
        REQUIRE(waitUntil([&] { return client.produced.load() >= 3; })); // two queued, one held
        std::this_thread::sleep_for(50ms);

        std::uint64_t arrivals = 0;
        std::uint64_t outOfOrder = 0;
        const bool all = waitUntil([&] {
            const std::size_t taken = client.handoff().drain(client.cache());
            for (std::uint64_t s = arrivals; s < arrivals + taken; ++s)
                if (client.cache().find(tagKey(5, s)) == nullptr) ++outOfOrder;
            arrivals += taken;
            return arrivals >= kEntries;
        });
        // Nothing comes a second time.
        for (int i = 0; i < 10; ++i) {
            std::this_thread::sleep_for(3ms);
            arrivals += client.handoff().drain(client.cache());
        }
        CHECK(all);
        CHECK(outOfOrder == 0u);
        CHECK(arrivals == kEntries);
        CHECK(client.produced.load() == kEntries);
        CHECK(client.cache().size() == kEntries);
        std::uint64_t missing = 0;
        for (std::uint64_t s = 0; s < kEntries; ++s) {
            const CachedRender* entry = client.cache().find(tagKey(5, s));
            if (entry == nullptr || entry->samples()[1] != static_cast<float>(s)) ++missing;
        }
        CHECK(missing == 0u);
        thread.stop(client);
    }
}

TEST_CASE("renderNext is not called while a result waits for room", "[p4-cch-007][threads]") {
    requireHandoffWorks();
    TestClient client(RenderCache::kDefaultCapBytes, 1, 4);
    client.produceNumbered(6, 16, 1000);
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    std::uint64_t arrivals = 0;
    // One result fits the queue, the next one stays with the worker: no third
    // call until a drain.
    for (std::uint64_t round = 0; round < 5; ++round) {
        INFO("round " << round);
        REQUIRE(waitUntil([&] { return client.calls.load() >= arrivals + 2; }));
        std::this_thread::sleep_for(60ms);
        CHECK(client.calls.load() == arrivals + 2);
        const std::size_t taken = client.handoff().drain(client.cache());
        REQUIRE((taken == 1u || taken == 2u)); // two when the worker retries during this drain
        arrivals += taken;
    }
    thread.stop(client);
}

namespace {

// ---- use after push -----------------------------------------------------------------------------
//
// The worker may destroy an entry the moment drain has pushed it to the deferred-free queue, so drain must
// not touch it from then on. A real worker cannot show a touch that follows the push by a few instructions,
// and TSan checks only the first 1 KB of a freed block, which the header of an entry alone exceeds. So page
// protection stands in for the worker, on one thread and in every run alike:
//  - the slot array of the deferred-free queue is read-only, so the store that puts a pointer into a slot
//    faults (SIGSEGV);
//  - the handler lets that one store run with the trap flag set, and the trap right after it (SIGTRAP) takes
//    every page of the published entry away and makes the slots read-only again;
//  - any later read or write of the entry, of any field or sample, faults, is recorded and let through.
// The slot array and each entry are larger than 32 MiB, so each has a mapping of its own: glibc maps such a
// request unless the free top of its heap can hold it, which malloc_trim gives back first, and the sanitizers'
// allocators always map it. Under a debugger that keeps SIGTRAP, or an emulator without the trap flag, the
// case fails on its publication count.

#if defined(KM_TEST_PUBLISH_GUARD)

struct Pages {
    std::uintptr_t begin = 0;
    std::uintptr_t end = 0;
    bool holds(std::uintptr_t address) const noexcept { return address >= begin && address < end; }
    void protect(int access) const noexcept { (void)::mprotect(reinterpret_cast<void*>(begin), end - begin, access); }
};

/// Every mapped range of the process, in address order.
std::vector<Pages> mappedPages() {
    std::vector<Pages> pages;
    std::ifstream maps("/proc/self/maps");
    for (std::string line; std::getline(maps, line);) {
        std::istringstream fields(line);
        Pages range;
        char dash = 0;
        if (fields >> std::hex >> range.begin >> dash >> range.end) pages.push_back(range);
    }
    return pages;
}

/// The ranges of at least `bytes` that are mapped in `after` and were not in `before`.
std::vector<Pages> newPages(const std::vector<Pages>& before, const std::vector<Pages>& after, std::size_t bytes) {
    std::vector<Pages> found;
    const auto keep = [&](std::uintptr_t begin, std::uintptr_t end) {
        if (end > begin && end - begin >= bytes) found.push_back({begin, end});
    };
    for (const Pages& range : after) {
        std::uintptr_t from = range.begin;
        for (const Pages& old : before) {
            if (old.end <= from || old.begin >= range.end) continue;
            keep(from, old.begin);
            from = old.end;
        }
        keep(from, range.end);
    }
    return found;
}

constexpr std::size_t kGuarded = 3;

/// What the two signal handlers work on. One guard at a time, on the thread that calls drain.
struct PublishGuard {
    Pages slots;                                  ///< the slot array of the deferred-free queue
    std::array<CachedRender*, kGuarded> entry{};  ///< the entries that drain retires
    std::array<Pages, kGuarded> pages{};          ///< the pages of each
    std::array<bool, kGuarded> taken{};           ///< published and not touched since: no access
    std::uintptr_t slot = 0;                      ///< the slot being written
    int published = 0;
    int reads = 0;                                ///< touches after the push
    int writes = 0;
    std::size_t firstEntry = 0;
    std::size_t firstOffset = 0;
    struct sigaction previousSegv{};
    struct sigaction previousTrap{};
};
PublishGuard gGuard;

constexpr greg_t kTrapFlag = 0x100; ///< EFLAGS.TF: a trap after the next instruction

void onGuardFault(int, siginfo_t* info, void* context) {
    greg_t* registers = static_cast<ucontext_t*>(context)->uc_mcontext.gregs;
    const auto address = reinterpret_cast<std::uintptr_t>(info->si_addr);
    const bool write = (registers[REG_ERR] & 2) != 0;
    if (write && gGuard.slots.holds(address)) {
        gGuard.slot = address & ~std::uintptr_t{sizeof(CachedRender*) - 1};
        gGuard.slots.protect(PROT_READ | PROT_WRITE);
        registers[REG_EFL] |= kTrapFlag;
        return;
    }
    for (std::size_t i = 0; i < kGuarded; ++i) {
        if (!gGuard.taken[i] || !gGuard.pages[i].holds(address)) continue;
        if (gGuard.reads + gGuard.writes == 0) {
            gGuard.firstEntry = i;
            gGuard.firstOffset = address - reinterpret_cast<std::uintptr_t>(gGuard.entry[i]);
        }
        ++(write ? gGuard.writes : gGuard.reads);
        gGuard.taken[i] = false;
        gGuard.pages[i].protect(PROT_READ | PROT_WRITE);
        return; // the access runs now
    }
    (void)::sigaction(SIGSEGV, &gGuard.previousSegv, nullptr); // not ours: it faults again, without us
}

void onGuardTrap(int, siginfo_t*, void* context) {
    static_cast<ucontext_t*>(context)->uc_mcontext.gregs[REG_EFL] &= ~kTrapFlag;
    CachedRender* written = nullptr;
    std::memcpy(&written, reinterpret_cast<const void*>(gGuard.slot), sizeof(written));
    for (std::size_t i = 0; i < kGuarded; ++i) {
        if (written != gGuard.entry[i] || gGuard.taken[i]) continue;
        gGuard.taken[i] = true;
        ++gGuard.published;
        gGuard.pages[i].protect(PROT_NONE);
    }
    gGuard.slots.protect(PROT_READ);
}

/// Installs the handlers and write-protects `slots`; gives all of it back when it goes.
class ArmedPublishGuard {
public:
    ArmedPublishGuard(const Pages& slots, const std::array<CachedRender*, kGuarded>& entries) {
        gGuard = PublishGuard{};
        gGuard.slots = slots;
        const auto page = static_cast<std::uintptr_t>(::sysconf(_SC_PAGESIZE));
        for (std::size_t i = 0; i < kGuarded; ++i) {
            const auto first = reinterpret_cast<std::uintptr_t>(entries[i]);
            gGuard.entry[i] = entries[i];
            gGuard.pages[i] = {first / page * page, (first + entries[i]->bytes() + page - 1) / page * page};
        }
        struct sigaction action{};
        sigemptyset(&action.sa_mask);
        action.sa_flags = SA_SIGINFO;
        action.sa_sigaction = onGuardTrap;
        installed_ = ::sigaction(SIGTRAP, &action, &gGuard.previousTrap) == 0;
        action.sa_sigaction = onGuardFault;
        installed_ = ::sigaction(SIGSEGV, &action, &gGuard.previousSegv) == 0 && installed_;
        if (installed_) gGuard.slots.protect(PROT_READ);
    }
    ~ArmedPublishGuard() {
        gGuard.slots.protect(PROT_READ | PROT_WRITE);
        for (const Pages& pages : gGuard.pages) pages.protect(PROT_READ | PROT_WRITE);
        (void)::sigaction(SIGSEGV, &gGuard.previousSegv, nullptr);
        (void)::sigaction(SIGTRAP, &gGuard.previousTrap, nullptr);
    }
    ArmedPublishGuard(const ArmedPublishGuard&) = delete;
    ArmedPublishGuard& operator=(const ArmedPublishGuard&) = delete;
    bool installed() const noexcept { return installed_; }

private:
    bool installed_ = false;
};

#endif // KM_TEST_PUBLISH_GUARD

} // namespace

TEST_CASE("drain does not touch an entry after pushing it to the deferred-free queue", "[p4-cch-007][threads]") {
#if !defined(KM_TEST_PUBLISH_GUARD)
    SKIP("needs the page-protection guard: Linux on x86-64, without RealtimeSanitizer");
#else
    requireHandoffWorks();
    constexpr std::size_t kSlots = std::size_t{1} << 22;  // 32 MiB of pointers
    constexpr std::size_t kFrames = std::size_t{1} << 23; // 32 MiB of samples behind the header

#if defined(__GLIBC__)
    (void)::malloc_trim(0); // earlier cases of this process may have left a large free top
#endif
    std::array<CachedRender*, kGuarded> entries{};
    for (std::size_t i = 0; i < kGuarded; ++i) {
        entries[i] = makeEntry(16, i, kFrames);
        REQUIRE(entries[i] != nullptr);
    }
    RenderCache cache(1); // every arrival is larger than the cap: the same drain retires and pushes it

    const std::vector<Pages> before = mappedPages();
    RenderHandoff handoff(kGuarded + 1, kSlots);
    const std::vector<Pages> slots = newPages(before, mappedPages(), kSlots * sizeof(CachedRender*));
    for (CachedRender* entry : entries) REQUIRE(handoff.tryDeliver(entry)); // the handoff owns them from here
    REQUIRE(slots.size() == 1u); // the slot array of the deferred-free queue

    float* const last = entries[1]->samples() + kFrames - 1; // samples() reads the header, so not under the guard
    std::size_t arrivals = 0;
    {
        const ArmedPublishGuard guard(slots.front(), entries);
        REQUIRE(guard.installed());
        arrivals = handoff.drain(cache);
        arrivals += handoff.drain(cache); // nothing pending: the published entries are still not drain's

        const int published = gGuard.published;
        const int reads = gGuard.reads;
        const int writes = gGuard.writes;
        const std::size_t firstEntry = gGuard.firstEntry;
        const std::size_t firstOffset = gGuard.firstOffset;

        CHECK(arrivals == kGuarded);
        CHECK(published == static_cast<int>(kGuarded)); // each was taken away right after its push
        INFO("first touch after the push: entry " << firstEntry << " at byte " << firstOffset << " of "
                                                  << CachedRender::bytesFor(kFrames, 1) << " (samples start at "
                                                  << CachedRender::bytesFor(0, 1) << ")");
        CHECK(reads == 0);
        CHECK(writes == 0);

        // Control: the guard does see a read of a header field and a write of the last sample. Both entries
        // are published and untouched when drain is right; a planted touch has already failed above.
        if (gGuard.taken[0] && gGuard.taken[1]) {
            const volatile std::uint32_t pins = entries[0]->pins();
            CHECK(pins == 0u);
            *static_cast<volatile float*>(last) = 0.0f;
            CHECK(gGuard.reads == reads + 1);
            CHECK(gGuard.writes == writes + 1);
        }
    }
    CHECK(handoff.freeRetired() == kGuarded);
    CHECK(handoff.retiredWaiting() == 0u);
#endif
}

// ---- stop under load ----------------------------------------------------------------------------

TEST_CASE("stop is honoured while the worker always has work", "[p4-cch-007][threads]") {
    constexpr std::uint64_t kCutOff = 6000; // the work ends here, so a stop() that waits for that ends too
    constexpr auto kJob = 500us;            // at least 3 s of work in all
    requireHandoffWorks();
    // Room for every result: no pass of the worker is ever an idle one.
    TestClient client(RenderCache::kDefaultCapBytes, 8192, 4);
    client.job = [&]() -> CachedRender* {
        const std::uint64_t next = client.produced.load();
        if (next >= kCutOff) return nullptr;
        spinFor(kJob);
        CachedRender* entry = makeEntry(18, next, 16);
        if (entry != nullptr) client.produced.store(next + 1);
        return entry;
    };
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    REQUIRE(waitUntil([&] { return client.produced.load() >= 3; }));
    thread.stop(client);
    INFO("results made when stop() returned: " << client.produced.load() << " of " << kCutOff);
    CHECK(client.produced.load() < kCutOff);
}

TEST_CASE("the worker frees what the audio side retires", "[p4-cch-007][threads]") {
    constexpr std::uint64_t kEntries = 40;
    constexpr std::size_t kFrames = 64;
    requireHandoffWorks();
    TestClient client(2 * CachedRender::bytesFor(kFrames, 1), 64, 4);
    client.produceNumbered(7, kFrames, kEntries);
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    std::uint64_t arrivals = 0;
    // 38 entries are evicted and only four fit the deferred-free queue at a time.
    const bool done = waitUntil([&] {
        arrivals += client.handoff().drain(client.cache());
        return arrivals == kEntries && client.handoff().retiredWaiting() == 0;
    });
    CHECK(done);
    CHECK(arrivals == kEntries);
    CHECK(client.handoff().retiredWaiting() == 0u);
    CHECK(client.cache().size() == 2u);
    thread.stop(client);
    CHECK(client.cache().size() == 0u);
}

TEST_CASE("teardown frees what is left in both queues the retired list and the cache", "[p4-cch-007][threads]") {
    requireHandoffWorks();
    const std::size_t capBytes = 3 * CachedRender::bytesFor(kLargeFrames, 1);

    // Cache: 3 entries (one pinned); deferred-free queue: 2; retired list: the
    // rest; finished queue: 4.
    const auto fill = [](RenderHandoff& handoff, RenderCache& cache) {
        std::uint64_t made = 0;
        const auto deliver = [&](std::size_t count) {
            for (std::size_t i = 0; i < count; ++i) {
                CachedRender* entry = makeEntry(8, made++, kLargeFrames);
                if (entry == nullptr || !handoff.tryDeliver(entry)) {
                    CachedRender::destroy(entry);
                    return false;
                }
            }
            return true;
        };
        if (!deliver(8) || handoff.drain(cache) != 8u) return static_cast<CachedRender*>(nullptr);
        CachedRender* pinned = cache.find(tagKey(8, 7));
        if (pinned == nullptr || handoff.retiredWaiting() != 3u || !deliver(4))
            return static_cast<CachedRender*>(nullptr);
        cache.pin(pinned);
        return pinned;
    };

    SECTION("releaseAll leaves only pinned entries in the cache") {
        RenderHandoff handoff(16, 2);
        RenderCache cache(capBytes);
        const auto before = heapInUse();
        CachedRender* pinned = fill(handoff, cache);
        REQUIRE(pinned != nullptr);
        handoff.releaseAll(cache);
        const auto after = heapInUse();
        CHECK(handoff.retiredWaiting() == 0u);
        CHECK(handoff.freeRetired() == 0u);
        CHECK(handoff.drain(cache) == 0u);
        CHECK(cache.size() == 1u);
        CHECK(cache.find(tagKey(8, 7)) == pinned);
        CHECK(pinned->pins() == 1u);
        CHECK(pinned->samples()[1] == 7.0f);
        if (before && after) CHECK(*after - *before - static_cast<long long>(cache.bytesUsed()) < kLeakLimit);
        cache.unpin(pinned);
    }

    SECTION("the destructor frees the queues and the retired list") {
        RenderCache cache(capBytes);
        const auto before = heapInUse();
        {
            RenderHandoff handoff(16, 2);
            CachedRender* pinned = fill(handoff, cache);
            REQUIRE(pinned != nullptr);
            cache.unpin(pinned);
        }
        const auto after = heapInUse();
        CHECK(cache.size() == 3u);
        if (before && after) CHECK(*after - *before - static_cast<long long>(cache.bytesUsed()) < kLeakLimit);
    }
}

// ---- row 4 -------------------------------------------------------------------------------------

TEST_CASE("stop is clean at any moment", "[p4-cch-007][threads]") {
    constexpr int kStops = 200;
    constexpr int kWarmUp = 8;
    constexpr auto kLongJob = 20ms;
    constexpr std::uint64_t kQueue = 16;    // finished queue
    constexpr std::uint64_t kLongCall = 13; // the call of this number within a run is slow (scenario 2)
    constexpr std::uint64_t kInstance = 11;
    requireHandoffWorks();

    // The client outlives the executor, whose destructor must stop the worker if
    // a check throws.
    TestClient client(3 * CachedRender::bytesFor(kLargeFrames, 1), kQueue, 2);
    std::atomic<std::uint64_t> runStart{0}; // calls before this run
    std::atomic<std::uint64_t> longCall{0}; // which call of the run is slow, 0 for none
    std::atomic<std::uint64_t> shortJobUs{0};
    std::atomic<bool> longRunning{false};
    client.job = [&]() -> CachedRender* {
        const std::uint64_t call = client.calls.load() - runStart.load();
        const std::uint64_t sequence = client.produced.load();
        if (longCall.load() != 0 && call == longCall.load()) {
            longRunning.store(true);
            std::this_thread::sleep_for(kLongJob);
            longRunning.store(false);
        } else {
            spinFor(std::chrono::microseconds(shortJobUs.load()));
        }
        CachedRender* entry = makeEntry(kInstance, sequence, kLargeFrames);
        if (entry != nullptr) client.produced.store(sequence + 1);
        return entry;
    };
    InstanceRenderThread thread;
    RenderHandoff& handoff = client.handoff();
    RenderCache& cache = client.cache();

    std::mt19937 rng(20'070'004u);
    const auto upTo = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };

    int startFailed = 0;
    int stuck = 0;
    int leftInFinished = 0;
    int leftRetired = 0;
    int leftToFree = 0;
    int leftInCache = 0;
    int pinnedDamaged = 0;
    int calledAfterStop = 0;
    int jobRunningAtStop = 0;
    int heldAtStop = 0;
    int pinnedRuns = 0;
    double slowestStopMs = 0.0;
    std::uint64_t callsAtStop = 0;
    std::optional<long long> baseline;
    std::optional<long long> atEnd;

    for (int i = 0; i < kStops + kWarmUp; ++i) {
        if (i == kWarmUp) {
            baseline = heapInUse();
            if (baseline) *baseline -= static_cast<long long>(cache.bytesUsed());
        }
        const int scenario = i % 4;
        if (client.calls.load() != callsAtStop) ++calledAfterStop;
        runStart.store(client.calls.load());
        client.worker.store(std::thread::id{});
        shortJobUs.store(upTo(300));
        longCall.store(scenario == 2 ? kLongCall : 0);
        if (!thread.start(client)) {
            ++startFailed;
            break;
        }
        const auto callsThisRun = [&] { return client.calls.load() - runStart.load(); };

        std::uint64_t arrivals = 0;
        if (scenario == 1) {
            // Audio blocks at a random pace.
            const std::uint32_t blocks = 1 + upTo(30);
            for (std::uint32_t b = 0; b < blocks; ++b) {
                arrivals += handoff.drain(cache);
                spinFor(std::chrono::microseconds(upTo(200)));
            }
        } else if (scenario == 2) {
            // Twelve results queued, a job running: one drain leaves four of them in
            // the finished queue, fills the deferred-free queue and leaves entries on
            // the retired list.
            if (!waitUntil([&] { return longRunning.load(); })) ++stuck;
            arrivals += handoff.drain(cache);
            if (longRunning.load()) ++jobRunningAtStop;
        } else if (scenario == 3) {
            // The finished queue fills up and the worker holds one more.
            if (!waitUntil([&] { return callsThisRun() >= kQueue + 1; })) ++stuck;
            spinFor(std::chrono::microseconds(500));
            if (upTo(2) == 0) arrivals += handoff.drain(cache);
            ++heldAtStop;
        }

        CachedRender* pinned = nullptr;
        std::uint64_t pinnedSequence = 0;
        if (arrivals > 0 && upTo(2) == 0) {
            const std::uint64_t produced = client.produced.load();
            for (std::uint64_t back = 1; back <= 40 && back <= produced && pinned == nullptr; ++back) {
                pinnedSequence = produced - back;
                pinned = cache.find(tagKey(kInstance, pinnedSequence));
            }
            if (pinned != nullptr) {
                cache.pin(pinned);
                ++pinnedRuns;
            }
        }
        if (scenario == 0 || scenario == 1) spinFor(std::chrono::microseconds(upTo(400)));

        // Audio-side calls have stopped: the API contract of stop().
        const auto t0 = Clock::now();
        thread.stop(client);
        slowestStopMs = std::max(slowestStopMs, std::chrono::duration<double, std::milli>(Clock::now() - t0).count());
        callsAtStop = client.calls.load();
        if (i % 7 == 0) thread.stop(client); // a second stop does nothing

        if (handoff.retiredWaiting() != 0) ++leftRetired;
        if (handoff.freeRetired() != 0) ++leftToFree;
        if (cache.size() != (pinned != nullptr ? 1u : 0u)) ++leftInCache;
        if (handoff.drain(cache) != 0) ++leftInFinished;
        if (pinned != nullptr) {
            if (cache.find(tagKey(kInstance, pinnedSequence)) != pinned || pinned->pins() != 1u ||
                pinned->samples()[1] != static_cast<float>(pinnedSequence))
                ++pinnedDamaged;
            else
                cache.unpin(pinned);
        }
        if (stuck != 0) break; // one missed deadline is enough: not one per remaining iteration
    }
    atEnd = heapInUse();
    if (atEnd) *atEnd -= static_cast<long long>(cache.bytesUsed());

    CHECK(startFailed == 0); // start after stop works
    CHECK(stuck == 0);
    CHECK(leftInFinished == 0);
    CHECK(leftRetired == 0);
    CHECK(leftToFree == 0);
    CHECK(leftInCache == 0);
    CHECK(pinnedDamaged == 0);
    CHECK(calledAfterStop == 0);
    CHECK_FALSE(client.overlapped.load());
    CHECK_FALSE(client.secondThread.load());
    // The interesting points were really hit.
    CHECK(jobRunningAtStop >= 40);
    CHECK(heldAtStop >= 40);
    CHECK(pinnedRuns >= 20);
    INFO("slowest stop " << slowestStopMs << " ms");
    CHECK(slowestStopMs <= 200.0 + std::chrono::duration<double, std::milli>(kLongJob).count());
    // Created equals destroyed: a single entry left behind is twice the limit.
    if (baseline && atEnd) CHECK(*atEnd - *baseline < kLeakLimit);
}

TEST_CASE("teardown takes over from an audio thread that has ended", "[p4-cch-007][threads]") {
    // As in a host: audio callbacks on a thread of their own, stop() from another one after they ended. The
    // worker's teardown then touches what the audio thread wrote (TSan judges the chain of hand-overs).
    constexpr int kCycles = 100;
    constexpr std::size_t kFrames = 64;
    requireHandoffWorks();
    TestClient client(4 * CachedRender::bytesFor(kFrames, 1), 4, 2);
    client.produceNumbered(17, kFrames, std::numeric_limits<std::uint64_t>::max());
    InstanceRenderThread thread;
    RenderHandoff& handoff = client.handoff();
    RenderCache& cache = client.cache();
    int startFailed = 0, silent = 0, left = 0;
    for (int i = 0; i < kCycles && startFailed == 0 && silent == 0; ++i) {
        client.worker.store(std::thread::id{});
        if (!thread.start(client)) {
            ++startFailed;
            break;
        }
        std::uint64_t arrivals = 0; // written by the audio thread, read after its join
        std::thread audio([&] {
            Backoff backoff;
            const std::uint64_t wanted = 1 + static_cast<std::uint64_t>(i % 9);
            while (arrivals < wanted && backoff.pause()) arrivals += handoff.drain(cache);
        });
        audio.join();
        thread.stop(client);
        if (arrivals == 0) ++silent;
        if (cache.size() != 0 || handoff.retiredWaiting() != 0 || handoff.freeRetired() != 0 || handoff.drain(cache) != 0)
            ++left;
    }
    CHECK(startFailed == 0);
    CHECK(silent == 0);
    CHECK(left == 0);
}

TEST_CASE("stop without start and a second stop do nothing", "[p4-cch-007][threads]") {
    requireHandoffWorks();
    TestClient client;
    InstanceRenderThread thread;
    const auto put = [&](std::uint64_t sequence) {
        CachedRender* entry = makeEntry(12, sequence, 16);
        if (entry == nullptr) return false;
        if (!client.handoff().tryDeliver(entry)) {
            CachedRender::destroy(entry);
            return false;
        }
        return client.handoff().drain(client.cache()) == 1u;
    };
    REQUIRE(put(0));
    thread.stop(client); // never started: the cache is not touched
    CHECK(client.cache().size() == 1u);
    CHECK(client.calls.load() == 0u);

    REQUIRE(thread.start(client));
    REQUIRE(waitUntil([&] { return client.calls.load() >= 1; }));
    thread.stop(client);
    CHECK(client.cache().size() == 0u);
    REQUIRE(put(1));
    thread.stop(client); // not served any more
    CHECK(client.cache().size() == 1u);
}

TEST_CASE("start serves one client with one worker", "[p4-cch-007][threads]") {
    TestClient first;
    TestClient second;
    InstanceRenderThread thread;
    REQUIRE(thread.start(first));
    CHECK(thread.start(first)); // already served
    CHECK_FALSE(thread.start(second));
    REQUIRE(waitUntil([&] { return first.calls.load() >= 1; }));
    std::this_thread::sleep_for(100ms);
    CHECK_FALSE(first.secondThread.load());
    CHECK_FALSE(first.overlapped.load());
    CHECK(second.calls.load() == 0u);

    thread.stop(second); // not the served client
    const std::uint64_t before = first.calls.load();
    CHECK(waitUntil([&] { return first.calls.load() > before; }));

    thread.stop(first);
    const std::uint64_t stopped = first.calls.load();
    REQUIRE(thread.start(second));
    CHECK(waitUntil([&] { return second.calls.load() >= 1; }));
    CHECK(first.calls.load() == stopped);
    thread.stop(second);
}

TEST_CASE("destroying the executor stops its worker", "[p4-cch-007][threads]") {
    requireHandoffWorks();
    TestClient client(2 * CachedRender::bytesFor(64, 1), 4, 2);
    client.produceNumbered(13, 64, 1'000'000);
    {
        InstanceRenderThread thread;
        REQUIRE(thread.start(client));
        REQUIRE(waitUntil([&] { return client.calls.load() >= 5; }));
        CHECK(client.handoff().drain(client.cache()) > 0u);
    }
    const std::uint64_t calls = client.calls.load();
    std::this_thread::sleep_for(50ms);
    CHECK(client.calls.load() == calls);
    CHECK(client.handoff().retiredWaiting() == 0u);
    CHECK(client.handoff().freeRetired() == 0u);
    CHECK(client.cache().size() == 0u);
    CHECK(client.handoff().drain(client.cache()) == 0u);
}

// ---- row 5 -------------------------------------------------------------------------------------

TEST_CASE("full, empty and wrap", "[p4-cch-007][threads]") {
    for (const std::size_t capacity : {std::size_t{1}, std::size_t{2}, std::size_t{8}}) {
        INFO("capacity " << capacity);
        SpscQueue<std::uint64_t> queue(capacity);
        REQUIRE(queue.capacity() == capacity);
        std::uint64_t out = 12345;
        CHECK(queue.size() == 0u);
        CHECK_FALSE(queue.tryPop(out));
        CHECK(out == 12345u);
        for (int round = 0; round < 3; ++round) {
            for (std::size_t i = 0; i < capacity; ++i) {
                REQUIRE(queue.tryPush(100 + i));
                CHECK(queue.size() == i + 1);
            }
            CHECK_FALSE(queue.tryPush(999));
            CHECK_FALSE(queue.tryPush(999));
            CHECK(queue.size() == capacity);
            for (std::size_t i = 0; i < capacity; ++i) {
                REQUIRE(queue.tryPop(out));
                CHECK(out == 100 + i);
                CHECK(queue.size() == capacity - i - 1);
            }
            out = 12345;
            CHECK_FALSE(queue.tryPop(out));
            CHECK(out == 12345u);
            CHECK(queue.size() == 0u);
        }
    }
}

TEST_CASE("the queue capacity is rounded up to a power of two", "[p4-cch-007][threads]") {
    struct Case {
        std::size_t asked, got;
    };
    for (const Case c : {Case{0, 1}, Case{1, 1}, Case{2, 2}, Case{3, 4}, Case{5, 8}, Case{8, 8}, Case{9, 16},
                         Case{64, 64}, Case{1000, 1024}}) {
        INFO("asked " << c.asked);
        SpscQueue<std::uint32_t> queue(c.asked);
        CHECK(queue.capacity() == c.got);
        std::size_t accepted = 0;
        while (accepted <= c.got && queue.tryPush(static_cast<std::uint32_t>(accepted))) ++accepted;
        REQUIRE(accepted == c.got);
        CHECK(queue.size() == c.got);
    }
}

TEST_CASE("queue indices keep order across the 32-bit and 63-bit boundaries", "[p4-cch-007][threads]") {
    for (const std::uint64_t boundary : {std::uint64_t{1} << 32, std::uint64_t{1} << 63}) {
        for (const std::size_t capacity : {std::size_t{1}, std::size_t{8}}) {
            INFO("boundary " << boundary << ", capacity " << capacity);
            SpscQueue<std::uint64_t> queue(capacity, boundary - 1000);
            REQUIRE(queue.size() == 0u);
            std::deque<std::uint64_t> model;
            std::mt19937 rng(20'070'005u);
            std::uint64_t pushed = 0;
            std::uint64_t wrong = 0;
            for (int op = 0; op < 20'000; ++op) {
                if (rng() % 2 == 0) {
                    const bool accepted = queue.tryPush(pushed);
                    if (accepted != (model.size() < capacity)) ++wrong;
                    if (accepted) model.push_back(pushed++);
                } else {
                    std::uint64_t out = ~std::uint64_t{0};
                    const bool popped = queue.tryPop(out);
                    if (popped != !model.empty()) ++wrong;
                    if (popped && !model.empty()) {
                        if (out != model.front()) ++wrong;
                        model.pop_front();
                    } else if (!popped && out != ~std::uint64_t{0}) {
                        ++wrong;
                    }
                }
                if (queue.size() != model.size()) ++wrong;
            }
            CHECK(wrong == 0u);
            CHECK(pushed > 2000u); // both indices went well past the boundary
        }
    }
}

// ---- row 6 -------------------------------------------------------------------------------------

TEST_CASE("the worker flushes denormals and delivers a result within 25 ms", "[p4-cch-007][threads]") {
    constexpr int kSamples = 21;
    requireHandoffWorks();
    // A new thread inherits the float state of its creator: the check below means
    // nothing if this thread already flushes.
    if constexpr (km::dsp::fpenv::kAvailable) REQUIRE_FALSE(km::dsp::denormalsFlushed());

    TestClient client(RenderCache::kDefaultCapBytes, 1, 4);
    std::atomic<int> wanted{0};
    std::atomic<Clock::rep> finishedAt{0};
    std::atomic<Clock::rep> askedAt{0}; // first call since the test set it to 0
    std::uint64_t sequence = 0;         // worker only
    client.job = [&]() -> CachedRender* {
        if (askedAt.load() == 0) askedAt.store(Clock::now().time_since_epoch().count());
        if (wanted.load() <= 0) return nullptr;
        wanted.fetch_sub(1);
        CachedRender* entry = makeEntry(14, sequence++, 64);
        finishedAt.store(Clock::now().time_since_epoch().count());
        return entry;
    };
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    REQUIRE(waitUntil([&] { return client.calls.load() >= 1; }));

    const auto drainOne = [&] { return client.handoff().drain(client.cache()) == 1u; };
    const auto millisecondsSince = [](Clock::time_point t) {
        return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
    };
    const auto median = [](std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    };

    std::mt19937 rng(20'070'006u);
    std::vector<double> delivery;
    std::vector<double> pickup; // from the request to the end of the job that took it
    for (int i = 0; i < kSamples; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 15)); // any phase of the idle wait
        const auto requested = Clock::now();
        wanted.store(1);
        REQUIRE(waitUntil(drainOne));
        const Clock::time_point finished{Clock::duration(finishedAt.load())};
        delivery.push_back(millisecondsSince(finished));
        pickup.push_back(std::chrono::duration<double, std::milli>(finished - requested).count());
    }

    // A held result: two wanted, one slot. Room appears with the drain of the
    // first one. drain() pops until the queue is empty, so when the worker retries
    // between two pops one call takes both: the retry took no longer than that call.
    // The worker asks for the next job as soon as the held result is delivered, and not before: that call
    // splits the time into the wait of the worker and the time until this thread sees the result.
    std::vector<double> retry, retryWorker;
    int atOnce = 0;
    for (int i = 0; i < kSamples; ++i) {
        const std::uint64_t before = client.calls.load();
        wanted.store(2);
        REQUIRE(waitUntil([&] { return wanted.load() == 0 && client.calls.load() > before; }));
        askedAt.store(0); // the second result is held: no call until it is delivered
        std::this_thread::sleep_for(std::chrono::milliseconds(5 + rng() % 15));
        auto room = Clock::now();
        const std::size_t taken = client.handoff().drain(client.cache());
        REQUIRE((taken == 1u || taken == 2u));
        if (taken == 1u) {
            room = Clock::now();
            REQUIRE(waitUntil(drainOne));
        } else {
            ++atOnce;
        }
        retry.push_back(millisecondsSince(room));
        REQUIRE(waitUntil([&] { return askedAt.load() != 0; }));
        const Clock::time_point asked{Clock::duration(askedAt.load())};
        retryWorker.push_back(std::max(0.0, std::chrono::duration<double, std::milli>(asked - room).count()));
        REQUIRE(client.handoff().drain(client.cache()) == 0u); // two per round, no more
    }
    thread.stop(client);

    // The median of 21: a loaded runner may preempt either thread now and then,
    // while a worker that sleeps too long between callback and delivery shifts
    // every sample.
    const auto worst = [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); };
    std::cout << "KM_READING pickup_median " << median(pickup) << " ms none"
              << "\nKM_READING pickup_worst " << worst(pickup) << " ms none"
              << "\nKM_READING retry_median " << median(retry) << " ms max 25"
              << "\nKM_READING retry_worker_median " << median(retryWorker) << " ms none"
              << "\nKM_READING retry_worker_worst " << worst(retryWorker) << " ms none" << std::endl;
    INFO("median delivery " << median(delivery) << " ms, median retry " << median(retry) << " ms, both at once "
                           << atOnce << " times");
    CHECK(median(delivery) <= 25.0);
    CHECK(median(retry) <= 25.0);
    CHECK(atOnce <= kSamples / 2); // else that median would time a drain, not a retry
    CHECK(client.unflushed.load() == 0u);
#if defined(_WIN32)
    CHECK(client.priority.load() == THREAD_PRIORITY_BELOW_NORMAL);
    CHECK(GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_NORMAL); // only the worker is lowered
#endif
}

TEST_CASE("the punctual waits start with work and end after it", "[p4-cch-007]") {
    using km::engine::WaitPace;
    WaitPace pace;
    for (int i = 0; i < 1000; ++i) REQUIRE_FALSE(pace.nextIsPunctual()); // never asked for anything
    const auto punctualRun = [&pace] {
        int n = 0;
        while (n < 10'000 && pace.nextIsPunctual()) ++n;
        return n;
    };
    pace.work();
    CHECK(punctualRun() == WaitPace::kPunctualWaits);
    CHECK(WaitPace::kPunctualWaits * InstanceRenderThread::kIdleWaitMs == 1200); // about a second (D-420)
    for (int i = 0; i < 1000; ++i) REQUIRE_FALSE(pace.nextIsPunctual()); // it does not come back by itself

    for (int second = 0; second < 5; ++second) { // requests a second apart: 100 waits between two
        pace.work();
        for (int i = 0; i < 100; ++i) REQUIRE(pace.nextIsPunctual());
    }
    CHECK(punctualRun() == WaitPace::kPunctualWaits - 100); // starts again with each work, does not add up
}

TEST_CASE("requests a second apart keep the worker on time, a pause lets it go", "[p4-cch-007][perf]") {
    TestClient client;
    std::atomic<int> wanted{0};
    std::vector<Clock::time_point> looks; // worker only, read after stop()
    std::uint64_t sequence = 0;           // worker only
    looks.reserve(10'000);
    client.job = [&]() -> CachedRender* {
        looks.push_back(Clock::now());
        if (wanted.load() <= 0) return nullptr;
        wanted.fetch_sub(1);
        return makeEntry(15, sequence++, 64);
    };
    std::atomic<bool> run{true};
    std::vector<Clock::time_point> plain; // a thread that only sleeps: what the system makes of 10 ms
    plain.reserve(10'000);
    std::thread sleeper([&] {
        while (run.load()) {
            plain.push_back(Clock::now());
            std::this_thread::sleep_for(std::chrono::milliseconds(InstanceRenderThread::kIdleWaitMs));
        }
    });
    InstanceRenderThread thread;
    const bool started = thread.start(client);
    constexpr int kRequests = 3;
    std::vector<Clock::time_point> asked;
    std::size_t taken = 0;
    for (int i = 0; i < kRequests; ++i) {
        asked.push_back(Clock::now());
        wanted.fetch_add(1);
        std::this_thread::sleep_for(1000ms);
        taken += client.handoff().drain(client.cache());
    }
    std::this_thread::sleep_for(2500ms);
    const auto end = Clock::now();
    thread.stop(client);
    run.store(false);
    sleeper.join();
    REQUIRE(started);
    CHECK(taken == static_cast<std::size_t>(kRequests));

    // The median gap: a loaded machine ends some waits late.
    const auto medianGap = [](const std::vector<Clock::time_point>& at, Clock::time_point from, Clock::time_point to) {
        std::vector<double> gaps;
        for (std::size_t i = 1; i < at.size(); ++i)
            if (at[i - 1] >= from && at[i] <= to)
                gaps.push_back(std::chrono::duration<double, std::milli>(at[i] - at[i - 1]).count());
        std::sort(gaps.begin(), gaps.end());
        return gaps.size() < 3 ? 1000.0 : gaps[gaps.size() / 2]; // macOS ends a plain sleep up to 100 ms late
    };
    // The late half of each second: a worker whose short waits end too soon shows there.
    for (int i = 0; i < kRequests; ++i) {
        const auto t = asked[static_cast<std::size_t>(i)];
        const double gap = medianGap(looks, t + 500ms, t + 1000ms);
#if defined(__APPLE__)
        // Every wait of the worker is punctual there, whatever WaitPace says: 11.8 ms on average in CI.
        std::cout << "KM_READING active_gap_" << i << ' ' << gap << " ms none" << std::endl;
#else
        std::cout << "KM_READING active_gap_" << i << ' ' << gap << " ms max 12.5" << std::endl;
        CHECK(gap <= 12.5); // 15.6 with waits that end at a clock tick
#endif
    }
    const double idle = medianGap(looks, end - 700ms, end);
    const double sleep = medianGap(plain, end - 700ms, end);
    std::cout << "KM_READING quiet_gap " << idle << " ms none\nKM_READING quiet_sleeper_gap " << sleep << " ms none"
              << std::endl;
#if defined(_WIN32)
    // The punctual waits are over: the worker waits as a sleep does. Shows only where the clock ticks slowly.
    if (sleep >= 14.0) CHECK(idle >= 14.0);
#endif
}

TEST_CASE("stop() ends the idle wait at once", "[p4-cch-007][threads]") {
    // The worker sleeps up to 10 ms (up to 25.6 ms on Windows) between two looks. A stop() that waited
    // for the end of that sleep would take half of it on average, once per instance of a session.
    constexpr int kStops = 41;
    std::mt19937 rng(20'070'009u);
    InstanceRenderThread thread; // one object: what ends the wait has to work again after each start()
    const bool afterWork = GENERATE(false, true); // true: the punctual waits (WaitPace)
    std::vector<double> took;
    for (int i = 0; i < kStops; ++i) {
        TestClient client;
        client.produceNumbered(16, 64, afterWork ? 1 : 0);
        REQUIRE(thread.start(client));
        REQUIRE(waitUntil([&] { return client.calls.load() >= 3; })); // it waits between two calls by now
        std::this_thread::sleep_for(std::chrono::microseconds(rng() % 15000)); // any phase of the wait
        const std::uint64_t looked = client.calls.load();
        const auto before = Clock::now();
        thread.stop(client);
        took.push_back(std::chrono::duration<double, std::milli>(Clock::now() - before).count());
        REQUIRE(client.calls.load() <= looked + 1 + static_cast<std::uint64_t>(took.back() / 10.0));
    }
    std::sort(took.begin(), took.end());
    INFO("after work: " << afterWork << ", median stop " << took[took.size() / 2] << " ms, longest " << took.back() << " ms");
    CHECK(took[took.size() / 2] < 2.5); // the median: a loaded machine may preempt either thread now and then
}

namespace {

/// One idle thread's CPU readings, written by it and read after it was joined.
struct IdleWindow {
    double firstCpu = 0.0, lastCpu = 0.0;
    Clock::time_point firstWall{}, lastWall{};
    std::uint64_t calls = 0;
    double longestGapMs = 0.0; // between two calls
    double wallMs() const { return std::chrono::duration<double, std::milli>(lastWall - firstWall).count(); }
    double share() const { return (lastCpu - firstCpu) / wallMs(); }
    double wakeUs() const { return calls > 1 ? (lastCpu - firstCpu) * 1000.0 / static_cast<double>(calls - 1) : 0.0; }
};
/// One round: a slice of the idle worker and a slice of the control, one after the other.
struct IdlePair {
    IdleWindow worker, control;
};

/// Waits kIdleWaitMs and does nothing else, as cheaply as the system can and as punctually as it lets the
/// worker (D-459): macOS ends a plain sleep of a background process up to 100 ms late, but not a critical
/// kqueue timer, and that is what the worker waits on there. On Windows an
/// idle worker's waits end at a clock tick, as a plain sleep does.
class BareWait {
public:
#if defined(__APPLE__)
    BareWait() { REQUIRE(queue_ >= 0); }
    ~BareWait() { close(queue_); }
    BareWait(const BareWait&) = delete;
    BareWait& operator=(const BareWait&) = delete;
    void operator()() {
        struct kevent timer, ended;
        EV_SET(&timer, 1, EVFILT_TIMER, EV_ADD | EV_ONESHOT, NOTE_CRITICAL, InstanceRenderThread::kIdleWaitMs, nullptr);
        if (kevent(queue_, &timer, 1, &ended, 1, nullptr) == 1 && (ended.flags & EV_ERROR) == 0) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(InstanceRenderThread::kIdleWaitMs)); // shows as a late wake
    }

private:
    int queue_ = kqueue();
#else
    void operator()() { std::this_thread::sleep_for(std::chrono::milliseconds(InstanceRenderThread::kIdleWaitMs)); }
#endif
};

/// The readings of one idle thread, taken at each of its wakes. The first wakes of a new thread are not idle
/// ones and are left out. `extraCpuMs`: CPU time burnt at every `everyNth` wake (0: none).
std::function<CachedRender*()> idleReadings(IdleWindow& w, double extraCpuMs, std::uint64_t everyNth = 1) {
    return [&w, extraCpuMs, everyNth, skip = 3]() mutable -> CachedRender* {
        if (skip > 0) {
            --skip;
            return nullptr;
        }
        const auto now = Clock::now();
        if (w.calls > 0)
            w.longestGapMs = std::max(w.longestGapMs, std::chrono::duration<double, std::milli>(now - w.lastWall).count());
        w.lastCpu = km::bench::threadCpuMs();
        w.lastWall = now;
        if (w.calls++ == 0) {
            w.firstCpu = w.lastCpu;
            w.firstWall = w.lastWall;
        }
        while (extraCpuMs > 0.0 && w.calls % everyNth == 0 && km::bench::threadCpuMs() - w.lastCpu < extraCpuMs) {}
        return nullptr;
    };
}

/// An idle worker alone for a time.
IdleWindow measureWorker(std::chrono::milliseconds time, double extraCpuMs, std::uint64_t everyNth = 1) {
    IdleWindow w;
    TestClient client;
    client.job = idleReadings(w, extraCpuMs, everyNth);
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    std::this_thread::sleep_for(time);
    thread.stop(client);
#if defined(_WIN32)
    CHECK(client.priority.load() == THREAD_PRIORITY_BELOW_NORMAL);
#endif
    return w;
}

/// A thread that only waits, alone for a time, with the same readings.
IdleWindow measureControl(std::chrono::milliseconds time) {
    IdleWindow w;
    TestClient client;
    client.job = idleReadings(w, 0.0);
    std::atomic<bool> run{true};
    BareWait bareWait;
    std::thread thread([&] {
        while (run.load()) {
            (void)client.renderNext();
            bareWait();
        }
    });
    std::this_thread::sleep_for(time);
    run.store(false);
    thread.join();
    return w;
}

/// Worker and control in turn, never at the same time: side by side the cost of one probably shows up in the
/// other (D-459). The slices are short and the order changes every round, so a clock speed that drifts hits both.
std::vector<IdlePair> measureRounds(double extraCpuMs) {
    constexpr int kRounds = 20;
    constexpr auto kSlice = 300ms;
    std::vector<IdlePair> rounds;
    for (int i = 0; i < kRounds; ++i) {
        IdlePair pair;
        if (i % 2 == 0) pair.worker = measureWorker(kSlice, extraCpuMs);
        pair.control = measureControl(kSlice);
        if (i % 2 != 0) pair.worker = measureWorker(kSlice, extraCpuMs);
        rounds.push_back(pair);
    }
    return rounds;
}

/// Two seconds of the worker on end, then of the control.
IdlePair measureLong(double extraCpuMs, std::uint64_t everyNth) {
    IdlePair pair;
    pair.worker = measureWorker(2150ms, extraCpuMs, everyNth);
    pair.control = measureControl(2150ms);
    return pair;
}

/// Wakes per ms.
double wakeRate(const IdleWindow& w) { return static_cast<double>(w.calls - 1) / w.wallMs(); }

/// Several slices of one thread as one reading; the time between them does not count.
IdleWindow joined(const std::vector<IdlePair>& rounds, IdleWindow IdlePair::* side) {
    IdleWindow sum;
    sum.calls = 1; // n calls span n - 1 waits, in every slice
    for (const IdlePair& pair : rounds) {
        const IdleWindow& w = pair.*side;
        if (w.calls < 2) continue;
        sum.calls += w.calls - 1;
        sum.lastCpu += w.lastCpu - w.firstCpu;
        sum.lastWall += w.lastWall - w.firstWall;
        sum.longestGapMs = std::max(sum.longestGapMs, w.longestGapMs);
    }
    return sum;
}

/// The control only measures what a wake costs if it wakes as often as the worker. One that wakes n percent
/// less often reads n percent too low, which is only harder on the worker; judgedShare() takes the other
/// direction out.
bool wakeEquallyOften(const IdleWindow& worker, const IdleWindow& control) {
    const double w = wakeRate(worker), c = wakeRate(control);
    return std::abs(w - c) <= 0.1 * std::max(w, c);
}

bool wakeEquallyOften(const std::vector<IdlePair>& rounds) {
    return wakeEquallyOften(joined(rounds, &IdlePair::worker), joined(rounds, &IdlePair::control));
}

using km::test::IdleCost;
using km::test::kIdleShare;

/// Waking from a 10 ms sleep costs CPU time whoever does it (about 25 us, 0.2 percent of a core, on some
/// virtual machines). Where the control stays under the limit the worker must too (the contract's figure);
/// elsewhere the worker may cost at most that figure more than the control. On a shared runner: idleCost().
///
/// One window of the worker. It holds every cost, also one that comes once a second. A control that woke
/// more often is scaled down to the worker's rate, or it would pay for wakes the worker never made; it is
/// never scaled up.
IdleCost judgedCost(const IdleWindow& worker, const IdleWindow& control, bool reportOnly) {
    return km::test::idleCost(worker.share(), control.share() * std::min(1.0, wakeRate(worker) / wakeRate(control)),
                              reportOnly);
}
double judgedShare(const IdleWindow& worker, const IdleWindow& control) {
    return judgedCost(worker, control, false).value;
}

/// The rounds in which both slices hold enough wakes to say something.
std::vector<IdlePair> usable(const std::vector<IdlePair>& rounds) {
    std::vector<IdlePair> good;
    std::copy_if(rounds.begin(), rounds.end(), std::back_inserter(good),
                 [](const IdlePair& pair) { return pair.worker.calls >= 8u && pair.control.calls >= 8u; });
    return good;
}

/// The median of the rounds: a slice that something else disturbed does not decide. It is blind to a cost
/// that misses most slices; that is what the window above is for.
IdleCost judgedCost(const std::vector<IdlePair>& rounds, bool reportOnly) {
    if (rounds.empty()) return {};
    IdleCost cost = judgedCost(joined(rounds, &IdlePair::worker), joined(rounds, &IdlePair::control), reportOnly);
    const auto median = [&rounds](bool whole) {
        std::vector<double> shares;
        for (const IdlePair& pair : rounds)
            shares.push_back(whole ? pair.worker.share() : judgedCost(pair.worker, pair.control, false).added);
        std::sort(shares.begin(), shares.end());
        const std::size_t half = shares.size() / 2;
        return shares.size() % 2 != 0 ? shares[half] : 0.5 * (shares[half - 1] + shares[half]);
    };
    cost.added = median(false);
    cost.value = cost.whole ? median(true) : cost.added;
    return cost;
}
double judgedShare(const std::vector<IdlePair>& rounds) { return judgedCost(rounds, false).value; }

/// True on a machine that is not the reference machine (D-140, D-615).
bool sharedRunner() { return km::bench::reportOnly(km::test::envValue("KM_BENCH_REPORT_ONLY").c_str()); }

/// The cost per wake of every round, for the log: worker/control in us.
std::string roundsText(const std::vector<IdlePair>& rounds) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(1);
    for (const IdlePair& pair : rounds) text << ' ' << pair.worker.wakeUs() << '/' << pair.control.wakeUs();
    return text.str();
}

} // namespace

TEST_CASE("the worker is quiet and low priority", "[p4-cch-007][perf]") {
    (void)km::bench::threadCpuMs(); // calibrates once (Windows) on this thread, not on the worker

    // The rounds: precise for a cost at every wake. A machine that changes its speed may fail one measurement;
    // two in a row are the worker.
    const bool shared = sharedRunner();
    std::vector<IdlePair> rounds;
    IdleCost extra;
    int measured = 0;
    while (measured < 2 && !(extra.used() < 1.0)) {
        ++measured;
        const std::vector<IdlePair> next = usable(measureRounds(0.0));
        const IdleCost judged = judgedCost(next, shared);
        if (measured == 1 || judged.used() < extra.used()) rounds = next;
        if (judged.used() < extra.used()) extra = judged;
    }
    const IdleWindow worker = joined(rounds, &IdlePair::worker), control = joined(rounds, &IdlePair::control);

    // Two seconds on end, as in the contract, next to two of the control. One such pair scatters more: the
    // best of five counts. A pair counts only when both wake equally often: a worker that polls more slowly
    // after a while is no cheaper worker (D-420).
    constexpr int kAttempts = 5;
    IdlePair idle;
    IdleCost longExtra;
    int attempts = 0, compared = 0;
    while (attempts < kAttempts && !(longExtra.used() < 1.0)) {
        ++attempts;
        const IdlePair pair = measureLong(0.0, 1);
        const bool polls = pair.worker.wallMs() >= 1900.0 && pair.worker.calls >= 40u && pair.control.calls >= 40u;
        const bool comparable = polls && wakeEquallyOften(pair.worker, pair.control);
        compared += comparable ? 1 : 0;
        const IdleCost judged = comparable ? judgedCost(pair.worker, pair.control, shared) : IdleCost{};
        if (attempts == 1 || !polls || judged.used() < longExtra.used()) idle = pair;
        if (judged.used() < longExtra.used()) longExtra = judged;
        if (!polls) break; // reported below, after the readings
    }
    // For the CI job log (scripts/print_readings.py): name, value, unit, limit, one reading per line. Straight
    // to stdout and first: ctest may keep only the first 1024 bytes of a passing test's output, and a WARN
    // wraps at 80 columns under a header.
    const char* const reportOnly = km::test::allocCounterActive() ? "" : " (report only)";
    std::cout << "KM_READING idle_extra " << extra.value * 100.0 << " percent max " << extra.limit * 100.0 << reportOnly
              << "\nKM_READING idle_measured " << measured << " times max 2"
              << "\nKM_READING idle_long_extra " << longExtra.value * 100.0 << " percent max " << longExtra.limit * 100.0 << reportOnly
              << "\nKM_READING idle_attempts " << attempts << " attempts max " << kAttempts
              << "\nKM_READING idle_compared " << compared << " attempts min 1"
              << "\nKM_READING idle_long_worker " << idle.worker.share() * 100.0 << " percent "
              << (shared ? "reported, on the reference machine max 0.05" : "none")
              << "\nKM_READING idle_long_sleeper " << idle.control.share() * 100.0 << " percent none"
              << "\nKM_READING idle_long_wake " << idle.worker.wakeUs() << " us none"
              << "\nKM_READING idle_calls " << idle.worker.calls << " calls min 40"
              << "\nKM_READING idle_gap " << idle.worker.longestGapMs << " ms none"
              << "\nKM_READING idle_wake " << worker.wakeUs() << " us none"
              << "\nKM_READING idle_sleeper_wake " << control.wakeUs() << " us none"
              << "\nKM_READING idle_rate " << wakeRate(worker) * 1000.0 << " per s none"
              << "\nKM_READING idle_sleeper_rate " << wakeRate(control) * 1000.0 << " per s none"
              << "\nKM_READING idle_rounds" << roundsText(rounds) << std::endl;
    REQUIRE(rounds.size() >= 15u); // of 20
    REQUIRE(idle.worker.wallMs() >= 1900.0); // it still polls after two idle seconds
    REQUIRE(idle.worker.calls >= 40u);
    REQUIRE(idle.control.calls >= 40u);
    CHECK(wakeRate(worker) <= km::test::kMostPollsPerMs);
    CHECK(wakeRate(idle.worker) <= km::test::kMostPollsPerMs);
    // Hard in plain builds, report only under sanitizers (they run slow), as the other timing gates.
    if (km::test::allocCounterActive()) {
        CHECK(wakeEquallyOften(rounds));
        CHECK(compared >= 1);
        CHECK(extra.used() < 1.0);
        CHECK(longExtra.used() < 1.0);
    }
}

TEST_CASE("the idle check sees a costly wake and a control that wakes at another rate", "[p4-cch-007][perf]") {
    (void)km::bench::threadCpuMs();
    // 20 us more per wake: 0.13 percent of a core on Windows' 15.6 ms tick, 0.2 elsewhere.
    const std::vector<IdlePair> planted = usable(measureRounds(0.020));
    const double judged = judgedShare(planted);
    // 1 ms at every 40th wake, 0.1 percent or more: most slices do not hold it, two seconds on end do.
    // One pair scatters: the middle one of three counts.
    double three[3], threeShared[3]; // of the limit, as on a shared runner (D-615)
    for (std::size_t i = 0; i < 3; ++i) {
        const IdlePair sparse = measureLong(1.0, 40);
        three[i] = judgedShare(sparse.worker, sparse.control);
        threeShared[i] = judgedCost(sparse.worker, sparse.control, true).used();
    }
    std::sort(std::begin(threeShared), std::end(threeShared));
    std::sort(std::begin(three), std::end(three));
    const double rare = three[1];
    const char* const reportOnly = km::test::allocCounterActive() ? "" : " (report only)";
    std::cout << "KM_READING idle_planted_extra " << judged * 100.0 << " percent min " << kIdleShare * 100.0 << reportOnly
              << "\nKM_READING idle_planted_rare_extra " << rare * 100.0 << " percent min " << kIdleShare * 100.0 << reportOnly
              << "\nKM_READING idle_planted_wake " << joined(planted, &IdlePair::worker).wakeUs() << " us none"
              << "\nKM_READING idle_planted_sleeper_wake " << joined(planted, &IdlePair::control).wakeUs() << " us none"
              << "\nKM_READING idle_planted_rounds" << roundsText(planted) << std::endl;
    REQUIRE(planted.size() >= 15u);
    if (km::test::allocCounterActive()) {
        CHECK(wakeEquallyOften(planted));
        CHECK(judged >= kIdleShare);
        CHECK(rare >= kIdleShare);
        CHECK(judgedCost(planted, true).used() >= 1.0);
        CHECK(threeShared[1] >= 1.0);
    }

    const auto made = [](std::uint64_t calls, double wakeUs) {
        IdleWindow w;
        w.calls = calls;
        w.lastWall = w.firstWall + 2000ms;
        w.lastCpu = static_cast<double>(calls - 1) * wakeUs / 1000.0;
        return w;
    };
    using Rounds = std::vector<IdlePair>;
    // The counts of the macOS runs: 174 calls against a sleeper's 36, and a worker that is late itself.
    CHECK_FALSE(wakeEquallyOften(Rounds{{made(174, 20.0), made(36, 20.0)}}));
    CHECK_FALSE(wakeEquallyOften(made(88, 20.0), made(210, 20.0))); // slower polling after a while
    CHECK_FALSE(wakeEquallyOften(Rounds{{made(36, 20.0), made(174, 20.0)}}));
    CHECK(wakeEquallyOften(Rounds{{made(164, 20.0), made(174, 20.0)}}));

    // 28.5 us per wake against 20: 0.065 percent too much at 157 calls in two seconds. A control that woke
    // 174 times must not hide it; one that woke less often may only make it look worse.
    for (const std::uint64_t controlCalls : {174u, 157u, 145u}) {
        const Rounds rounds{{made(157, 28.5), made(controlCalls, 20.0)}};
        INFO("control calls " << controlCalls);
        CHECK(wakeEquallyOften(rounds));
        CHECK(judgedShare(rounds) > 0.00066);
    }

    // A machine whose speed drifts and slices that something else disturbed: neither hides 8.5 us per wake
    // nor makes a good worker fail.
    for (const double extraUs : {0.0, 8.5}) {
        Rounds rounds;
        for (int i = 0; i < 20; ++i) {
            const double wake = 20.0 + i; // 20 to 39 us
            rounds.push_back({made(157, wake + extraUs + (i % 7 == 3 ? 60.0 : 0.0)), made(157, wake + (i % 7 == 5 ? 60.0 : 0.0))});
        }
        INFO("extra " << extraUs << " us, judged " << judgedShare(rounds) * 100.0 << " percent");
        CHECK((judgedShare(rounds) >= kIdleShare) == (extraUs > 0.0));
    }
    // Where the control stays under the limit the worker's own share counts, with disturbed slices too.
    Rounds cheap(20, {made(130, 7.0), made(130, 6.0)});
    for (std::size_t i = 0; i < 6; ++i) cheap[i].worker = made(130, 40.0);
    CHECK(judgedShare(cheap) == made(130, 7.0).share());
    // A slice that hardly ran is left out, and nothing at all is not a pass.
    cheap[0].worker = made(1, 0.0);
    CHECK(usable(cheap).size() == 19u);
    CHECK(judgedShare(usable(Rounds{{IdleWindow{}, IdleWindow{}}})) == 1.0);
    CHECK(judgedShare(Rounds{{made(130, 8.0), made(130, 6.0)}}) == made(130, 8.0).share());

    // The two modes (D-615). Windows CI, 64 wakes a second: 0.0513 percent over a sleeper of 0.0375 is over
    // the budget, and the worker's own 0.0138 is inside its half. 4 us more per wake are not.
    const auto fits = [](const IdleWindow& worker, const IdleWindow& control, bool shared) {
        const bool window = judgedCost(worker, control, shared).used() < 1.0;
        CHECK((judgedCost(Rounds{{worker, control}}, shared).used() < 1.0) == window);
        return window;
    };
    CHECK_FALSE(fits(made(129, 8.02), made(129, 5.86), false));
    CHECK(fits(made(129, 8.02), made(129, 5.86), true));
    CHECK_FALSE(fits(made(129, 9.86), made(129, 5.86), true));
    CHECK_FALSE(fits(made(129, 5.86), made(129, std::nan("")), true));
    CHECK_FALSE(fits(made(129, std::nan("")), made(129, 5.86), true));
    CHECK_FALSE(judgedCost(Rounds{}, true).used() < 1.0);
    for (const bool shared : {false, true}) { // the sleeper alone is over the budget: as before
        CHECK(fits(made(201, 45.0), made(201, 41.0), shared));
        CHECK_FALSE(fits(made(201, 47.0), made(201, 41.0), shared));
    }
}

TEST_CASE("a worker holding a result does not spin", "[p4-cch-007][perf]") {
    requireHandoffWorks();
    (void)km::bench::threadCpuMs();
    TestClient client(RenderCache::kDefaultCapBytes, 1, 4);
    std::array<double, 3> cpu{}; // worker only, read after stop()
    std::array<Clock::time_point, 3> at{};
    std::uint64_t call = 0;
    client.job = [&]() -> CachedRender* {
        if (call >= 3) return nullptr;
        cpu[call] = km::bench::threadCpuMs();
        at[call] = Clock::now();
        return makeEntry(15, call++, 16);
    };
    InstanceRenderThread thread;
    REQUIRE(thread.start(client));
    REQUIRE(waitUntil([&] { return client.calls.load() >= 2; })); // one queued, one held
    std::this_thread::sleep_for(1000ms);
    const std::size_t taken = client.handoff().drain(client.cache());
    REQUIRE((taken == 1u || taken == 2u)); // two when the worker retries during this drain
    REQUIRE(waitUntil([&] { return client.calls.load() >= 3; }));
    thread.stop(client);
    const double wallMs = std::chrono::duration<double, std::milli>(at[2] - at[1]).count();
    REQUIRE(wallMs >= 900.0);
    // A busy loop would take close to the whole second; a timed wait takes about
    // a millisecond.
    if (km::test::allocCounterActive()) CHECK((cpu[2] - cpu[1]) / wallMs < 0.02);
}

// ---- row 7 -------------------------------------------------------------------------------------

TEST_CASE("instances do not share queues", "[p4-cch-007][threads]") {
    constexpr std::size_t kFrames = 64;
    requireHandoffWorks();
    const std::size_t capBytes = 32 * CachedRender::bytesFor(kFrames, 1);

    struct Instance {
        std::unique_ptr<TestClient> client;
        InstanceRenderThread thread;
        std::uint64_t arrivals = 0; // audio thread's, read after the join
        std::uint64_t missing = 0;
        std::uint64_t foreign = 0;
    };
    std::array<Instance, 2> instances; // each client is declared before its executor, so outlives it
    std::atomic<bool> run{true};
    for (std::size_t n = 0; n < instances.size(); ++n) {
        instances[n].client = std::make_unique<TestClient>(capBytes);
        instances[n].client->produceNumbered(21 + n, kFrames, ~std::uint64_t{0});
    }
    // Workers stop before the clients go, also when a check below throws.
    struct StopAll {
        std::array<Instance, 2>& all;
        void operator()() {
            for (Instance& it : all) it.thread.stop(*it.client);
        }
        ~StopAll() { (*this)(); }
    } stopAll{instances};
    for (Instance& it : instances) REQUIRE(it.thread.start(*it.client));

    std::vector<std::thread> audio;
    for (std::size_t n = 0; n < instances.size(); ++n) {
        audio.emplace_back([&, n] {
            Instance& it = instances[n];
            const std::uint64_t own = 21 + n;
            const std::uint64_t other = 21 + (1 - n);
            const auto block = [&]() noexcept KM_REALTIME {
                RenderHandoff& handoff = it.client->handoff();
                RenderCache& cache = it.client->cache();
                const std::size_t taken = handoff.drain(cache);
                for (std::uint64_t s = it.arrivals; s < it.arrivals + taken; ++s) {
                    const CachedRender* entry = cache.find(tagKey(own, s));
                    if (entry == nullptr || entry->samples()[0] != static_cast<float>(own)) ++it.missing;
                    if (cache.find(tagKey(other, s)) != nullptr) ++it.foreign;
                }
                it.arrivals += taken;
                return taken;
            };
            while (run.load(std::memory_order_relaxed)) {
                if (block() == 0) std::this_thread::yield();
            }
        });
    }
    std::this_thread::sleep_for(1000ms);
    run.store(false);
    for (std::thread& t : audio) t.join();
    stopAll();

    for (const Instance& it : instances) {
        const std::uint64_t produced = it.client->produced.load();
        INFO("arrivals " << it.arrivals << " of " << produced << " produced");
        CHECK(it.arrivals >= 100u);
        CHECK(it.missing == 0u);
        CHECK(it.foreign == 0u);
        CHECK(it.arrivals <= produced);
        CHECK(produced - it.arrivals <= RenderHandoff::kDefaultQueueCapacity + 1); // queued or held
        CHECK_FALSE(it.client->secondThread.load());
        CHECK_FALSE(it.client->overlapped.load());
    }
}
