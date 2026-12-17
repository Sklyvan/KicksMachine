#include "dsp/Envelope.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

TEST_CASE("linear segment hits breakpoints exactly", "[env]") {
    Envelope e;
    e.prepare(1000.0, 64);
    e.setStart(0.0f);
    const EnvSegment segs[] = {{0.1, 1.0f, 0.0f}, {0.1, 0.5f, 0.0f}};
    e.setSegments(segs, 2);
    e.noteOn();
    std::vector<float> out(300);
    e.process(out.data(), out.size());
    CHECK(out[0] == Approx(0.0f));
    CHECK(out[50] == Approx(0.5f).margin(1e-5));
    CHECK(out[100] == Approx(1.0f).margin(1e-5));
    CHECK(out[150] == Approx(0.75f).margin(1e-5));
    CHECK(out[299] == Approx(0.5f));
    CHECK(e.finished());
}

TEST_CASE("tension bends the curve and keeps endpoints", "[env]") {
    CHECK(Envelope::shape(0.0, 0.7f) == Approx(0.0));
    CHECK(Envelope::shape(1.0, 0.7f) == Approx(1.0));
    CHECK(Envelope::shape(0.5, 0.0f) == Approx(0.5));
    CHECK(Envelope::shape(0.5, 0.7f) > 0.5);  // fast start
    CHECK(Envelope::shape(0.5, -0.7f) < 0.5); // slow start
}

TEST_CASE("curved segment matches the closed-form shape", "[env]") {
    Envelope e;
    e.prepare(48000.0, 64);
    e.setStart(36.0f);
    const EnvSegment segs[] = {{0.2, 0.0f, 0.8f}};
    e.setSegments(segs, 1);
    e.noteOn();
    std::vector<float> out(9600);
    e.process(out.data(), out.size());
    for (std::size_t i : {0u, 1000u, 4800u, 9000u}) {
        const double expected = 36.0 + (0.0 - 36.0) * Envelope::shape(static_cast<double>(i) / 9600.0, 0.8f);
        CHECK(out[i] == Approx(expected).margin(1e-3));
    }
}

TEST_CASE("envelope is block-size independent", "[env][determinism]") {
    auto run = [](std::size_t block) {
        Envelope e;
        e.prepare(44100.0, 512);
        e.setStart(1.0f);
        const EnvSegment segs[] = {{0.013, 0.2f, 0.5f}, {0.0, 0.9f, 0.0f}, {0.3, 0.0f, -0.4f}};
        e.setSegments(segs, 3);
        e.noteOn();
        std::vector<float> out(20000);
        for (std::size_t i = 0; i < out.size(); i += block) e.process(out.data() + i, std::min(block, out.size() - i));
        return out;
    };
    const auto ref = run(1);
    CHECK(run(7) == ref);
    CHECK(run(64) == ref);
    CHECK(run(1031) == ref);
}

// ---- P1-DSP-007 acceptance (contract docs/contracts/P1-DSP-007.md) ----

namespace {
constexpr double kRates[] = {44100.0, 48000.0, 96000.0, 192000.0};
} // namespace

TEST_CASE("stage durations are within 1 sample at 44.1, 48, 96 and 192 kHz", "[env][acceptance][samplerate]") {
    // Durations chosen so seconds * rate is fractional at every rate, plus a zero-length jump.
    const EnvSegment segs[] = {{0.0123457, 1.0f, 0.6f},  {0.1, 0.25f, -0.3f}, {0.0, 0.8f, 0.0f},
                               {0.0005003, 0.1f, 1.0f}, {0.7777, 0.0f, 0.0f}, {1.234567, 1.0f, -1.0f}};
    constexpr std::size_t kSegs = std::size(segs);
    for (const double sr : kRates) {
        INFO("rate " << sr);
        Envelope e;
        e.prepare(sr, 64);
        e.setStart(0.0f);
        e.setSegments(segs, kSegs);
        e.noteOn();
        std::array<std::size_t, kSegs> counted{};
        std::size_t total = 0;
        float sample = 0.0f;
        while (!e.finished()) {
            const std::size_t stage = e.stage();
            REQUIRE(stage < kSegs);
            e.process(&sample, 1); // one sample at a time: every sample is attributed to its stage
            ++counted[stage];
            ++total;
            REQUIRE(total < static_cast<std::size_t>(10.0 * sr)); // no runaway
        }
        double expectedTotal = 0.0;
        for (std::size_t s = 0; s < kSegs; ++s) {
            const double expected = segs[s].seconds * sr;
            INFO("stage " << s << " expected " << expected << " counted " << counted[s]);
            CHECK(std::abs(static_cast<double>(counted[s]) - expected) <= 1.0);
            expectedTotal += expected;
        }
        // finished() flips after the sum of the stage lengths (each rounded to the nearest sample).
        CHECK(std::abs(static_cast<double>(total) - expectedTotal) <= static_cast<double>(kSegs) * 0.5);
        CHECK(e.value() == segs[kSegs - 1].target);
    }
}

