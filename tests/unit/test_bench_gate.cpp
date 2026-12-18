// km_bench exit policy (D-140): over-budget runs fail the process on the reference machine, and are
// printed but exit 0 when KM_BENCH_REPORT_ONLY=1 (bench.yml sets it on shared CI runners).
#include "BenchGate.h"
#include "ThreadCpuTime.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <limits>
#include <thread>
#include <vector>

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

// D-166 (amends D-125, PR #7 round 6): a case still over after its immediate rounds is confirmed
// again at the end of the pass, in rounds separated by a growing back-off, so a load burst of
// several seconds cannot fail it.
TEST_CASE("the end-of-pass confirmation is time-separated and fails only cases over in every round", "[bench-gate]") {
    using km::bench::confirmDeferred;
    using km::bench::deferredBackoffSeconds;
    using km::bench::kDeferredConfirmRounds;
    using km::bench::PendingCase;
    STATIC_REQUIRE(kDeferredConfirmRounds == 3);
    STATIC_REQUIRE(deferredBackoffSeconds(1) == 10.0);
    STATIC_REQUIRE(deferredBackoffSeconds(2) == 30.0);
    STATIC_REQUIRE(deferredBackoffSeconds(3) == 90.0);
    // Three pending cases: a burst (under in round 2), a real regression (over in every round) and
    // a listed case over its bound that clears in round 1. Waits happen before each round, and a
    // case is measured once per round only while it is still over.
    PendingCase cases[] = {{156.2, 120.0}, {130.0, 120.0}, {250.0, 245.5}};
    const double reads[3][3] = {{140.0, 95.0, 0.0}, {128.0, 125.0, 131.0}, {240.0, 0.0, 0.0}};
    int calls[3] = {0, 0, 0};
    std::vector<double> waits;
    std::vector<std::size_t> order;
    const int over = confirmDeferred(
        cases, 3, kDeferredConfirmRounds, [&](double s) { waits.push_back(s); },
        [&](std::size_t i) {
            order.push_back(i);
            return reads[i][calls[i]++];
        });
    CHECK(over == 1);
    CHECK_FALSE(cases[0].over);
    CHECK(cases[0].bestMs == 95.0);
    CHECK(cases[1].over);
    CHECK(cases[1].bestMs == 125.0); // lowest reading kept
    CHECK_FALSE(cases[2].over);
    CHECK(cases[2].bestMs == 240.0);
    CHECK(waits == std::vector<double>{10.0, 30.0, 90.0});
    CHECK(order == std::vector<std::size_t>{0, 1, 2, 0, 1, 1}); // round-major, cleared cases skipped
    CHECK(calls[0] == 2);
    CHECK(calls[1] == 3);
    CHECK(calls[2] == 1);
    // Nothing pending, or every case already under: no wait and no measure.
    PendingCase under[] = {{100.0, 120.0}};
    int measured = 0;
    waits.clear();
    CHECK(confirmDeferred(under, 1, 3, [&](double s) { waits.push_back(s); }, [&](std::size_t) { ++measured; return 0.0; }) == 0);
    CHECK(waits.empty());
    CHECK(measured == 0);
    // Report-only mode decides nothing (D-127): zero rounds, so a pending case stays over without
    // a wait; km_bench never builds the pending list there.
    PendingCase nan[] = {{std::numeric_limits<double>::quiet_NaN(), 120.0}};
    CHECK(km::bench::confirmRounds(kDeferredConfirmRounds, true) == 0);
    CHECK(confirmDeferred(nan, 1, km::bench::confirmRounds(kDeferredConfirmRounds, true), [&](double s) { waits.push_back(s); },
                          [&](std::size_t) { return 0.0; }) == 1);
    CHECK(waits.empty());
    // NaN counts as over and is replaced by the first real reading.
    CHECK(confirmDeferred(nan, 1, 1, [](double) {}, [](std::size_t) { return 99.0; }) == 0);
    CHECK(nan[0].bestMs == 99.0);
}

// D-167 (PR #7 round 6): the pinned bounds stand; the worst reading on record is documented next
// to them and lies inside each bound.
TEST_CASE("known-over entries record the worst reading on record inside a bound that is not raised", "[bench-gate]") {
    using km::bench::findKnownOver;
    const auto* diodeClip = findKnownOver("[diode asym 0.5, hard clip]");
    REQUIRE(diodeClip != nullptr);
    CHECK(diodeClip->worstConfirmedMs == 161.3); // the bound's basis, pinned
    CHECK(diodeClip->recordMs() == 169.5);
    const auto* diodeTanh = findKnownOver("[diode asym 0.5, tanh unity]");
    REQUIRE(diodeTanh != nullptr);
    CHECK(diodeTanh->worstConfirmedMs == 223.2);
    CHECK(diodeTanh->recordMs() == 229.6);
    for (const auto& k : km::bench::kKnownOver) {
        INFO(k.caseName);
        CHECK(k.recordMs() >= k.worstConfirmedMs);
        CHECK(k.recordMs() <= k.boundMs());
        CHECK(k.driveArg == -1);
    }
}

