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

// D-139: cases of layouts the D-139 rule rejects stay in BM_WorstCaseKick2s on an explicit
// known-over list. Each entry carries a cost bound (worst confirmed reading + 10%) and a BLOCKERS
// link. On the reference machine the gate exits 0 only when nothing outside the list is over the
// share, and fails when a listed case exceeds its bound.
TEST_CASE("the known-over list names the rejected layouts with a bound and a BLOCKERS link", "[bench-gate]") {
    using km::bench::findKnownOver;
    using km::bench::kKnownOver;
    using km::bench::kKnownOverMargin;
    STATIC_REQUIRE(kKnownOverMargin == 1.10);
    // [diode asym 0.5, hard clip]: worst confirmed reading of the fixer's run (154.2 ms) and the
    // reviewer's run (161.3 ms), PR #7 round 5.
    const auto* diodeClip = findKnownOver("[diode asym 0.5, hard clip]");
    REQUIRE(diodeClip != nullptr);
    CHECK(diodeClip->worstConfirmedMs == 161.3);
    CHECK(diodeClip->boundMs() == 161.3 * 1.10);
    for (const char* name : {"[diode asym 0.5, tanh unity]", "[diode asym 0.5, diode asym 0.5]", "[tanh, tanh]"}) {
        INFO(name);
        CHECK(findKnownOver(name) != nullptr);
    }
    for (const auto& k : kKnownOver) {
        INFO(k.caseName);
        CHECK(k.worstConfirmedMs > 120.0);
        CHECK(k.boundMs() == k.worstConfirmedMs * kKnownOverMargin);
        CHECK(k.blockers.starts_with("docs/BLOCKERS.md"));
        CHECK(findKnownOver(k.caseName) == &k);
    }
    // Layouts the rule accepts are not on the list, and the lookup is exact.
    CHECK(findKnownOver("[tanh, hard clip]") == nullptr);
    CHECK(findKnownOver("[waveshaper atan, hard clip]") == nullptr);
    CHECK(findKnownOver("diode asym 0.5") == nullptr);
    CHECK(findKnownOver("tanh") == nullptr);
    CHECK(findKnownOver("") == nullptr);
}

TEST_CASE("a listed case fails the gate only above its bound; any other case above the share", "[bench-gate]") {
    using km::bench::caseVerdict;
    using km::bench::CaseVerdict;
    using km::bench::confirmThreshold;
    using km::bench::failsGate;
    using km::bench::KnownOver;
    constexpr KnownOver listed{"x", 150.0, "docs/BLOCKERS.md#x"};
    constexpr double share = 120.0;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    // Not listed: over the share fails.
    CHECK(caseVerdict(100.0, share, nullptr) == CaseVerdict::Under);
    CHECK(caseVerdict(120.0, share, nullptr) == CaseVerdict::Under);
    CHECK(caseVerdict(120.1, share, nullptr) == CaseVerdict::Over);
    CHECK(caseVerdict(nan, share, nullptr) == CaseVerdict::Over);
    // Listed: over the share but inside its bound passes; above the bound fails.
    CHECK(caseVerdict(100.0, share, &listed) == CaseVerdict::Under);
    CHECK(caseVerdict(140.0, share, &listed) == CaseVerdict::KnownOver);
    CHECK(caseVerdict(listed.boundMs(), share, &listed) == CaseVerdict::KnownOver);
    CHECK(caseVerdict(listed.boundMs() + 0.1, share, &listed) == CaseVerdict::OverBound);
    CHECK(caseVerdict(nan, share, &listed) == CaseVerdict::OverBound);
    CHECK_FALSE(failsGate(CaseVerdict::Under));
    CHECK_FALSE(failsGate(CaseVerdict::KnownOver));
    CHECK(failsGate(CaseVerdict::OverBound));
    CHECK(failsGate(CaseVerdict::Over));
    // The confirming re-measure (D-125) starts above the share, or above a listed case's bound.
    CHECK(confirmThreshold(share, nullptr) == share);
    CHECK(confirmThreshold(share, &listed) == listed.boundMs());
    // Exit code on the reference machine: only failing verdicts count; report only exits 0.
    int failures = 0;
    for (double ms : {100.0, 140.0, 160.0}) failures += failsGate(caseVerdict(ms, share, &listed)) ? 1 : 0;
    CHECK(km::bench::exitCode(failures, false) == 0);
    failures += failsGate(caseVerdict(121.0, share, nullptr)) ? 1 : 0;
    CHECK(km::bench::exitCode(failures, false) == 1);
    CHECK(km::bench::exitCode(failures, true) == 0);
}

TEST_CASE("report-only over-share readings are labelled unconfirmed", "[bench-gate]") {
    using km::bench::knownOverLabel;
    using km::bench::overLabel;
    CHECK(overLabel(false) == "OVER BUDGET");
    CHECK(overLabel(true) == "OVER BUDGET (unconfirmed, report only)");
    CHECK(knownOverLabel(false) == "KNOWN OVER");
    CHECK(knownOverLabel(true) == "KNOWN OVER (unconfirmed, report only)");
}
