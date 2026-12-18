// P3-DSP-003: parametric EQ with up to 20 bells. Static bells are RBJ peaking biquads; automated
// bells are TPT/ZDF state-variable bells (Simper) with per-sample coefficients only while a lane
// modulates them, per-block otherwise.
#include "dsp/AutomationLane.h"
#include "dsp/ParametricEq.h"
#include "AllocCounter.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kPi = std::numbers::pi;

/// Independent analytic RBJ peaking response (Audio EQ Cookbook), magnitude in dB at f.
double rbjPeakDb(double fs, double f0, double q, double gainDb, double f) {
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * f0 / fs;
    const double alpha = std::sin(w0) / (2.0 * q);
    const double b0 = 1.0 + alpha * A, b1 = -2.0 * std::cos(w0), b2 = 1.0 - alpha * A;
    const double a0 = 1.0 + alpha / A, a1 = -2.0 * std::cos(w0), a2 = 1.0 - alpha / A;
    const std::complex<double> z1 = std::polar(1.0, -2.0 * kPi * f / fs);
    const std::complex<double> h = (b0 + b1 * z1 + b2 * z1 * z1) / (a0 + a1 * z1 + a2 * z1 * z1);
    return 20.0 * std::log10(std::abs(h));
}

std::array<BellSettings, 20> twentyBells(bool automated) {
    std::array<BellSettings, 20> b{};
    for (std::size_t i = 0; i < b.size(); ++i) {
        b[i].enabled = true;
        b[i].automated = automated;
        b[i].freqHz = static_cast<float>(40.0 * std::pow(400.0, static_cast<double>(i) / 19.0)); // 40 Hz .. 16 kHz
        b[i].gainDb = static_cast<float>((i % 2 == 0 ? 6.0 : -4.0) * (1.0 - 0.03 * static_cast<double>(i)));
        b[i].q = static_cast<float>(0.7 + 0.17 * static_cast<double>(i));
    }
    return b;
}

/// Max |measured - analytic| in dB over 40 log-spaced bins from 30 Hz to 0.42 fs.
double cascadeErrorDb(double fs, const std::array<BellSettings, 20>& bells) {
    ParametricEq eq;
    eq.prepare(fs, 512);
    for (std::size_t i = 0; i < bells.size(); ++i) eq.setBell(i, bells[i]);
    const std::size_t n = 1u << 17;
    std::vector<float> x(n, 0.0f);
    x[0] = 1.0f;
    for (std::size_t i = 0; i < n; i += 512) eq.process(x.data() + i, 512);
    std::vector<std::complex<double>> spec(x.begin(), x.end());
    km::test::fftInPlace(spec);
    double worst = 0.0;
    for (int j = 0; j < 40; ++j) {
        const double fTarget = 30.0 * std::pow(0.42 * fs / 30.0, j / 39.0);
        const auto bin = static_cast<std::size_t>(std::lround(fTarget * static_cast<double>(n) / fs));
        const double f = static_cast<double>(bin) * fs / static_cast<double>(n);
        double analytic = 0.0;
        for (const auto& b : bells) analytic += rbjPeakDb(fs, b.freqHz, b.q, b.gainDb, f);
        const double measured = 20.0 * std::log10(std::abs(spec[bin]));
        worst = std::max(worst, std::abs(measured - analytic));
    }
    return worst;
}

double maxStep(const std::vector<float>& x) {
    double m = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i) m = std::max(m, static_cast<double>(std::abs(x[i] - x[i - 1])));
    return m;
}

/// Runs a lane-automated bell (frequency from `lane`) over `input` in blocks of `block`.
std::vector<float> runAutomated(double fs, AutomationLane& lane, std::vector<float> input, std::size_t block, float gainDb,
                                float q) {
    ParametricEq eq;
    eq.prepare(fs, static_cast<int>(block));
    BellSettings b;
    b.enabled = true;
    b.automated = true;
    b.freqHz = lane.value();
    b.gainDb = gainDb;
    b.q = q;
    eq.setBell(0, b);
    std::vector<float> freq(block);
    lane.noteOn();
    for (std::size_t i = 0; i < input.size(); i += block) {
        const std::size_t n = std::min(block, input.size() - i);
        if (lane.process(freq.data(), n)) {
            eq.setModulation(0, freq.data(), nullptr, nullptr);
        } else {
            b.freqHz = lane.value(); // per-block once the lane is done
            eq.setBell(0, b);
        }
        eq.process(input.data() + i, n);
    }
    return input;
}

} // namespace

