// The worker pool of the aliasing sweeps and grids (KickBandTone.h: onWorkersWithState, onWorkers,
// aliasedPerTone) on a tiny grid. The sweeps themselves are too slow for TSan and are not labelled
// [threads], so these tests are what keeps the pool race-checked (D-320). Every result is also
// compared with a run on the calling thread, bit for bit.
#include "KickBandTone.h"
#include "dsp/NonlinearStage.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

namespace {

std::size_t expectedThreads(std::size_t jobs) {
    return std::min<std::size_t>(std::max(1u, std::min(std::thread::hardware_concurrency(), 16u)), jobs);
}

/// Waits until `wanted` callers have arrived, for at most 10 s. Relaxed on purpose: it makes the
/// jobs overlap without ordering their memory accesses, so TSan still sees a race between them.
bool meet(std::atomic<std::size_t>& arrived, std::size_t wanted) {
    arrived.fetch_add(1, std::memory_order_relaxed);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (arrived.load(std::memory_order_relaxed) < wanted) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::yield();
    }
    return true;
}

bool sameBits(const std::vector<double>& a, const std::vector<double>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0;
}

} // namespace

TEST_CASE("sweep worker pool: every job runs exactly once, concurrently, into its own slot", "[workers][threads]") {
    for (const std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{97}}) {
        const std::size_t threads = expectedThreads(n);
        std::vector<int> runs(n, 0); // plain ints: a job handed to two threads is a race
        std::vector<std::size_t> out(n, 0);
        std::atomic<std::size_t> arrived{0};
        std::atomic<int> alone{0};
        km::test::onWorkers(n, [&](std::size_t j) {
            // The first `threads` jobs can only all be running if each has its own thread.
            if (j < threads && !meet(arrived, threads)) alone.fetch_add(1);
            ++runs[j];
            out[j] = j * j + 1;
        });
        INFO(n << " jobs on " << threads << " threads");
        CHECK(alone.load() == 0);
        for (std::size_t j = 0; j < n; ++j) {
            CHECK(runs[j] == 1);
            CHECK(out[j] == j * j + 1);
        }
    }
}

TEST_CASE("sweep worker pool: each thread keeps its own worker state", "[workers][threads]") {
    constexpr std::size_t kJobs = 64;
    const std::size_t threads = expectedThreads(kJobs);
    std::vector<std::size_t> owner(kJobs, 0);
    std::vector<std::size_t> seen(kJobs, 0); // jobs the same state had run before this one
    std::atomic<std::size_t> states{0};
    std::atomic<std::size_t> arrived{0};
    km::test::onWorkersWithState(kJobs, [&] {
        return [&, id = states.fetch_add(1), count = std::size_t{0}](std::size_t j) mutable {
            if (j < threads) (void)meet(arrived, threads);
            owner[j] = id;
            seen[j] = count++;
        };
    });
    CHECK(states.load() == threads);
    std::vector<std::size_t> perState(threads, 0);
    for (std::size_t j = 0; j < kJobs; ++j) {
        REQUIRE(owner[j] < threads);
        CHECK(seen[j] == perState[owner[j]]++);
    }
}

TEST_CASE("sweep worker pool: a tiny tone grid reads the same as a serial run, twice", "[workers][threads]") {
    using Group = km::dsp::NonlinearStage<km::dsp::ShaperStage<km::dsp::shape::Tanh>>;
    constexpr std::size_t kFrame = 1024, kSettle = 1024, kBlock = 64;
    constexpr double kSr = 48000.0;
    std::vector<std::size_t> bins;
    for (std::size_t b = 3; b < 50; b += 2) bins.push_back(b);

    auto g = std::make_unique<Group>();
    g->stage<0>().setDrive(8.0f);
    g->prepare(kSr, static_cast<int>(kBlock), km::dsp::RenderQuality::Reference);

    std::vector<double> serial;
    {
        const auto own = std::make_unique<Group>(*g);
        std::vector<float> x;
        for (const std::size_t bin : bins) {
            km::test::renderTone(*own, bin, kFrame, kSettle, kBlock, x);
            serial.push_back(km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr));
        }
    }
    // The readings must tell the tones apart, or a pool that mixes slots up would pass.
    REQUIRE(serial.front() != serial.back());

    const std::vector<double> first = km::test::aliasedPerTone(*g, bins, kFrame, kSettle, kBlock, kSr);
    const std::vector<double> second = km::test::aliasedPerTone(*g, bins, kFrame, kSettle, kBlock, kSr);
    CHECK(sameBits(first, serial));
    CHECK(sameBits(second, serial));
}
