// P1-DSP-010: one-pole DC blocker, cutoff 5 to 10 Hz (dsp/DcBlocker.h, BRIEF 6.1).
// Acceptance: a DC offset of 0.5 decays below 1e-3 within 1 s; the -3 dB point is within 10% of
// the design cutoff at 48 kHz (also checked at 44.1 and 96 kHz). The placement half of the feature
// ("after every asymmetric stage and before the final clipper") is pinned on KickRenderer in
// test_kick_renderer.cpp. Contract: docs/contracts/P1-DSP-010.md.

#include "dsp/DcBlocker.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

using km::dsp::DcBlocker;

namespace {

/// Steady-state gain of the blocker at `hz`: a sine through a fresh blocker for 2 s (the slowest
/// transient, 5 Hz, has a time constant of 32 ms), then the amplitude over the last whole number
/// of cycles in the final second, by correlation with sin and cos (no window needed).
double measuredGain(double sr, double cutoff, double hz) {
    DcBlocker dc;
    dc.prepare(sr, 256, cutoff);
    const auto n = static_cast<std::size_t>(2.0 * sr);
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
    for (std::size_t i = 0; i < n; i += 256) dc.process(x.data() + i, std::min<std::size_t>(256, n - i));
    const double cycles = std::floor(hz * 1.0);                    // whole cycles in about 1 s
    const auto m = static_cast<std::size_t>(std::llround(cycles / hz * sr));
    double c = 0.0, s = 0.0;
    for (std::size_t i = n - m; i < n; ++i) {
        const double ph = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        s += x[i] * std::sin(ph);
        c += x[i] * std::cos(ph);
    }
    return 2.0 * std::sqrt(s * s + c * c) / static_cast<double>(m);
}

/// -3 dB frequency by bisection on the measured gain between 0.5 x and 2 x the design cutoff.
double measuredCutoff(double sr, double cutoff) {
    const double target = 1.0 / std::numbers::sqrt2;
    double lo = 0.5 * cutoff, hi = 2.0 * cutoff;
    REQUIRE(measuredGain(sr, cutoff, lo) < target);
    REQUIRE(measuredGain(sr, cutoff, hi) > target);
    for (int it = 0; it < 12; ++it) {
        const double mid = std::sqrt(lo * hi);
        (measuredGain(sr, cutoff, mid) < target ? lo : hi) = mid;
    }
    return std::sqrt(lo * hi);
}

} // namespace

TEST_CASE("DC offset of 0.5 decays below 1e-3 within 1 s", "[dc][acceptance]") {
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const double cutoff : {5.0, 7.0, 10.0}) {
            INFO("rate " << sr << " cutoff " << cutoff);
            DcBlocker dc;
            dc.prepare(sr, 512, cutoff);
            const auto n = static_cast<std::size_t>(2.0 * sr);
            std::vector<float> x(n, 0.5f);
            for (std::size_t i = 0; i < n; i += 512) dc.process(x.data() + i, std::min<std::size_t>(512, n - i));
            CHECK(x[0] == 0.5f); // the step passes, then decays
            float worstAfter1s = 0.0f;
            for (std::size_t i = static_cast<std::size_t>(sr); i < n; ++i)
                worstAfter1s = std::max(worstAfter1s, std::abs(x[i]));
            CHECK(worstAfter1s < 1e-3f);
            CHECK(km::test::allFinite(x));
        }
    }
    // Default cutoff (7 Hz).
    DcBlocker dc;
    dc.prepare(48000.0, 512);
    std::vector<float> x(96000, 0.5f);
    dc.process(x.data(), x.size());
    CHECK(std::abs(x[48000]) < 1e-3f);
}

TEST_CASE("DC blocker -3 dB point is within 10% of the design cutoff", "[dc][acceptance]") {
    for (const double sr : {48000.0, 44100.0, 96000.0}) {
        for (const double cutoff : {5.0, 7.0, 10.0}) {
            const double fc = measuredCutoff(sr, cutoff);
            INFO("rate " << sr << " design " << cutoff << " Hz, measured -3 dB at " << fc << " Hz");
            CHECK(std::abs(fc - cutoff) <= 0.10 * cutoff);
        }
    }
}

TEST_CASE("DC blocker passes the audio band and is block-size independent", "[dc]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        INFO("rate " << sr);
        CHECK(measuredGain(sr, 7.0, 40.0) > 0.98);   // kick fundamental range: under 0.2 dB down
        CHECK(measuredGain(sr, 7.0, 1000.0) > 0.999);
        CHECK(measuredGain(sr, 7.0, 1000.0) <= DcBlocker::kSmallSignalGainBound);
    }
    auto run = [](std::size_t block) {
        DcBlocker dc;
        dc.prepare(48000.0, 2048);
        std::vector<float> x(20000);
        std::uint32_t s = 9u;
        for (float& v : x) {
            s = s * 1664525u + 1013904223u;
            v = 0.3f + static_cast<float>(static_cast<double>(s >> 8) / 16777216.0 - 0.5);
        }
        for (std::size_t i = 0; i < x.size(); i += block) dc.process(x.data() + i, std::min(block, x.size() - i));
        return x;
    };
    const auto ref = run(1);
    for (const std::size_t b : {std::size_t{17}, std::size_t{64}, std::size_t{1031}}) CHECK(run(b) == ref);
}