TEST_CASE("20 static bells match the analytic RBJ cascade within 0.1 dB", "[eq][p3]") {
    for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const double err = cascadeErrorDb(fs, twentyBells(false));
        INFO("fs " << fs << ": max error " << err << " dB");
        CHECK(err < 0.1);
    }
}

TEST_CASE("automated (SVF) bells with static values match the same cascade within 0.1 dB", "[eq][p3]") {
    // Simper's TPT bell has the RBJ peaking transfer function (same prewarped bilinear transform).
    for (double fs : {48000.0, 192000.0}) {
        const double err = cascadeErrorDb(fs, twentyBells(true));
        INFO("fs " << fs << ": max error " << err << " dB");
        CHECK(err < 0.1);
    }
}

TEST_CASE("automated bell sweep 200 to 900 Hz in 50 ms has no clicks and is stable at 192 kHz", "[eq][p3][zipper]") {
    const std::array<LaneBreakpoint, 3> sweep{{{0.0f, 200.0f, 0.0f}, {1.0f, 900.0f, 0.0f}, {1.0f, 900.0f, 0.0f}}};
    for (double fs : {48000.0, 192000.0}) {
        for (int kind = 0; kind < 2; ++kind) { // 0: DC 0.5, 1: 50 Hz sine at 0.5
            AutomationLane lane;
            lane.prepare(fs, 64);
            REQUIRE(lane.setBreakpoints(sweep));
            lane.setLengthSeconds(0.05);
            std::vector<float> in(static_cast<std::size_t>(0.2 * fs));
            for (std::size_t i = 0; i < in.size(); ++i)
                in[i] = kind == 0 ? 0.5f : static_cast<float>(0.5 * std::sin(2.0 * kPi * 50.0 * static_cast<double>(i) / fs));
            const auto out = runAutomated(fs, lane, in, 64, 12.0f, 2.0f);
            INFO("fs " << fs << (kind == 0 ? " DC" : " 50 Hz") << ": max step " << maxStep(out) << " (input " << maxStep(in) << ")");
            CHECK(km::test::allFinite(out));
            CHECK(maxStep(out) < 0.02);
            CHECK(km::test::peakAbs(out) < 1.0f);
        }
    }
}

TEST_CASE("the same sweep stepped once per block (no lane modulation) has no clicks either", "[eq][p3][zipper][followup]") {
    // The case above feeds a per-sample frequency buffer (setModulation). The other path of
    // P3-DSP-003 is the per-block one: the control side calls setBell() with the swept frequency once
    // per block and the coefficients move once per block (the bell stays automated, an SVF).
    for (double fs : {48000.0, 192000.0}) {
        for (std::size_t block : {std::size_t{32}, std::size_t{64}}) {
            for (int kind = 0; kind < 2; ++kind) { // 0: DC 0.5, 1: 50 Hz sine at 0.5
                std::vector<float> in(static_cast<std::size_t>(0.2 * fs));
                for (std::size_t i = 0; i < in.size(); ++i)
                    in[i] = kind == 0 ? 0.5f : static_cast<float>(0.5 * std::sin(2.0 * kPi * 50.0 * static_cast<double>(i) / fs));
                ParametricEq eq;
                eq.prepare(fs, static_cast<int>(block));
                BellSettings b;
                b.enabled = true;
                b.automated = true;
                b.gainDb = 12.0f;
                b.q = 2.0f;
                const double sweepSamples = 0.05 * fs;
                std::size_t blocks = 0;
                std::vector<float> out = in;
                for (std::size_t i = 0; i < out.size(); i += block) {
                    const double t = std::min(1.0, static_cast<double>(i) / sweepSamples);
                    b.freqHz = static_cast<float>(200.0 + 700.0 * t);
                    eq.setBell(0, b);
                    eq.process(out.data() + i, std::min(block, out.size() - i));
                    ++blocks;
                }
                INFO("fs " << fs << " block " << block << (kind == 0 ? " DC" : " 50 Hz") << ": max step " << maxStep(out)
                           << " (input " << maxStep(in) << "), coefficient updates " << eq.coefficientUpdates() << " in " << blocks
                           << " blocks");
                CHECK(km::test::allFinite(out));
                CHECK(maxStep(out) < 0.02);
                CHECK(km::test::peakAbs(out) < 1.0f);
                CHECK(eq.coefficientUpdates() <= blocks); // once per block, never per sample
            }
        }
    }
}

