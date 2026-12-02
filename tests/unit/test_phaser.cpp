// Phaser (feature P3-DSP-009): notch positions for a 6-stage chain, stability at maximum
// resonance, robustness. BRIEF 6.1, DECISIONS D-054.
#include "dsp/Phaser.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<Phaser> make(double sr, int stages, float hz, float res, float mix = 0.5f) {
    auto p = std::make_unique<Phaser>();
    p->prepare(sr, 256);
    p->setStages(stages);
    p->setFrequency(hz);
    p->setResonance(res);
    p->setMix(mix);
    p->reset();
    return p;
}

/// Independent prediction: tan(w_m / 2) = tan(pi fb / fs) tan((2m + 1) pi / (2N)).
double predictedNotch(double sr, double fb, int stages, int m) {
    const double t = std::tan(std::numbers::pi * fb / sr) * std::tan((2.0 * m + 1.0) * std::numbers::pi / (2.0 * stages));
    return sr / std::numbers::pi * std::atan(t);
}

} // namespace

TEST_CASE("Phaser: notches of a 6-stage chain at predicted positions within 3%", "[phaser]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (float fb : {150.0f, 600.0f, 2000.0f}) {
            for (float res : {0.0f, 0.5f, 0.9f}) {
                auto p = make(sr, 6, fb, res);
                // 1.5 s: long enough for the slow low-frequency resonance at high sample rates.
                const auto h = impulseResponse(*p, static_cast<std::size_t>(1.5 * sr));
                for (int m = 0; m < 3; ++m) {
                    const double f = predictedNotch(sr, fb, 6, m);
                    CHECK(std::abs(p->notchHz(m) / f - 1.0) < 1e-9);
                    const double got = refineNotchHz(h, sr, 0.8 * f, 1.25 * f);
                    INFO("sr " << sr << " fb " << fb << " res " << res << " notch " << m << " predicted " << f << " got " << got);
                    CHECK(std::abs(got / f - 1.0) <= 0.03);
                    if (res == 0.0f) CHECK(toDb(dtftMag(h, got, sr)) < -40.0);
                }
                CHECK(p->notchHz(3) < 0.0); // a 6-stage chain has exactly 3 notches below Nyquist
            }
        }
    }
}

TEST_CASE("Phaser: stable for resonance at the maximum setting", "[phaser]") {
    for (double sr : {44100.0, 48000.0, 192000.0}) {
        for (int stages : {1, 2, 6, Phaser::kMaxStages}) {
            for (float fb : {20.0f, 1000.0f, 15000.0f}) {
                auto p = make(sr, stages, fb, 1.0f, 1.0f); // clamps to kMaxResonance
                const auto sec = static_cast<std::size_t>(sr);
                auto x = noise(sec / 10, 1.0f, 2u);
                x.resize(5 * sec, 0.0f);
                const auto y = processChunked(*p, x, 256);
                INFO("sr " << sr << " stages " << stages << " fb " << fb);
                REQUIRE(allFinite(y));
                CHECK(peakAbs(y) < 200.0f);
                // Decaying, not growing: at 20 Hz with 12 stages and 192 kHz the DC resonance has a
                // time constant of about 9.5 s, so the check is a falling level, not silence.
                auto rms = [&](std::size_t from) {
                    double s = 0.0;
                    for (std::size_t i = from; i < from + sec; ++i) s += static_cast<double>(y[i]) * y[i];
                    return std::sqrt(s / static_cast<double>(sec));
                };
                CHECK(rms(4 * sec) <= std::max(0.9 * rms(sec), 1e-6));
                CHECK_FALSE(anySubnormal(y));
            }
        }
    }
}

TEST_CASE("Phaser: block-size independence, extreme inputs, no DC drift, mix 0", "[phaser]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto in = noise(20000, 0.5f, 4u);
        auto ref = make(sr, 6, 700.0f, 0.8f);
        const auto yr = processChunked(*ref, in, 64);
        REQUIRE(allFinite(yr));
        for (std::size_t block : {1u, 17u, 64u, 1031u}) {
            auto p = make(sr, 6, 700.0f, 0.8f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(yr, processChunked(*p, in, block)) == 0.0f);
        }
    }
    for (float v : {1.0e6f, 1.0e-30f, 1.0e-40f, 0.0f}) {
        auto p = make(48000.0, 12, 300.0f, Phaser::kMaxResonance);
        std::vector<float> x(48000, v);
        x[0] = -v;
        const auto y = processChunked(*p, x, 256);
        INFO("value " << v);
        CHECK(allFinite(y));
        if (std::fpclassify(v) != FP_SUBNORMAL) CHECK_FALSE(anySubnormal(y)); // a subnormal input may pass the dry path
    }
    auto p = make(48000.0, 6, 700.0f, 0.9f);
    const auto y = processChunked(*p, noise(480000, 0.5f, 12u), 32);
    CHECK(std::abs(mean(y)) < 1e-2);

    auto dry = make(48000.0, 6, 700.0f, 0.9f, 0.0f);
    const auto in = noise(4096, 1.0f, 3u);
    CHECK(maxAbsDiff(in, processChunked(*dry, in, 64)) == 0.0f);
}
