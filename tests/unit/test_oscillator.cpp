#include "dsp/Oscillator.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <catch2/catch_approx.hpp>

#include <cmath>
#include <limits>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {
std::vector<float> render(Waveform w, float hz, double sr, std::size_t n, double startPhase = 0.0) {
    Oscillator o;
    o.prepare(sr, 512);
    o.setWaveform(w);
    o.setStartPhase(startPhase);
    o.noteOn();
    std::vector<float> out(n);
    o.process(hz, out.data(), n);
    return out;
}
} // namespace

TEST_CASE("oscillator output is finite, bounded and DC free", "[osc]") {
    const auto w = GENERATE(Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square);
    const auto x = render(w, 110.0f, 48000.0, 48000);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.2f);
    CHECK(std::abs(km::test::mean(x)) < 0.01);
}

TEST_CASE("oscillator phase reset gives identical output on every note-on", "[osc][determinism]") {
    Oscillator o;
    o.prepare(48000.0, 512);
    o.setWaveform(Waveform::Saw);
    o.setStartPhase(0.3);
    std::vector<float> a(4096), b(4096);
    o.noteOn();
    o.process(55.0f, a.data(), a.size());
    o.process(77.0f, b.data(), b.size()); // advance to an arbitrary phase
    o.noteOn();
    o.process(55.0f, b.data(), b.size());
    CHECK(a == b);
}

TEST_CASE("band-limited saw and square alias far less than naive", "[osc][aliasing]") {
    // 2637 Hz at 48 kHz: naive saw aliasing is about -12 dB; PolyBLEP brings it below -25 dB.
    const auto saw = render(Waveform::Saw, 2637.0f, 48000.0, 16384);
    const auto sq = render(Waveform::Square, 2637.0f, 48000.0, 16384);
    const auto tri = render(Waveform::Triangle, 2637.0f, 48000.0, 16384);
    CHECK(km::test::aliasingDb(saw, 2637.0, 48000.0) < -25.0);
    CHECK(km::test::aliasingDb(sq, 2637.0, 48000.0) < -25.0);
    CHECK(km::test::aliasingDb(tri, 2637.0, 48000.0) < -45.0);
}

TEST_CASE("sine with start phase 0.25 starts at its peak", "[osc]") {
    const auto x = render(Waveform::Sine, 50.0f, 48000.0, 4, 0.25);
    CHECK(x[0] > 0.9999f);
}

TEST_CASE("non-finite frequency holds the phase instead of poisoning it", "[osc][robustness]") {
    // std::clamp passes NaN through, so a single NaN frequency used to leave the phase NaN for good.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (const Waveform w : {Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square}) {
        Oscillator o;
        o.prepare(48000.0, 64);
        o.setWaveform(w);
        o.setStartPhase(0.1);
        o.noteOn();
        std::vector<float> f(64, 100.0f), out(64);
        f[3] = nan;
        f[4] = -nan;
        f[5] = -inf;
        o.process(f.data(), out.data(), out.size());
        CHECK(km::test::allFinite(out));
        CHECK(std::isfinite(o.phase()));
        // NaN and -inf give dt = 0 (phase held): 61 steps of 100 Hz from 0.1.
        CHECK(o.phase() == Approx(0.1 + 61.0 * 100.0 / 48000.0).margin(1e-12));

        o.process(nan, out.data(), out.size()); // constant-frequency overload
        CHECK(km::test::allFinite(out));
        CHECK(o.phase() == Approx(0.1 + 61.0 * 100.0 / 48000.0).margin(1e-12));

        o.process(inf, out.data(), out.size()); // +inf clamps to Nyquist, as before
        CHECK(km::test::allFinite(out));
        CHECK(std::isfinite(o.phase()));
    }
}