TEST_CASE("automated bell survives extreme sweeps", "[eq][p3]") {
    // 20 Hz to 0.49 fs and back in 5 ms, Q 20, +24 dB, full-scale noise: finite and bounded.
    const std::array<LaneBreakpoint, 3> sweep{{{0.0f, 20.0f, 0.5f}, {0.5f, 90000.0f, -0.5f}, {1.0f, 20.0f, 0.0f}}};
    for (double fs : {44100.0, 192000.0}) {
        AutomationLane lane;
        lane.prepare(fs, 32);
        REQUIRE(lane.setBreakpoints(sweep));
        lane.setLengthSeconds(0.005);
        std::vector<float> in(static_cast<std::size_t>(0.05 * fs));
        std::uint32_t s = 12345u;
        for (auto& v : in) {
            s = s * 1664525u + 1013904223u;
            v = static_cast<float>(s >> 8) / 8388608.0f - 1.0f;
        }
        const auto out = runAutomated(fs, lane, in, 32, 24.0f, 20.0f);
        CHECK(km::test::allFinite(out));
        CHECK(km::test::peakAbs(out) < 400.0f); // +24 dB at Q 20 on noise, no blow-up
    }
}

TEST_CASE("per-sample coefficients only while a lane modulates the bell", "[eq][p3]") {
    ParametricEq eq;
    eq.prepare(48000.0, 64);
    BellSettings b;
    b.enabled = true;
    b.automated = true;
    b.freqHz = 300.0f;
    b.gainDb = 6.0f;
    eq.setBell(0, b);
    std::vector<float> x(64, 0.1f), f(64, 400.0f);
    const auto c0 = eq.coefficientUpdates();
    eq.process(x.data(), x.size());
    eq.process(x.data(), x.size());
    CHECK(eq.coefficientUpdates() == c0); // static values: no recomputation
    eq.setModulation(0, f.data(), nullptr, nullptr);
    eq.process(x.data(), x.size());
    CHECK(eq.coefficientUpdates() == c0 + 64); // modulated: once per sample
    eq.process(x.data(), x.size());            // modulation applies to one call only
    CHECK(eq.coefficientUpdates() == c0 + 64);
    eq.setBell(0, b); // unchanged values: nothing to do
    CHECK(eq.coefficientUpdates() == c0 + 64);
    b.freqHz = 500.0f;
    eq.setBell(0, b); // one per-block update
    CHECK(eq.coefficientUpdates() == c0 + 65);
}

TEST_CASE("EQ passes the signal unchanged without enabled bells or at 0 dB", "[eq][p3]") {
    ParametricEq eq;
    eq.prepare(48000.0, 128);
    std::vector<float> x(128), y;
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(std::sin(0.1 * static_cast<double>(i)));
    y = x;
    eq.process(y.data(), y.size());
    CHECK(y == x);
    BellSettings b;
    b.enabled = true;
    b.gainDb = 0.0f;
    eq.setBell(3, b);
    b.automated = true;
    eq.setBell(7, b);
    y = x;
    eq.process(y.data(), y.size());
    double worst = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(y[i] - x[i])));
    CHECK(worst < 1e-6);
}

