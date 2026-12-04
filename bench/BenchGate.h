#pragma once
// km_bench exit policy (DECISIONS D-022, D-140). Budget gates are only meaningful on the reference
// machine (BRIEF 9b): there an over-budget run fails the process. Shared CI runners set
// KM_BENCH_REPORT_ONLY=1 (bench.yml), where over-budget runs are printed and recorded but the
// process exits 0. Header only, so the unit tests check the policy without Google Benchmark.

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

} // namespace km::bench
