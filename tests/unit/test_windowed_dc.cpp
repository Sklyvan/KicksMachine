// WindowedDc (D-265): the D-260 DC reading of a kick after 100 ms and the window-shaped correction
// the reference renderer removes it with after the limiter (review round 1 of PR #40, finding 1).
#include "AllocCounter.h"
#include "RenderInvariants.h"
#include "dsp/WindowedDc.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>
#include <cstddef>
#include <cstring>
#include <limits>
#include <numbers>
#include <random>
#include <vector>

using km::dsp::WindowedDc;
namespace inv = km::test::inv;

namespace {

std::vector<float> kick(double sr, double seconds, double offset, double hz, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    std::vector<float> x(static_cast<std::size_t>(seconds * sr));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        x[i] = static_cast<float>(std::exp(-3.0 * t) * (0.8 * std::sin(2.0 * std::numbers::pi * hz * t) + offset) + 0.01 * u(rng));
    }
    return x;
}

double amplitudeAt(const std::vector<float>& x, double sr, double f, std::size_t a, std::size_t b) {
    std::complex<double> acc = 0.0;
    for (std::size_t i = a; i < b; ++i) acc += static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * f * static_cast<double>(i) / sr);
    return 2.0 * std::abs(acc) / static_cast<double>(b - a);
}

} // namespace

TEST_CASE("windowed DC: the reading is the D-260 meter's, signed", "[p1-eng-008][fast]") {
    unsigned seed = 1;
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
        for (const double seconds : {0.2, 0.6, 2.0})
            for (const double offset : {-0.03, 0.0, 0.004}) {
                INFO("rate " << sr << " length " << seconds << " offset " << offset);
                const std::vector<float> x = kick(sr, seconds, offset, 43.65, seed++);
                const double got = WindowedDc::read(x.data(), x.size(), sr);
                const double want = inv::dcAfter100ms(x, sr);
                CHECK(std::abs(std::abs(got) - want) <= 1e-9 * std::max(want, 1e-6));
                if (offset != 0.0) CHECK((got > 0.0) == (offset > 0.0));
            }
    // Too short for "after 100 ms": 0, like the meter.
    const std::vector<float> shortOne(4807, 0.5f);
    CHECK(WindowedDc::read(shortOne.data(), shortOne.size(), 48000.0) == 0.0);
    CHECK(inv::dcAfter100ms(shortOne, 48000.0) == 0.0);
}

TEST_CASE("windowed DC: removal zeroes the reading and keeps the first 100 ms, the last sample and the fundamental",
          "[p1-eng-008][fast]") {
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        INFO("rate " << sr);
        const std::vector<float> in = kick(sr, 0.5, 0.02, 43.65, 7);
        std::vector<float> x = in;
        const double dc = WindowedDc::read(x.data(), x.size(), sr);
        REQUIRE(std::abs(dc) > 1e-3);
        WindowedDc::remove(x.data(), x.size(), sr, 0.005 * sr, dc);
        CHECK(std::abs(WindowedDc::read(x.data(), x.size(), sr)) < 1e-7);
        CHECK(inv::dcAfter100ms(x, sr) < 1e-7);
        const std::size_t a = WindowedDc::startIndex(sr);
        CHECK(std::memcmp(x.data(), in.data(), a * sizeof(float)) == 0); // the first 100 ms
        CHECK(std::memcmp(&x.back(), &in.back(), sizeof(float)) == 0);
        // No fundamental in the correction: the 43.65 Hz amplitude moves by under 0.01 dB.
        const auto b = x.size() - static_cast<std::size_t>(0.006 * sr);
        const double change = 20.0 * std::log10(amplitudeAt(x, sr, 43.65, a, b) / amplitudeAt(in, sr, 43.65, a, b));
        CHECK(std::abs(change) < 0.01);
    }
}

TEST_CASE("windowed DC: non-finite samples read as 0, nothing to remove is a no-op, no allocation", "[p1-eng-008][fast]") {
    const double sr = 48000.0;
    std::vector<float> x = kick(sr, 0.4, 0.01, 50.0, 3), zeroed = x;
    x[9000] = std::numeric_limits<float>::quiet_NaN();
    x[12000] = std::numeric_limits<float>::infinity();
    zeroed[9000] = zeroed[12000] = 0.0f;
    CHECK(WindowedDc::read(x.data(), x.size(), sr) == WindowedDc::read(zeroed.data(), zeroed.size(), sr));
    std::vector<float> y = zeroed;
    WindowedDc::remove(y.data(), y.size(), sr, 240.0, 0.0);
    CHECK(std::memcmp(y.data(), zeroed.data(), y.size() * sizeof(float)) == 0);
    const long before = km::test::audioThreadAllocations();
    {
        km::test::AudioThreadScope audio;
        const double dc = WindowedDc::read(y.data(), y.size(), sr);
        WindowedDc::remove(y.data(), y.size(), sr, 240.0, dc);
    }
    if (km::test::allocCounterActive()) CHECK(km::test::audioThreadAllocations() == before);
}
