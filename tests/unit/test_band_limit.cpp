// BandLimit: the loop input low-pass below 48 kHz (DECISIONS D-086). Response against the closed
// form of its own coefficients and the design spec, bypass at 48 kHz and above, extreme inputs,
// DC and block-size independence (skill dsp-block-template).
#include "dsp/BandLimit.h"
#include "dsp/DistortedReverb.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <complex>
#include <cstddef>
#include <cstring>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 44100.0;

/// |H(e^jw)| in dB from the section coefficients, in double.
double designDb(double hz, double sr) {
    const std::complex<double> z1 = std::polar(1.0, -2.0 * std::numbers::pi * hz / sr);
    std::complex<double> h = 1.0;
    for (const auto& c : bandlimit::kSections)
        h *= (static_cast<double>(c[0]) + static_cast<double>(c[1]) * z1 + static_cast<double>(c[2]) * z1 * z1) /
             (1.0 + static_cast<double>(c[3]) * z1 + static_cast<double>(c[4]) * z1 * z1);
    return 20.0 * std::log10(std::abs(h));
}

/// Steady-state gain of a sine through the block, in dB (RMS of the second half of 1 s).
double measuredDb(double hz) {
    BandLimit b;
    b.prepare(kSr);
    const auto n = static_cast<std::size_t>(kSr);
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / kSr));
    std::vector<float> y = x;
    b.process(y.data(), y.size());
    double ex = 0.0, ey = 0.0;
    for (std::size_t i = n / 2; i < n; ++i) {
        ex += static_cast<double>(x[i]) * x[i];
        ey += static_cast<double>(y[i]) * y[i];
    }
    return 10.0 * std::log10(ey / ex);
}

std::vector<float> noise(std::size_t n, unsigned seed) {
    std::vector<float> x(n);
    for (auto& v : x) {
        seed = seed * 1664525u + 1013904223u;
        v = static_cast<float>(seed >> 8) / 8388608.0f - 1.0f;
    }
    return x;
}

} // namespace

TEST_CASE("BandLimit: response at 44.1 kHz matches its coefficients and the design spec", "[bandlimit]") {
    for (double hz : {100.0, 1000.0, 5000.0, 10000.0, 15000.0, 17000.0, 17500.0, 18000.0, 18400.0, 19000.0}) {
        INFO(hz << " Hz");
        CHECK_THAT(measuredDb(hz), Catch::Matchers::WithinAbs(designDb(hz, kSr), 0.05));
    }
    // Spec (D-086): flat within 0.1 dB to 17.5 kHz, at least 50 dB down from 19.9 kHz (float
    // coefficients: 49.5 allows for their rounding).
    for (double hz = 20.0; hz <= 17500.0; hz += 20.0) {
        INFO(hz << " Hz: " << designDb(hz, kSr) << " dB");
        CHECK(std::abs(designDb(hz, kSr)) <= 0.1);
    }
    for (double hz = 19900.0; hz < kSr / 2.0; hz += 10.0) {
        INFO(hz << " Hz: " << designDb(hz, kSr) << " dB");
        CHECK(designDb(hz, kSr) <= -49.5);
    }
    // The tone the sweep found worst before the band-limit (19996 Hz) is measured, not only designed.
    CHECK(measuredDb(19996.0) <= -49.5);
}

TEST_CASE("BandLimit: a bit-exact bypass at 48 kHz and above, active below", "[bandlimit]") {
    const auto x = noise(4096, 3u);
    for (double sr : {48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        BandLimit b;
        b.prepare(sr);
        CHECK_FALSE(b.active());
        auto y = x;
        b.process(y.data(), y.size());
        CHECK(std::memcmp(x.data(), y.data(), x.size() * sizeof(float)) == 0);
    }
    BandLimit b;
    b.prepare(44100.0);
    CHECK(b.active());

    DistortedReverb r;
    r.prepare(44100.0, 64);
    CHECK(r.bandLimited());
    r.prepare(48000.0, 64);
    CHECK_FALSE(r.bandLimited());
}

TEST_CASE("BandLimit: extreme inputs stay finite and bounded, silence ends in exact zeros", "[bandlimit]") {
    for (float level : {1e6f, 1.0f, 1e-30f, 1e-40f}) {
        BandLimit b;
        b.prepare(kSr);
        auto x = noise(8192, 5u);
        for (auto& v : x) v *= level;
        b.process(x.data(), x.size());
        float peak = 0.0f;
        for (float v : x) {
            REQUIRE(std::isfinite(v));
            peak = std::max(peak, std::abs(v));
        }
        INFO("level " << level << ": peak " << peak);
        CHECK(peak <= 2.0f * level + 1e-30f); // uniform random input in [-1, 1): overshoot well under 2x
    }
    BandLimit b;
    b.prepare(kSr);
    auto x = noise(1024, 9u);
    x.resize(1024 + 44100, 0.0f);
    b.process(x.data(), x.size());
    for (std::size_t i = x.size() - 1000; i < x.size(); ++i) REQUIRE(x[i] == 0.0f);
}

TEST_CASE("BandLimit: DC passes at unity with no drift over 10 s", "[bandlimit]") {
    BandLimit b;
    b.prepare(kSr);
    std::vector<float> x(static_cast<std::size_t>(10 * kSr), 0.5f);
    b.process(x.data(), x.size());
    for (std::size_t i = x.size() - 4410; i < x.size(); ++i) REQUIRE_THAT(x[i], Catch::Matchers::WithinAbs(0.5, 1e-4));
}

TEST_CASE("BandLimit: output does not depend on the block size", "[bandlimit]") {
    const auto x = noise(20000, 11u);
    std::vector<float> ref = x;
    {
        BandLimit b;
        b.prepare(kSr);
        b.process(ref.data(), ref.size());
    }
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
        BandLimit b;
        b.prepare(kSr);
        auto y = x;
        for (std::size_t i = 0; i < y.size(); i += block) b.process(y.data() + i, std::min(block, y.size() - i));
        INFO("block " << block);
        CHECK(std::memcmp(ref.data(), y.data(), y.size() * sizeof(float)) == 0);
    }
}