TEST_CASE("re-enabling a bell starts from a clean state", "[eq][p3]") {
    // A bell disabled mid-signal keeps its last state while bypassed; on enable it must start from
    // zero, exactly like a fresh EQ, not ring out the stale state.
    for (bool automated : {false, true}) {
        for (bool sameSettings : {true, false}) {
            BellSettings on;
            on.enabled = true;
            on.automated = automated;
            on.freqHz = 80.0f;
            on.gainDb = 18.0f;
            on.q = 12.0f;
            ParametricEq eq;
            eq.prepare(48000.0, 128);
            eq.setBell(0, on);
            std::vector<float> loud(4800);
            for (std::size_t i = 0; i < loud.size(); ++i)
                loud[i] = static_cast<float>(0.9 * std::sin(2.0 * kPi * 80.0 * static_cast<double>(i) / 48000.0));
            eq.process(loud.data(), loud.size()); // rings hard, state far from zero

            BellSettings off = on;
            off.enabled = false;
            eq.setBell(0, off);
            std::vector<float> gap(1000, 0.0f);
            eq.process(gap.data(), gap.size());
            CHECK(km::test::peakAbs(gap) == 0.0f); // bypassed

            BellSettings again = on;
            if (!sameSettings) again.freqHz = 120.0f;
            eq.setBell(0, again);
            ParametricEq fresh;
            fresh.prepare(48000.0, 128);
            fresh.setBell(0, again);
            std::vector<float> x(2000, 0.0f), y(2000, 0.0f);
            x[500] = y[500] = 0.5f;
            eq.process(x.data(), x.size());
            fresh.process(y.data(), y.size());
            INFO("automated " << automated << ", same settings " << sameSettings << ": first 500 samples peak "
                              << km::test::peakAbs(std::vector<float>(x.begin(), x.begin() + 500)));
            CHECK(std::equal(x.begin(), x.end(), y.begin()));
        }
    }
}

TEST_CASE("EQ output is block-size independent", "[eq][p3]") {
    const std::array<LaneBreakpoint, 3> sweep{{{0.0f, 200.0f, 0.3f}, {0.6f, 900.0f, -0.2f}, {1.0f, 400.0f, 0.0f}}};
    std::vector<float> in(9000);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<float>(std::sin(0.013 * static_cast<double>(i)) + 0.3 * std::sin(0.31 * static_cast<double>(i)));
    auto run = [&](std::size_t block) {
        AutomationLane lane;
        lane.prepare(48000.0, static_cast<int>(block));
        REQUIRE(lane.setBreakpoints(sweep));
        lane.setLengthSeconds(0.1);
        return runAutomated(48000.0, lane, in, block, 9.0f, 1.5f);
    };
    const auto ref = run(1);
    for (std::size_t block : {17u, 64u, 1031u}) CHECK(run(block) == ref);
}

TEST_CASE("EQ is stable, finite and allocation-free for extreme input and settings", "[eq][p3][rt]") {
    ParametricEq eq;
    eq.prepare(192000.0, 64);
    const auto bells = twentyBells(false);
    for (std::size_t i = 0; i < bells.size(); ++i) {
        BellSettings b = bells[i];
        if (i == 0) b.freqHz = 0.0f;       // clamped up
        if (i == 1) b.freqHz = 1.0e6f;     // clamped below Nyquist
        if (i == 2) b.q = 0.0f;            // clamped
        if (i == 3) b.gainDb = 200.0f;     // clamped
        if (i == 4) b.automated = true;
        eq.setBell(i, b);
    }
    std::vector<float> x(64, 0.0f);
    std::vector<float> f(64, 1.0e7f);
    x[0] = 1.0f;
    const long before = km::test::audioThreadAllocations();
    std::vector<float> out;
    out.reserve(192000);
    {
        km::test::AudioThreadScope audio;
        for (int b = 0; b < 3000; ++b) {
            if (b == 10) x[0] = 1.0e6f;
            if (b == 20) x[0] = 1.0e-30f;
            if (b == 30) eq.setModulation(4, f.data(), nullptr, nullptr);
            eq.process(x.data(), x.size());
            out.insert(out.end(), x.begin(), x.end()); // capacity reserved: no allocation
            std::fill(x.begin(), x.end(), 0.0f);
        }
    }
    CHECK(km::test::allFinite(out));
    // Impulse response decays: the last 0.5 s is below -120 dB relative to the 1e6 kick.
    float tail = 0.0f;
    for (std::size_t i = out.size() - 96000; i < out.size(); ++i) tail = std::max(tail, std::abs(out[i]));
    CHECK(tail < 1.0e6f * 1.0e-6f);
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out (sanitizer build: ASan, TSan or RTSan intercept allocation); RTSan covers this path");
    CHECK(km::test::audioThreadAllocations() - before == 0);
}
