// P3-DSP-001 / P3-DSP-002: automation lanes. 3 to 5 breakpoints with tension, any target, over
// 0 to 4 beats or 0 to 2 s. Evaluated per sample only while active (per block otherwise), with no
// zipper noise on the targeted parameter.
#include "dsp/AutomationLane.h"
#include "dsp/Envelope.h"
#include "AllocCounter.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

const std::array<LaneBreakpoint, 5> kFive{{{0.0f, 0.0f, 0.6f}, {0.1f, 1.0f, -0.5f}, {0.35f, 0.3f, 0.7f}, {0.7f, 0.8f, 0.0f},
                                           {1.0f, 0.5f, 0.0f}}};

/// Renders the whole lane (plus a tail) in blocks of `block`; inactive blocks hold value().
std::vector<float> render(AutomationLane& lane, std::size_t total, std::size_t block) {
    std::vector<float> out(total);
    lane.noteOn();
    for (std::size_t i = 0; i < total; i += block) {
        const std::size_t n = std::min(block, total - i);
        if (!lane.process(out.data() + i, n)) std::fill_n(out.data() + i, n, lane.value());
    }
    return out;
}

} // namespace

TEST_CASE("lane value at each breakpoint is exact within 1e-6", "[lane][p3]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        AutomationLane lane;
        lane.prepare(sr, 64);
        REQUIRE(lane.setBreakpoints(kFive));
        lane.setLengthSeconds(1.0);
        REQUIRE(lane.lengthSamples() == static_cast<std::size_t>(std::llround(sr)));
        const auto out = render(lane, lane.lengthSamples() + 500, 64);
        for (std::size_t k = 0; k < kFive.size(); ++k) {
            const std::size_t s = lane.breakpointSample(k);
            CHECK(s == static_cast<std::size_t>(std::llround(kFive[k].time * sr)));
            INFO("sr " << sr << ", breakpoint " << k << " at sample " << s);
            CHECK(out[s] == Approx(kFive[k].value).margin(1e-6));
        }
        // Holds the last value after the end, and the analytic valueAt agrees with the samples.
        CHECK(out.back() == Approx(0.5f).margin(1e-6));
        for (std::size_t i = 0; i < out.size(); i += 97)
            CHECK(out[i] == Approx(lane.valueAt(static_cast<double>(i) / sr)).margin(1e-5));
    }
}

TEST_CASE("lane is monotone and bounded between breakpoints", "[lane][p3]") {
    for (float tension : {0.9f, 0.4f, 0.0f, -0.4f, -0.9f}) {
        const std::array<LaneBreakpoint, 3> bps{{{0.0f, 0.2f, tension}, {0.5f, 0.9f, tension}, {1.0f, 0.1f, 0.0f}}};
        AutomationLane lane;
        lane.prepare(48000.0, 32);
        REQUIRE(lane.setBreakpoints(bps));
        lane.setLengthSeconds(0.25);
        const auto out = render(lane, lane.lengthSamples() + 1, 32);
        const std::size_t mid = lane.breakpointSample(1);
        INFO("tension " << tension);
        bool rising = true, falling = true, bounded = true;
        for (std::size_t i = 1; i <= mid; ++i) rising = rising && out[i] >= out[i - 1];
        for (std::size_t i = mid + 1; i < out.size(); ++i) falling = falling && out[i] <= out[i - 1];
        for (float v : out) bounded = bounded && v >= 0.1f - 1e-6f && v <= 0.9f + 1e-6f;
        CHECK(rising);
        CHECK(falling);
        CHECK(bounded);
        // Positive tension = fast start (above the straight line halfway through the rise).
        const float half = out[mid / 2];
        if (tension > 0.0f) CHECK(half > 0.55f + 0.01f);
        if (tension < 0.0f) CHECK(half < 0.55f - 0.01f);
        if (tension == 0.0f) CHECK(half == Approx(0.55f).margin(1e-3));
    }
}

