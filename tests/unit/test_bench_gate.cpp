// km_bench exit policy (D-140): over-budget runs fail the process on the reference machine, and are
// printed but exit 0 when KM_BENCH_REPORT_ONLY=1 (bench.yml sets it on shared CI runners).
#include "BenchGate.h"
#include "ThreadCpuTime.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <limits>
#include <thread>

using km::bench::exitCode;
using km::bench::reportOnly;

TEST_CASE("km_bench is report only exactly when KM_BENCH_REPORT_ONLY is 1", "[bench-gate]") {
    CHECK(reportOnly("1"));
    CHECK_FALSE(reportOnly(nullptr)); // unset: the reference machine gates
    CHECK_FALSE(reportOnly(""));
    CHECK_FALSE(reportOnly("0"));
    CHECK_FALSE(reportOnly("10"));
    CHECK_FALSE(reportOnly("true"));
}

TEST_CASE("km_bench exits 1 on over-budget runs unless report only", "[bench-gate]") {
    CHECK(exitCode(0, false) == 0);
    CHECK(exitCode(1, false) == 1);
    CHECK(exitCode(20, false) == 1);
    CHECK(exitCode(0, true) == 0);
    CHECK(exitCode(1, true) == 0);
    CHECK(exitCode(20, true) == 0);
}

// Gate method (D-125): a case reads thread CPU time (so time the thread spends preempted by other
// load does not count), and a reading over the share is re-measured before it counts.
TEST_CASE("an over-share reading is re-measured before it counts", "[bench-gate]") {
    using km::bench::confirmedBest;
    int calls = 0;
    // Under the share: no re-measure.
    CHECK(confirmedBest(100.0, 120.0, 2, [&] { ++calls; return 50.0; }) == 100.0);
    CHECK(calls == 0);
    CHECK(confirmedBest(120.0, 120.0, 2, [&] { ++calls; return 50.0; }) == 120.0); // at the share: under
    CHECK(calls == 0);
    // Over, then under on the first re-measure: the case is under (its best reading).
    CHECK(confirmedBest(130.0, 120.0, 2, [&] { ++calls; return 110.0; }) == 110.0);
    CHECK(calls == 1);
    // Over on every round: still over, at the best of all readings.
    calls = 0;
    const double reads[] = {125.0, 121.0};
    CHECK(confirmedBest(130.0, 120.0, 2, [&] { return reads[calls++]; }) == 121.0);
    CHECK(calls == 2);
    // A re-measure that reads higher does not raise the best.
    calls = 0;
    CHECK(confirmedBest(130.0, 120.0, 1, [&] { ++calls; return 140.0; }) == 130.0);
    CHECK(calls == 1);
    // NaN counts as over: re-measured.
    calls = 0;
    CHECK(confirmedBest(std::numeric_limits<double>::quiet_NaN(), 120.0, 2, [&] { ++calls; return 90.0; }) == 90.0);
    CHECK(calls == 1);
    // No rounds: the first reading stands.
    CHECK(confirmedBest(130.0, 120.0, 0, [&] { return 1.0; }) == 130.0);
}

// D-127: the confirming re-measure only decides a gate. With KM_BENCH_REPORT_ONLY=1 (shared CI
// runners, where every reference case reads over the share) nothing is decided, so it is skipped
// and the job stays inside its time limit; on the reference machine every round still runs.
TEST_CASE("the confirming re-measure runs only when the gate decides", "[bench-gate]") {
    using km::bench::confirmRounds;
    CHECK(confirmRounds(2, false) == 2);
    CHECK(confirmRounds(0, false) == 0);
    CHECK(confirmRounds(2, true) == 0);
    CHECK(confirmRounds(5, true) == 0);
}

// Runs serially under ctest ([timing], tests/CMakeLists.txt, D-128): it compares the thread clock
// with wall time.
TEST_CASE("thread CPU time counts running time, not sleeping", "[bench-gate][timing]") {
    using km::bench::threadCpuMs;
    using clock = std::chrono::steady_clock;
    double prev = threadCpuMs();
    for (int i = 0; i < 1000; ++i) {
        const double t = threadCpuMs();
        CHECK(t >= prev);
        prev = t;
    }
    // Busy for 40 ms of wall time: the thread clock advances by up to that (less if preempted).
    const double c0 = threadCpuMs();
    const auto w0 = clock::now();
    volatile double sink = 0.0;
    while (clock::now() - w0 < std::chrono::milliseconds(40)) sink = sink + 1.0;
    const double busyCpu = threadCpuMs() - c0;
    const double busyWall = std::chrono::duration<double, std::milli>(clock::now() - w0).count();
    CHECK(busyCpu > 0.25 * busyWall);
    CHECK(busyCpu < 1.1 * busyWall + 2.0);
    // Asleep for 60 ms: the thread clock hardly moves.
    const double s0 = threadCpuMs();
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    CHECK(threadCpuMs() - s0 < 10.0);
}
