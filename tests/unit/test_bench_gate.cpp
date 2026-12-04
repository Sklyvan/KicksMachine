// km_bench exit policy (D-140): over-budget runs fail the process on the reference machine, and are
// printed but exit 0 when KM_BENCH_REPORT_ONLY=1 (bench.yml sets it on shared CI runners).
#include "BenchGate.h"

#include <catch2/catch_test_macros.hpp>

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