TEST_CASE("tension 0 is linear and every tension in [-1, 1] is monotone and bounded at every rate",
          "[env][acceptance][samplerate]") {
    struct Span {
        float from, to;
        double seconds;
    };
    // Rising and falling, a pitch drop in semitones, and a short and a long segment.
    const Span spans[] = {{0.0f, 1.0f, 0.05}, {1.0f, 0.0f, 0.6}, {36.0f, 0.0f, 0.15}, {-12.0f, 24.0f, 1.3}};
    std::vector<float> tensions;
    for (int i = -40; i <= 40; ++i) tensions.push_back(static_cast<float>(i) / 40.0f); // step 0.025
    for (const float t : {1e-7f, -1e-7f, 1e-6f, -1e-6f, 0.99999f, -0.99999f}) tensions.push_back(t);

    for (const double sr : kRates) {
        for (const Span& sp : spans) {
            const auto len = static_cast<std::size_t>(std::llround(sp.seconds * sr));
            std::vector<float> out(len + 16);
            const float lo = std::min(sp.from, sp.to), hi = std::max(sp.from, sp.to);
            const bool rising = sp.to > sp.from;
            for (const float tension : tensions) {
                INFO("rate " << sr << " from " << sp.from << " to " << sp.to << " tension " << tension);
                Envelope e;
                e.prepare(sr, 64);
                e.setStart(sp.from);
                const EnvSegment seg{sp.seconds, sp.to, tension};
                e.setSegments(&seg, 1);
                e.noteOn();
                e.process(out.data(), out.size());
                CHECK(out[0] == sp.from);
                CHECK(out[len] == sp.to); // lands exactly on the breakpoint, then holds
                CHECK(out.back() == sp.to);
                bool bounded = true, monotone = true, linear = true;
                for (std::size_t i = 0; i < out.size(); ++i) {
                    if (!(out[i] >= lo && out[i] <= hi)) bounded = false;
                    if (i > 0 && (rising ? out[i] < out[i - 1] : out[i] > out[i - 1])) monotone = false;
                    if (tension == 0.0f && i <= len) {
                        const double x = static_cast<double>(i) / static_cast<double>(len);
                        const double ideal = sp.from + (static_cast<double>(sp.to) - sp.from) * x;
                        if (std::abs(out[i] - ideal) > 1e-5 * std::max(1.0f, hi - lo)) linear = false;
                    }
                }
                CHECK(bounded);
                CHECK(monotone);
                CHECK(linear);
            }
        }
    }
}

TEST_CASE("shape() is monotone and bounded on [0, 1] for tension -1 to 1", "[env][acceptance]") {
    for (int ti = -100; ti <= 100; ++ti) {
        const float tension = static_cast<float>(ti) / 100.0f;
        INFO("tension " << tension);
        double prev = Envelope::shape(0.0, tension);
        CHECK(prev == 0.0);
        bool ok = true;
        for (int i = 1; i <= 1000; ++i) {
            const double v = Envelope::shape(static_cast<double>(i) / 1000.0, tension);
            if (!(v >= prev && v >= 0.0 && v <= 1.0)) ok = false;
            prev = v;
        }
        CHECK(ok);
        CHECK(Envelope::shape(1.0, tension) == Approx(1.0).margin(1e-12));
    }
}

TEST_CASE("non-finite tension is sanitised to a linear segment", "[env][robustness]") {
    const float bad[] = {std::numeric_limits<float>::quiet_NaN(), -std::numeric_limits<float>::quiet_NaN()};
    for (const float tension : bad) {
        CHECK(Envelope::shape(0.5, tension) == Approx(0.5));
        Envelope e;
        e.prepare(48000.0, 64);
        e.setStart(1.0f);
        const EnvSegment seg{0.01, 0.0f, tension};
        e.setSegments(&seg, 1);
        e.noteOn();
        std::vector<float> out(960 + 64);
        e.process(out.data(), out.size());
        bool finite = true;
        for (const float v : out) finite = finite && std::isfinite(v);
        CHECK(finite);
        CHECK(out[240] == Approx(0.5f).margin(1e-5)); // linear: halfway at half time (480 samples)
        CHECK(out.back() == 0.0f);
    }
    // Infinite tension clamps to the ends of the range.
    CHECK(Envelope::shape(0.5, std::numeric_limits<float>::infinity()) == Envelope::shape(0.5, 1.0f));
    CHECK(Envelope::shape(0.5, -std::numeric_limits<float>::infinity()) == Envelope::shape(0.5, -1.0f));
}
