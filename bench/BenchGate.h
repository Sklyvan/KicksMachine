#pragma once
// km_bench exit policy (DECISIONS D-022, D-140). Budget gates are only meaningful on the reference
// machine (BRIEF 9b): there an over-budget run fails the process. Shared CI runners set
// KM_BENCH_REPORT_ONLY=1 (bench.yml), where over-budget runs are printed and recorded but the
// process exits 0. Header only, so the unit tests check the policy without Google Benchmark.

#include <string_view>

namespace km::bench {

/// True when the KM_BENCH_REPORT_ONLY value is exactly "1" (nullptr: unset).
constexpr bool reportOnly(const char* env) noexcept {
    return env != nullptr && env[0] == '1' && env[1] == '\0';
}

/// Process exit code for `overBudget` over-budget runs.
constexpr int exitCode(int overBudget, bool reportOnlyMode) noexcept {
    return overBudget > 0 && !reportOnlyMode ? 1 : 0;
}

/// Re-measure rounds for the confirming re-measure (D-125): `rounds` when the gate decides, none
/// in report-only mode, where nothing is decided and every reference case on a shared runner
/// reads over the share (re-measuring them all would push bench.yml past its time limit, D-127).
constexpr int confirmRounds(int rounds, bool reportOnlyMode) noexcept {
    return reportOnlyMode ? 0 : rounds;
}

/// Confirming re-measure (D-125): a reading `first` above `share` (or NaN) is re-measured with
/// `measure()` up to `rounds` times, stopping at the first reading at or under the share. Returns
/// the best (lowest) reading, so a case counts as over only when every round reads over.
template <typename Measure>
double confirmedBest(double first, double share, int rounds, Measure&& measure) {
    double best = first;
    for (int i = 0; i < rounds && !(best <= share); ++i) {
        const double r = measure();
        if (r < best || best != best) best = r; // also replaces a NaN first reading
    }
    return best;
}

// ---- Known-over list (D-139) ----
// Cases of group layouts that the D-139 rule rejects (NonlinearStage::checkLayout(): above drive
// 16, two or more shapers of one oversampling group outside their exactly linear range) stay in
// BM_WorstCaseKick2s and are printed, but are over the 120 ms shaper share by construction. Each
// carries a cost bound: the worst confirmed reading across the recorded runs plus 10%, and the
// BLOCKERS entry that tracks the layout. On the reference machine the gate exits 0 only when no
// case outside the list is over the share, and fails when a listed case exceeds its bound.

/// Margin of a listed case's bound over its worst confirmed reading.
inline constexpr double kKnownOverMargin = 1.10;

struct KnownOver {
    std::string_view caseName;   ///< worst::caseName() in bench_dsp.cpp, matched exactly
    double worstConfirmedMs;     ///< worst confirmed reading (thread CPU ms) across the recorded runs
    std::string_view blockers;   ///< the docs/BLOCKERS.md entry that tracks it
    constexpr double boundMs() const noexcept { return worstConfirmedMs * kKnownOverMargin; }
};

inline constexpr std::string_view kKnownOverBlockers = "docs/BLOCKERS.md, NOTE D-139 rejected group layouts";

/// The list. [diode asym 0.5, hard clip]: 161.3 ms, the reviewer's run in PR #7 round 5 (the
/// fixer's run in round 4 read 154.2 ms), bound 177.4 ms. The three pairs added in PR #7 round 5:
/// the worst reading of two runs of their 26 reference cases each on the reference machine in that
/// round (D-139), bounds 245.5, 245.1 and 233.9 ms.
inline constexpr KnownOver kKnownOver[] = {
    {"[diode asym 0.5, hard clip]", 161.3, kKnownOverBlockers},
    {"[diode asym 0.5, tanh unity]", 223.2, kKnownOverBlockers},
    {"[diode asym 0.5, diode asym 0.5]", 222.8, kKnownOverBlockers},
    {"[tanh, tanh]", 212.6, kKnownOverBlockers},
};

/// The list entry for `caseName`, or nullptr when the case is not listed.
constexpr const KnownOver* findKnownOver(std::string_view caseName) noexcept {
    for (const KnownOver& k : kKnownOver)
        if (k.caseName == caseName) return &k;
    return nullptr;
}

enum class CaseVerdict {
    Under,     ///< at or under the share
    KnownOver, ///< listed, over the share, at or under its bound: printed, does not fail
    OverBound, ///< listed and over its bound (or NaN): fails
    Over,      ///< not listed and over the share (or NaN): fails
};

/// Verdict for a case's confirmed best reading. `known`: its list entry, or nullptr.
constexpr CaseVerdict caseVerdict(double bestMs, double shareMs, const KnownOver* known) noexcept {
    if (bestMs <= shareMs) return CaseVerdict::Under;
    if (known != nullptr) return bestMs <= known->boundMs() ? CaseVerdict::KnownOver : CaseVerdict::OverBound;
    return CaseVerdict::Over;
}

/// True for the verdicts that count toward exitCode().
constexpr bool failsGate(CaseVerdict v) noexcept { return v == CaseVerdict::OverBound || v == CaseVerdict::Over; }

/// Reading above which the confirming re-measure (D-125) runs: the share, or a listed case's bound
/// (a listed case is over the share on every run, so only its bound is decided).
constexpr double confirmThreshold(double shareMs, const KnownOver* known) noexcept {
    return known != nullptr ? known->boundMs() : shareMs;
}

/// Labels for over-share readings. In report-only mode nothing is re-measured (D-127), so a
/// reading over the share there is unconfirmed.
constexpr std::string_view overLabel(bool reportOnlyMode) noexcept {
    return reportOnlyMode ? "OVER BUDGET (unconfirmed, report only)" : "OVER BUDGET";
}
constexpr std::string_view knownOverLabel(bool reportOnlyMode) noexcept {
    return reportOnlyMode ? "KNOWN OVER (unconfirmed, report only)" : "KNOWN OVER";
}

} // namespace km::bench