TEST_CASE("lane length in beats converts at 100 and 260 BPM", "[lane][p3][tempo]") {
    AutomationLane lane;
    lane.prepare(48000.0, 64);
    REQUIRE(lane.setBreakpoints(kFive));
    lane.setLengthBeats(1.0, 100.0);
    CHECK(lane.tempoSynced());
    CHECK(lane.lengthSeconds() == Approx(0.6).margin(1e-12));
    CHECK(lane.lengthSamples() == 28800);
    lane.setLengthBeats(4.0, 100.0); // 2.4 s: beats mode is not capped at 2 s
    CHECK(lane.lengthSamples() == 115200);
    lane.setLengthBeats(4.0, 260.0);
    CHECK(lane.lengthSeconds() == Approx(4.0 * 60.0 / 260.0).margin(1e-12));
    CHECK(lane.lengthSamples() == 44308);
    CHECK(lane.breakpointSample(2) == static_cast<std::size_t>(std::llround(0.35 * 44307.692307692305)));
    lane.setLengthBeats(9.0, 260.0); // clamped to 4 beats
    CHECK(lane.lengthSamples() == 44308);

    lane.setLengthSeconds(0.5);
    CHECK_FALSE(lane.tempoSynced());
    CHECK(lane.lengthSamples() == 24000);
    lane.setLengthSeconds(3.0); // clamped to 2 s
    CHECK(lane.lengthSamples() == 96000);
    lane.setLengthSeconds(-1.0);
    CHECK(lane.lengthSamples() == 0);

    // A tempo change re-derives the length on the next note-on.
    lane.setLengthBeats(2.0, 150.0);
    const auto out = render(lane, 40000, 128);
    CHECK(out[lane.breakpointSample(1)] == Approx(1.0f).margin(1e-6));
    CHECK(lane.breakpointSample(4) == 38400);
}

TEST_CASE("lane settings are latched at note-on: mid-note setters leave the running note bit-identical", "[lane][p3][latch]") {
    const std::array<LaneBreakpoint, 3> other{{{0.2f, 0.9f, -0.7f}, {0.5f, -0.4f, 0.3f}, {0.8f, 0.1f, 0.0f}}};
    enum class Change { Breakpoints, Seconds, Beats, Tempo, All };
    for (Change change : {Change::Breakpoints, Change::Seconds, Change::Beats, Change::Tempo, Change::All}) {
        for (bool beatsBase : {false, true}) {
            AutomationLane a, b;
            for (AutomationLane* l : {&a, &b}) {
                l->prepare(48000.0, 128);
                REQUIRE(l->setBreakpoints(kFive));
                if (beatsBase) l->setLengthBeats(1.0, 120.0); // 0.5 s
                else l->setLengthSeconds(0.5);
                l->noteOn();
            }
            const std::size_t total = 40000;
            std::vector<float> ya(total), yb(total);
            bool changed = false;
            for (std::size_t i = 0; i < total; i += 128) {
                if (!changed && i >= 6016) { // mid-note, between breakpoints 1 and 2
                    changed = true;
                    if (change == Change::Breakpoints || change == Change::All) REQUIRE(b.setBreakpoints(other));
                    if (change == Change::Seconds || change == Change::All) b.setLengthSeconds(0.1);
                    if (change == Change::Beats) b.setLengthBeats(4.0, 120.0);
                    if (change == Change::Tempo || change == Change::All) b.setLengthBeats(1.0, 240.0);
                }
                const std::size_t n = std::min<std::size_t>(128, total - i);
                if (!a.process(ya.data() + i, n)) std::fill_n(ya.data() + i, n, a.value());
                if (!b.process(yb.data() + i, n)) std::fill_n(yb.data() + i, n, b.value());
            }
            INFO("change " << static_cast<int>(change) << ", beats base " << beatsBase);
            CHECK(std::equal(ya.begin(), ya.end(), yb.begin())); // bit-identical, including the held end value
            CHECK(a.value() == b.value());

            // The next note uses the new settings: same output as a lane configured that way from the start.
            AutomationLane c;
            c.prepare(48000.0, 128);
            REQUIRE(c.setBreakpoints(change == Change::Breakpoints || change == Change::All ? std::span<const LaneBreakpoint>(other)
                                                                                           : std::span<const LaneBreakpoint>(kFive)));
            if (change == Change::Seconds) c.setLengthSeconds(0.1);
            else if (change == Change::Beats) c.setLengthBeats(4.0, 120.0);
            else if (change == Change::Tempo || change == Change::All) c.setLengthBeats(1.0, 240.0);
            else if (beatsBase) c.setLengthBeats(1.0, 120.0);
            else c.setLengthSeconds(0.5);
            const auto yb2 = render(b, total, 128);
            const auto yc = render(c, total, 128);
            CHECK(std::equal(yb2.begin(), yb2.end(), yc.begin()));
            CHECK(b.lengthSamples() == c.lengthSamples());
        }
    }
}