// D-165, D-168 (PR #7 round 6): accepted multi-shaper groups at reference 16x over the share are
// listed per name and drive; a case is decided by kKnownOver only when checkLayout() rejects it.
TEST_CASE("the list that decides a case follows checkLayout(), and accepted 16x entries are per drive", "[bench-gate]") {
    using km::bench::findKnownOver;
    using km::bench::findKnownOverAccepted;
    using km::bench::knownOverFor;
    using km::bench::listingConsistent;
    for (const auto& k : km::bench::kKnownOverAccepted16x) {
        INFO(k.caseName << " at drive index " << k.driveArg);
        CHECK((k.driveArg == 2 || k.driveArg == 3));
        CHECK(k.worstConfirmedMs > 120.0);
        CHECK(k.boundMs() == k.worstConfirmedMs * km::bench::kKnownOverMargin);
        CHECK(k.blockers.starts_with("docs/BLOCKERS.md"));
        CHECK(findKnownOverAccepted(k.caseName, k.driveArg) == &k);
        CHECK(knownOverFor(k.caseName, k.driveArg, true) == &k);
        CHECK(listingConsistent(k.caseName, k.driveArg, true));
        CHECK(findKnownOverAccepted(k.caseName, 0) == nullptr); // never above drive 16
    }
    // A rejected layout is decided by its kKnownOver entry; the same name accepted at a lower
    // drive is not.
    const auto* tanhTanh = findKnownOver("[tanh, tanh]");
    REQUIRE(tanhTanh != nullptr);
    CHECK(knownOverFor("[tanh, tanh]", 0, false) == tanhTanh);
    CHECK(knownOverFor("[tanh, tanh]", 0, true) == nullptr);
    CHECK(knownOverFor("[tanh, tanh]", 3, true) == findKnownOverAccepted("[tanh, tanh]", 3));
    CHECK(knownOverFor("[tanh, tanh]", 3, true) != tanhTanh);
    // Setup check: a rejected layout must be on kKnownOver.
    CHECK(listingConsistent("[tanh, tanh]", 0, false));
    CHECK_FALSE(listingConsistent("hard clip", 0, false));
    CHECK(listingConsistent("hard clip", 0, true));
}

// D-190 (PR #7 round 8): no accepted layout runs 16x, so the accepted-16x list is empty. D-191:
// rejected multi-shaper cases new at a D-190 drive are listed per name and drive, with a bound by
// the D-139 formula (worst of at least two fresh runs + 10%).
TEST_CASE("D-190 empties the accepted-16x list and D-191 lists rejected cases per drive", "[bench-gate]") {
    using km::bench::findKnownOver;
    using km::bench::findKnownOverAccepted;
    using km::bench::findKnownOverRejected;
    using km::bench::knownOverFor;
    using km::bench::listingConsistent;
    STATIC_REQUIRE(km::bench::kKnownOverAccepted16x.empty());
    STATIC_REQUIRE(km::bench::kKnownOverRejectedPerDrive.size() == 4);
    for (const auto& k : km::bench::kKnownOverRejectedPerDrive) {
        INFO(k.caseName << " at drive index " << k.driveArg);
        CHECK((k.driveArg == 2 || k.driveArg == 3 || k.driveArg == 4));
        CHECK(k.worstConfirmedMs > 120.0);
        CHECK(k.recordMs() >= k.worstConfirmedMs);
        CHECK(k.recordMs() <= k.boundMs());
        CHECK(k.boundMs() == k.worstConfirmedMs * km::bench::kKnownOverMargin);
        CHECK(k.blockers.starts_with("docs/BLOCKERS.md"));
        CHECK(findKnownOverRejected(k.caseName, k.driveArg) == &k);
        // A rejected case at that drive is decided by this entry, before any by-name entry.
        CHECK(knownOverFor(k.caseName, k.driveArg, false) == &k);
        CHECK(listingConsistent(k.caseName, k.driveArg, false));
        // An accepted case with a per-drive rejected entry is inconsistent (setup check fails).
        CHECK_FALSE(listingConsistent(k.caseName, k.driveArg, true));
        CHECK(knownOverFor(k.caseName, k.driveArg, true) == nullptr);
        CHECK(findKnownOverRejected(k.caseName, 0) == nullptr); // never above drive 16
        CHECK(findKnownOverAccepted(k.caseName, k.driveArg) == nullptr);
    }
    // The two D-191 entries of [diode asym 0.5, diode asym 0.5]; its pinned by-name bound (drives
    // 16.01 and 32) is untouched.
    const auto* dd2 = findKnownOverRejected("[diode asym 0.5, diode asym 0.5]", 2);
    const auto* dd3 = findKnownOverRejected("[diode asym 0.5, diode asym 0.5]", 3);
    REQUIRE(dd2 != nullptr);
    REQUIRE(dd3 != nullptr);
    CHECK(dd2->worstConfirmedMs == 217.3); // worst of two fresh runs (D-191), pinned
    CHECK(dd3->worstConfirmedMs == 215.4);
    CHECK(dd3->recordMs() == 226.6);
    const auto* ddName = findKnownOver("[diode asym 0.5, diode asym 0.5]");
    REQUIRE(ddName != nullptr);
    CHECK(ddName->worstConfirmedMs == 222.8);
    CHECK(ddName->recordMs() == 243.3);
    CHECK(knownOverFor("[diode asym 0.5, diode asym 0.5]", 0, false) == ddName);
    CHECK(knownOverFor("[diode asym 0.5, diode asym 0.5]", 2, false) == dd2);
    // A rejected case with neither entry is inconsistent.
    CHECK_FALSE(listingConsistent("[waveshaper atan, hard clip 2.0]", 0, false));
    CHECK(listingConsistent("[waveshaper atan, hard clip 2.0]", 3, false));
    CHECK(listingConsistent("[waveshaper atan, hard clip 2.0]", 2, true));
}

TEST_CASE("report-only over-share readings are labelled unconfirmed", "[bench-gate]") {
    using km::bench::knownOverLabel;
    using km::bench::overLabel;
    CHECK(overLabel(false) == "OVER BUDGET");
    CHECK(overLabel(true) == "OVER BUDGET (unconfirmed, report only)");
    CHECK(knownOverLabel(false) == "KNOWN OVER");
    CHECK(knownOverLabel(true) == "KNOWN OVER (unconfirmed, report only)");
}
