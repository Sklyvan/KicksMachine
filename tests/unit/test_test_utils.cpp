// P0-HAR-013: the shared test utilities themselves are tested (untagged: ctest label "fast").
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace km::test;

namespace {
constexpr double kSr = 48000.0;

// Frequency of the strongest bin of a power-of-two frame, in Hz.
double peakHz(const std::vector<float>& x, double sr) {
    const auto p = powerSpectrum(x);
    std::size_t best = 1;
    for (std::size_t i = 1; i < p.size(); ++i)
        if (p[i] > p[best]) best = i;
    return static_cast<double>(best) * sr / static_cast<double>(x.size());
}
} // namespace

TEST_CASE("sine has the requested amplitude, frequency and phase", "[test_utils]") {
    const auto x = sine(3000.0, kSr, 4096, 0.5);
    REQUIRE(x.size() == 4096);
    CHECK(peakAbs(x) == Approx(0.5).margin(1e-4));
    CHECK(std::abs(peakHz(x, kSr) - 3000.0) < kSr / 4096.0);
    CHECK(x[0] == Approx(0.0f).margin(1e-7));
    const auto cosine = sine(1000.0, kSr, 8, 1.0, std::numbers::pi / 2.0);
    CHECK(cosine[0] == Approx(1.0f).margin(1e-6));
    CHECK(levelDbfs(sine(1000.0, kSr, 4800).data(), 4800) == Approx(0.0).margin(0.01));
}

TEST_CASE("sweeps start and end at their frequencies", "[test_utils]") {
    const std::size_t n = 1 << 16;
    for (const auto& x : {logSweep(100.0, 10000.0, kSr, n), linSweep(100.0, 10000.0, kSr, n)}) {
        REQUIRE(x.size() == n);
        CHECK(peakAbs(x) <= 1.0001f);
        CHECK(allFinite(x));
        const std::vector<float> head(x.begin(), x.begin() + 4096);
        const std::vector<float> tail(x.end() - 4096, x.end());
        CHECK(peakHz(head, kSr) < 1500.0);
        CHECK(peakHz(tail, kSr) > 6000.0);
    }
    // The log sweep spends equal time per octave: the mid point sits near the geometric mean (1000 Hz).
    const auto lg = logSweep(100.0, 10000.0, kSr, n);
    const std::vector<float> mid(lg.begin() + static_cast<long>(n / 2) - 2048, lg.begin() + static_cast<long>(n / 2) + 2048);
    CHECK(peakHz(mid, kSr) == Approx(1000.0).epsilon(0.15));
}

TEST_CASE("NaN, Inf and DC checks", "[test_utils]") {
    auto x = sine(21.0 * kSr / 1024.0, kSr, 1024); // exactly 21 cycles: zero mean
    CHECK_FALSE(hasNanOrInf(x));
    CHECK(allFinite(x));
    CHECK(dcOffset(x) == Approx(0.0).margin(1e-6));
    for (auto& v : x) v += 0.25f;
    CHECK(dcOffset(x) == Approx(0.25).margin(1e-6));
    x[10] = std::numeric_limits<float>::infinity();
    CHECK(hasNanOrInf(x));
    x[10] = std::numeric_limits<float>::quiet_NaN();
    CHECK(hasNanOrInf(x));
}

TEST_CASE("multi-resolution spectral distance orders signals by difference", "[test_utils]") {
    const auto a = sine(1000.0, kSr, 16384);
    CHECK(multiResSpectralDistance(a, a) == 0.0);
    const auto near = sine(1010.0, kSr, 16384);
    const auto far = sine(6000.0, kSr, 16384);
    const double dNear = multiResSpectralDistance(a, near);
    const double dFar = multiResSpectralDistance(a, far);
    CHECK(dNear > 0.0);
    CHECK(dFar > dNear);
    // Symmetric in the log term, and a level change alone is a small but non-zero distance.
    const auto quiet = sine(1000.0, kSr, 16384, 0.5);
    const double dLevel = multiResSpectralDistance(a, quiet);
    CHECK(dLevel > 0.0);
    CHECK(dLevel < dFar);
    // Signals shorter than every frame size give 0 rather than dividing by zero.
    CHECK(multiResSpectralDistance(sine(1000.0, kSr, 100), sine(2000.0, kSr, 100)) == 0.0);
}

TEST_CASE("synthetic kick fixture is deterministic, finite and decays", "[test_utils]") {
    const auto a = syntheticKickFixture(kSr, 0.5);
    const auto b = syntheticKickFixture(kSr, 0.5);
    REQUIRE(a.size() == 24000);
    CHECK(a == b);
    CHECK(allFinite(a));
    CHECK(peakAbs(a) > 0.5f);
    CHECK(peakAbs(a) < 1.5f);
    const std::vector<float> head(a.begin(), a.begin() + 4800);
    const std::vector<float> tail(a.end() - 4800, a.end());
    CHECK(peakAbs(tail) < 0.2f * peakAbs(head));
    CHECK(multiResSpectralDistance(a, syntheticKickFixture(kSr, 0.5, 120.0, 40.0)) > 0.0);
}

TEST_CASE("existing helpers keep their meaning", "[test_utils]") {
    const auto x = sine(1000.0, kSr, 1024, 0.25);
    CHECK(peakAbs(x) == Approx(0.25).margin(1e-4));
    CHECK(aliasingDb(sine(1500.0, kSr, 8192), 1500.0, kSr) < -60.0);
}