TEST_CASE("lane rejects invalid breakpoint sets", "[lane][p3]") {
    AutomationLane lane;
    lane.prepare(48000.0, 64);
    REQUIRE(lane.setBreakpoints(kFive));
    const std::array<LaneBreakpoint, 2> two{{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
    const std::array<LaneBreakpoint, 6> six{};
    const std::array<LaneBreakpoint, 3> unsorted{{{0.0f, 0.0f, 0.0f}, {0.6f, 1.0f, 0.0f}, {0.4f, 0.5f, 0.0f}}};
    const std::array<LaneBreakpoint, 3> outside{{{0.0f, 0.0f, 0.0f}, {0.6f, 1.0f, 0.0f}, {1.2f, 0.5f, 0.0f}}};
    const std::array<LaneBreakpoint, 3> badTension{{{0.0f, 0.0f, 2.0f}, {0.6f, 1.0f, 0.0f}, {1.0f, 0.5f, 0.0f}}};
    CHECK_FALSE(lane.setBreakpoints(two));
    CHECK_FALSE(lane.setBreakpoints(six));
    CHECK_FALSE(lane.setBreakpoints(unsorted));
    CHECK_FALSE(lane.setBreakpoints(outside));
    CHECK_FALSE(lane.setBreakpoints(badTension));
    CHECK(lane.breakpointCount() == 5); // previous shape kept
    lane.setTarget(1234u);
    CHECK(lane.target() == 1234u);
}

TEST_CASE("lane is per-sample only while active and per-block otherwise", "[lane][p3]") {
    AutomationLane lane;
    lane.prepare(48000.0, 64);
    REQUIRE(lane.setBreakpoints(kFive));
    lane.setLengthSeconds(0.01); // 480 samples
    std::vector<float> buf(64, -7.0f);
    CHECK_FALSE(lane.active());
    CHECK_FALSE(lane.process(buf.data(), buf.size())); // not started: nothing written
    CHECK(buf[0] == -7.0f);
    lane.noteOn();
    CHECK(lane.active());
    int activeBlocks = 0;
    while (lane.process(buf.data(), buf.size())) ++activeBlocks;
    CHECK(activeBlocks == 8); // 480 samples span 7.5 blocks of 64: the 8th finishes and holds the end value
    CHECK_FALSE(lane.active());
    std::fill(buf.begin(), buf.end(), -7.0f);
    CHECK_FALSE(lane.process(buf.data(), buf.size()));
    CHECK(buf[0] == -7.0f); // inactive: untouched, read value() once per block
    CHECK(lane.value() == Approx(0.5f).margin(1e-6));

    lane.setEnabled(false);
    lane.noteOn();
    CHECK_FALSE(lane.active());
    CHECK_FALSE(lane.process(buf.data(), buf.size()));
}

TEST_CASE("lane output is block-size independent", "[lane][p3]") {
    AutomationLane lane;
    lane.prepare(48000.0, 1031);
    REQUIRE(lane.setBreakpoints(kFive));
    lane.setLengthSeconds(0.2);
    const auto ref = render(lane, 12000, 1);
    for (std::size_t block : {17u, 64u, 1031u}) {
        const auto out = render(lane, 12000, block);
        CHECK(out == ref);
    }
}

TEST_CASE("lane sweep on a gain has no zipper steps", "[lane][p3][zipper]") {
    // Gain 0 -> 1 -> 0.2 over 100 ms (curved segments) applied per sample to a full-scale DC and to
    // a 50 Hz sine: no step above 0.01 between samples, including the hand-over to per-block
    // evaluation when the lane ends.
    const std::array<LaneBreakpoint, 3> bps{{{0.0f, 0.0f, 0.5f}, {0.5f, 1.0f, -0.3f}, {1.0f, 0.2f, 0.0f}}};
    AutomationLane lane;
    lane.prepare(48000.0, 32);
    REQUIRE(lane.setBreakpoints(bps));
    lane.setLengthSeconds(0.1);
    std::vector<float> gain(32);
    std::vector<float> dc, sine;
    lane.noteOn();
    std::size_t n = 0;
    for (int block = 0; block < 300; ++block) {
        const bool perSample = lane.process(gain.data(), gain.size());
        for (std::size_t i = 0; i < gain.size(); ++i, ++n) {
            const float g = perSample ? gain[i] : lane.value();
            dc.push_back(g);
            sine.push_back(g * static_cast<float>(std::sin(2.0 * 3.141592653589793 * 50.0 * static_cast<double>(n) / 48000.0)));
        }
    }
    auto maxStep = [](const std::vector<float>& x) {
        float m = 0.0f;
        for (std::size_t i = 1; i < x.size(); ++i) m = std::max(m, std::abs(x[i] - x[i - 1]));
        return m;
    };
    INFO("max step DC " << maxStep(dc) << ", sine " << maxStep(sine));
    CHECK(maxStep(dc) < 0.01f);
    CHECK(maxStep(sine) < 0.01f);

    // The same lane read once per 32-sample block would zipper: per-sample evaluation is needed.
    std::vector<float> blocky(dc.size());
    for (std::size_t i = 0; i < dc.size(); ++i) blocky[i] = dc[i - i % 32];
    CHECK(maxStep(blocky) > 0.01f);
}

TEST_CASE("lane processing does not allocate", "[lane][p3][rt]") {
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out (sanitizer build: ASan, TSan or RTSan intercept allocation); RTSan covers this path");
    AutomationLane lane;
    lane.prepare(48000.0, 64);
    REQUIRE(lane.setBreakpoints(kFive));
    lane.setLengthBeats(1.0, 150.0);
    std::vector<float> buf(64);
    const long before = km::test::audioThreadAllocations();
    {
        km::test::AudioThreadScope audio;
        lane.noteOn();
        for (int i = 0; i < 400; ++i)
            if (!lane.process(buf.data(), buf.size())) buf[0] = lane.value();
    }
    CHECK(km::test::audioThreadAllocations() - before == 0);
    CHECK(km::test::allFinite(buf));
}

TEST_CASE("lane uses the envelope tension shape", "[lane][p3]") {
    // Same curve family as envelopes and drawn curves: value = v0 + (v1 - v0) * Envelope::shape(x, t).
    const std::array<LaneBreakpoint, 3> bps{{{0.0f, 2.0f, 0.8f}, {0.5f, -3.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}};
    AutomationLane lane;
    lane.prepare(48000.0, 64);
    REQUIRE(lane.setBreakpoints(bps));
    lane.setLengthSeconds(0.1);
    const auto out = render(lane, 4800, 64);
    for (std::size_t i = 0; i < 2400; i += 37) {
        const double x = static_cast<double>(i) / 2400.0;
        CHECK(out[i] == Approx(2.0 - 5.0 * Envelope::shape(x, 0.8f)).margin(1e-5));
    }
}
