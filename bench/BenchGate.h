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

} // namespace km::bench
