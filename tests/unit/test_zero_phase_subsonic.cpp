// ZeroPhaseSubsonic (D-265): the offline zero-phase DC and subsonic removal of the reference
// renderer. Block tests of the dsp-block-template that apply to a whole-buffer block: closed-form
// response, extremes, no DC left, rates 44.1 to 192 kHz, determinism, no allocation in process().
#include "AllocCounter.h"
#include "dsp/ZeroPhaseSubsonic.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <numbers>
#include <vector>

using km::dsp::ZeroPhaseSubsonic;

namespace {

std::vector<float> offsetSine(double sr, double seconds, double offset, double amp, double hz) {
    std::vector<float> x(static_cast<std::size_t>(seconds * sr));
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(offset + amp * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
    return x;
}

/// Sine and cosine components of x at hz over [from, to), by correlation.
void components(const std::vector<float>& x, double sr, double hz, std::size_t from, std::size_t to, double& s, double& c,
                double& mean) {
    s = c = mean = 0.0;
    for (std::size_t i = from; i < to; ++i) {
        const double ph = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        s += x[i] * std::sin(ph);
        c += x[i] * std::cos(ph);
        mean += x[i];
    }
    const double n = static_cast<double>(to - from);
    s *= 2.0 / n;
    c *= 2.0 / n;
    mean /= n;
}

void run(std::vector<float>& x, double sr, double fadeSamples) {
    ZeroPhaseSubsonic z;
    z.prepare(sr, x.size());
    z.process(x.data(), x.size(), x.size(), fadeSamples);
}

} // namespace

TEST_CASE("zero-phase subsonic: removes DC, keeps 60 Hz with zero phase and the closed-form gain", "[p1-eng-008][fast]") {
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        INFO("rate " << sr);
        std::vector<float> x = offsetSine(sr, 2.0, 0.5, 0.5, 60.0);
        run(x, sr, 0.005 * sr);
        double s = 0, c = 0, mean = 0;
        // Whole 60 Hz periods well away from both ends.
        const auto from = static_cast<std::size_t>(0.5 * sr), to = static_cast<std::size_t>(1.5 * sr);
        components(x, sr, 60.0, from, to, s, c, mean);
        // Forward-backward Butterworth: 1 - |H|^2 = 1 - 1 / (1 + (f / fc)^4) at 60 Hz, fc 12 Hz (the
        // bilinear warp is under 1e-6 relative here).
        const double r = std::pow(60.0 / ZeroPhaseSubsonic::kCutoffHz, 4.0);
        const double want = 0.5 * (1.0 - 1.0 / (1.0 + r));
        CHECK(std::abs(s - want) < 1e-4);
        CHECK(std::abs(c) < 1e-4); // zero phase: no cosine component appears
        CHECK(std::abs(mean) < 1e-4); // the 0.5 offset is gone
    }
}

TEST_CASE("zero-phase subsonic: a 3 Hz wobble is removed to its closed-form residue", "[p1-eng-008][fast]") {
    const double sr = 48000.0;
    std::vector<float> x = offsetSine(sr, 3.0, 0.0, 0.1, 3.0);
    run(x, sr, 240.0);
    double s = 0, c = 0, mean = 0;
    components(x, sr, 3.0, static_cast<std::size_t>(0.5 * sr), static_cast<std::size_t>(2.5 * sr), s, c, mean);
    const double r = std::pow(3.0 / ZeroPhaseSubsonic::kCutoffHz, 4.0);
    CHECK(std::abs(s - 0.1 * (1.0 - 1.0 / (1.0 + r))) < 2e-4); // 3.9e-4 of 0.1 left
    CHECK(std::abs(c) < 2e-4);
}

TEST_CASE("zero-phase subsonic: the first sample and the end fade keep their exact values", "[p1-eng-008][fast]") {
    const double sr = 48000.0;
    std::vector<float> x = offsetSine(sr, 1.0, 0.3, 0.6, 50.0);
    const std::size_t end = x.size() - 1000; // the kick ends before the buffer does
    const double fade = 240.0;
    const std::vector<float> in = x;
    ZeroPhaseSubsonic z;
    z.prepare(sr, x.size());
    z.process(x.data(), x.size(), end, fade);
    CHECK(std::memcmp(&x[0], &in[0], sizeof(float)) == 0);
    for (std::size_t i = end - 1; i < x.size(); ++i) {
        INFO("sample " << i);
        REQUIRE(std::memcmp(&x[i], &in[i], sizeof(float)) == 0);
    }
    // The onset ramp is a raised cosine: the change grows smoothly from 0.
    CHECK(std::abs(x[1] - in[1]) < 1e-6f);
    // Inside the kick the offset is removed.
    CHECK(std::abs(x[x.size() / 2] - in[x.size() / 2] + 0.3f) < 0.01f);
}

TEST_CASE("zero-phase subsonic: extremes stay finite, silence stays exactly silent", "[p1-eng-008][fast]") {
    const double sr = 96000.0;
    for (const double amp : {1e6, 1e17, 1e-30, 1e-40, 0.0}) {
        INFO("amplitude " << amp);
        std::vector<float> x = offsetSine(sr, 0.5, amp, amp, 40.0);
        run(x, sr, 480.0);
        bool finite = true;
        for (float v : x) finite = finite && std::isfinite(v);
        CHECK(finite);
        if (amp == 0.0)
            for (float v : x) REQUIRE(v == 0.0f);
    }
    std::vector<float> empty;
    ZeroPhaseSubsonic z;
    z.prepare(sr, 16);
    z.process(empty.data(), 0, 0, 480.0); // nothing to do, no crash
}

TEST_CASE("zero-phase subsonic: deterministic, reusable, and no allocation in process", "[p1-eng-008][fast]") {
    const double sr = 48000.0;
    const std::vector<float> in = offsetSine(sr, 2.0, 0.2, 0.7, 45.0);
    ZeroPhaseSubsonic z;
    z.prepare(sr, in.size());
    std::vector<float> a = in, b = in, other = offsetSine(sr, 1.0, -0.4, 0.3, 70.0);
    z.process(a.data(), a.size(), a.size(), 240.0);
    z.process(other.data(), other.size(), other.size(), 240.0);
    z.reset();
    const long before = km::test::audioThreadAllocations();
    {
        km::test::AudioThreadScope audio;
        z.process(b.data(), b.size(), b.size(), 240.0);
    }
    CHECK(std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
    if (km::test::allocCounterActive()) CHECK(km::test::audioThreadAllocations() == before);
    ZeroPhaseSubsonic fresh;
    fresh.prepare(sr, 16); // smaller reserve: grows in reserve(), not in process()
    fresh.reserve(in.size());
    std::vector<float> c = in;
    fresh.process(c.data(), c.size(), c.size(), 240.0);
    CHECK(std::memcmp(a.data(), c.data(), a.size() * sizeof(float)) == 0);
}

TEST_CASE("zero-phase subsonic: the work space holds what the longest kick needs and no more", "[p1-eng-008][fast]") {
    ZeroPhaseSubsonic z;
    z.prepare(192000.0, 384000);
    std::size_t longest = 384000;
    for (const std::size_t n : std::vector<std::size_t>{384000, 100, 400000, 455040, 300000}) {
        z.reserve(n);
        longest = std::max(longest, n);
        CHECK(z.heapBytes() == (longest + z.padSamples()) * sizeof(double));
    }
}

TEST_CASE("zero-phase subsonic: one non-finite sample stays local, the rest is the result for a 0 there", "[p1-eng-008][fast]") {
    // Review round 1 of PR #40, finding 7: a NaN read unchecked spread through both passes into every
    // sample. The low-pass estimate counts it as 0; the sample itself stays non-finite for the limiter.
    const double sr = 48000.0;
    for (const float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                            -std::numeric_limits<float>::infinity()}) {
        std::vector<float> x = offsetSine(sr, 1.0, 0.2, 0.6, 50.0), zeroed = x;
        x[20000] = bad;
        zeroed[20000] = 0.0f;
        run(x, sr, 240.0);
        run(zeroed, sr, 240.0);
        CHECK(!std::isfinite(x[20000]));
        x[20000] = zeroed[20000];
        CHECK(std::memcmp(x.data(), zeroed.data(), x.size() * sizeof(float)) == 0);
    }
}
