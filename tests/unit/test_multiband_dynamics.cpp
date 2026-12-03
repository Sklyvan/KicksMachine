// MultibandDynamics (feature P3-DSP-018): LR4 crossover flat sum, upward-only semantics, the
// static gain law, attack and release timing, block-size independence, linked stereo, robustness.
// BRIEF 6.1, DECISIONS D-100 to D-102.
#include "dsp/Crossover.h"
#include "dsp/MultibandDynamics.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

/// Amplitude of the component at exactly `bin` cycles per n samples (rectangular window, coherent).
double toneAmp(const std::vector<float>& x, std::size_t from, std::size_t n, std::size_t bin) {
    std::complex<double> acc(0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double ph = -2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i) / static_cast<double>(n);
        acc += static_cast<double>(x[from + i]) * std::polar(1.0, ph);
    }
    return 2.0 * std::abs(acc) / static_cast<double>(n);
}

std::vector<float> sine(std::size_t n, double hz, double sr, float amp) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
    return x;
}

/// A synthetic kick: 50 Hz body with a pitch drop and a 2 ms click, exponential decay, repeated.
std::vector<float> kicks(std::size_t n, double sr, float amp) {
    std::vector<float> x(n, 0.0f);
    const auto period = static_cast<std::size_t>(0.375 * sr);
    double ph = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i % period) / sr;
        if (i % period == 0) ph = 0.0;
        ph += 2.0 * std::numbers::pi * (50.0 + 250.0 * std::exp(-t / 0.015)) / sr;
        const double click = t < 0.002 ? 0.5 * std::sin(2.0 * std::numbers::pi * 3000.0 * t) : 0.0;
        x[i] = amp * static_cast<float>((std::sin(ph) + click) * std::exp(-t / 0.12));
    }
    return x;
}

struct Mono {
    MultibandDynamics& d;
    void process(float* x, std::size_t n) { d.process(x, nullptr, n); }
};

} // namespace

TEST_CASE("Crossover: LR4 bands are -6 dB at the crossover and sum flat", "[dynamics][crossover]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (auto [f1, f2] : {std::pair{120.0, 2500.0}, std::pair{40.0, 500.0}, std::pair{1000.0, 16000.0}}) {
            ThreeBandSplit s;
            s.setGains(tptGain(f1, sr), tptGain(f2, sr));
            s.reset();
            const std::size_t n = 1 << 16;
            std::vector<float> h[4];
            for (auto& v : h) v.assign(n, 0.0f);
            for (std::size_t i = 0; i < n; ++i) {
                float b[3];
                s.tick(i == 0 ? 1.0f : 0.0f, b);
                h[0][i] = b[0];
                h[1][i] = b[1];
                h[2][i] = b[2];
                h[3][i] = b[0] + b[1] + b[2];
            }
            INFO("sr " << sr << ", crossovers " << f1 << " / " << f2);
            const double sum = std::min(sr * 0.45, 20000.0);
            double worst = 0.0;
            for (double f = 20.0; f <= sum; f *= 1.01) worst = std::max(worst, std::abs(toDb(dtftMag(h[3], f, sr))));
            INFO("worst sum deviation " << worst << " dB");
            CHECK(worst < 0.1);
            // LR4: each side of a crossover is -6.02 dB there.
            CHECK(std::abs(toDb(dtftMag(h[0], f1, sr)) + 6.02) < 0.05);
            if (f2 < 0.45 * sr) CHECK(std::abs(toDb(dtftMag(h[2], f2, sr)) + 6.02) < 0.05);
        }
    }
}

TEST_CASE("MultibandDynamics: depth 0 is the flat allpass sum, within 0.1 dB", "[dynamics][crossover]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        MultibandDynamics d;
        d.setDepth(0.0f);
        d.prepare(sr, 64);
        Mono m{d};
        const auto h = impulseResponse(m, 1 << 16);
        double worst = 0.0;
        for (double f = 20.0; f <= 20000.0; f *= 1.01) worst = std::max(worst, std::abs(toDb(dtftMag(h, f, sr))));
        INFO("sr " << sr << ": worst deviation " << worst << " dB");
        CHECK(worst < 0.1);
    }
}

TEST_CASE("MultibandDynamics: static gain law", "[dynamics]") {
    MultibandDynamics d;
    d.prepare(48000.0, 64);
    d.setBand(1, {-20.0f, 4.0f, -40.0f, 2.0f});
    d.setMaxUpwardDb(12.0f);
    CHECK(d.staticGainDb(1, -30.0f) == 0.0f);
    CHECK(std::abs(d.staticGainDb(1, -8.0f) + 9.0f) < 1e-5f);  // 12 dB over at 4:1
    CHECK(std::abs(d.staticGainDb(1, -50.0f) - 5.0f) < 1e-5f);  // 10 dB under at 2:1
    CHECK(std::abs(d.staticGainDb(1, -100.0f) - 12.0f) < 1e-5f); // capped
    d.setMode(DynamicsMode::UpwardOnly);
    CHECK(d.staticGainDb(1, -8.0f) == 0.0f);
    CHECK(std::abs(d.staticGainDb(1, -50.0f) - 5.0f) < 1e-5f);
    d.setMode(DynamicsMode::DownwardOnly);
    CHECK(std::abs(d.staticGainDb(1, -8.0f) + 9.0f) < 1e-5f);
    CHECK(d.staticGainDb(1, -50.0f) == 0.0f);
}

TEST_CASE("MultibandDynamics: steady-state gain follows the static law", "[dynamics]") {
    constexpr double sr = 48000.0;
    constexpr std::size_t n = 1 << 15, settle = 48000;
    const std::size_t bin = 341; // 499.5 Hz on a 32768 frame at 48 kHz: mid band, little leak
    const double hz = static_cast<double>(bin) * sr / static_cast<double>(n);
    for (auto [mode, amp] : {std::pair{DynamicsMode::UpwardOnly, 0.003f}, std::pair{DynamicsMode::DownwardOnly, 0.5f},
                             std::pair{DynamicsMode::Both, 0.003f}, std::pair{DynamicsMode::Both, 0.5f}}) {
        MultibandDynamics d;
        d.prepare(sr, 64);
        d.setMode(mode);
        // Only the mid band acts: the leak of the tone into the outer bands must not be boosted.
        d.setBand(0, {12.0f, 1.0f, -80.0f, 1.0f});
        d.setBand(2, {12.0f, 1.0f, -80.0f, 1.0f});
        d.setBand(1, {-20.0f, 4.0f, -40.0f, 4.0f});
        d.reset();
        auto x = sine(settle + n, hz, sr, amp);
        const double in = toneAmp(x, settle, n, bin);
        Mono m{d};
        x = processChunked(m, x, 64);
        const double measured = toDb(toneAmp(x, settle, n, bin) / in);
        const float level = static_cast<float>(10.0 * std::log10(0.5 * amp * amp));
        const double expected = d.staticGainDb(1, level);
        INFO("mode " << static_cast<int>(mode) << ", amp " << amp << ": " << measured << " dB, law " << expected << " dB");
        CHECK(std::abs(measured - expected) < 0.2);
        CHECK(std::abs(expected) > 5.0);
    }
}

TEST_CASE("MultibandDynamics: upward-only never reduces a band of a loud signal", "[dynamics][upward]") {
    constexpr double sr = 48000.0;
    constexpr std::size_t n = 1 << 15;
    const std::size_t bins[3] = {41, 683, 5461}; // 60 Hz, 1 kHz, 8 kHz
    std::vector<float> x(n * 3, 0.0f);
    for (std::size_t b : bins) {
        const auto t = sine(x.size(), static_cast<double>(b) * sr / static_cast<double>(n), sr, 0.3f);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] += t[i];
    }
    // The kick train adds onsets and decays (the gain moves); the tones are measured on top.
    const auto k = kicks(x.size(), sr, 0.4f);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] += k[i];

    auto run = [&](float depth, float upThreshold, float attackMs) {
        MultibandDynamics d;
        d.prepare(sr, 64);
        d.setMode(DynamicsMode::UpwardOnly);
        d.setDepth(depth);
        d.setTimes(attackMs, 50.0f);
        // Thresholds that a full mix would cross: downward would pull every band down hard.
        for (int b = 0; b < 3; ++b) d.setBand(b, {-40.0f, 20.0f, upThreshold, 8.0f});
        d.reset();
        std::vector<float> y = x;
        float minGain = 1e9f;
        for (std::size_t i = 0; i < y.size(); i += 64) {
            d.process(y.data() + i, nullptr, 64);
            for (int b = 0; b < 3; ++b) minGain = std::min(minGain, d.gainDb(b));
        }
        return std::pair{y, minGain};
    };
    const auto [neutral, unusedGain] = run(0.0f, -10.0f, 1.0f);
    (void)unusedGain;
    for (float th : {-30.0f, -10.0f, 0.0f}) {
        for (float att : {0.1f, 5.0f}) {
            const auto [y, minGain] = run(1.0f, th, att);
            CHECK(minGain >= 0.0f);
            for (std::size_t b : bins) {
                // Second and third frames: past the start-up.
                for (std::size_t f = 1; f < 3; ++f) {
                    const double diff = toDb(toneAmp(y, f * n, n, b) / toneAmp(neutral, f * n, n, b));
                    INFO("threshold " << th << ", attack " << att << " ms, bin " << b << ", frame " << f << ": " << diff << " dB");
                    CHECK(diff > -0.5);
                }
            }
        }
    }
}

TEST_CASE("MultibandDynamics: downward-only never raises a band", "[dynamics]") {
    MultibandDynamics d;
    d.prepare(48000.0, 64);
    d.setMode(DynamicsMode::DownwardOnly);
    d.setTimes(0.1f, 5.0f);
    d.reset();
    auto x = kicks(48000, 48000.0, 0.8f);
    float maxGain = -1e9f;
    for (std::size_t i = 0; i < x.size(); ++i) {
        d.process(x.data() + i, nullptr, 1);
        for (int b = 0; b < 3; ++b) maxGain = std::max(maxGain, d.gainDb(b));
    }
    CHECK(maxGain <= 0.0f);
}

TEST_CASE("MultibandDynamics: attack and release times", "[dynamics][ballistics]") {
    // A 1 kHz tone (mid band) steps from -40 to -6 dBFS and back. Downward only, -24 dB
    // threshold at 4:1: the gain target moves between 0 and -11.3 dB (level -9 dB). t63 is the time the gain
    // takes to cover 63 % of the step. The detector adds about 2 to 4 ms (two 2 ms one-poles
    // on the power, D-101) to the attack and, on the fall, the time its level takes to drop
    // below the threshold (dB falls at 4.3 dB per 2 ms).
    constexpr double sr = 48000.0;
    const std::size_t step = 24000, len = 96000;
    for (auto [attack, release] : {std::pair{1.0f, 50.0f}, std::pair{10.0f, 200.0f}, std::pair{30.0f, 500.0f}}) {
        MultibandDynamics d;
        d.prepare(sr, 64);
        d.setMode(DynamicsMode::DownwardOnly);
        d.setTimes(attack, release);
        d.setBand(1, {-24.0f, 4.0f, -40.0f, 1.0f});
        d.reset();
        auto x = sine(len, 1000.0, sr, 1.0f);
        for (std::size_t i = 0; i < len; ++i) x[i] *= (i >= step && i < 2 * step) ? 0.5f : 0.01f;
        std::vector<float> g(len);
        for (std::size_t i = 0; i < len; ++i) {
            d.process(x.data() + i, nullptr, 1);
            g[i] = d.gainDb(1);
        }
        const float low = g[2 * step - 1];
        auto crossing = [&](std::size_t from, float target, bool falling) {
            for (std::size_t i = from; i < len; ++i)
                if (falling ? g[i] <= target : g[i] >= target) return static_cast<double>(i - from) / sr * 1000.0;
            return 1e9;
        };
        const double tA = crossing(step, 0.632f * low, true);
        const double tR = crossing(2 * step, 0.368f * low, false);
        INFO("attack " << attack << " ms: t63 " << tA << " ms; release " << release << " ms: t63 " << tR << " ms; floor " << low << " dB");
        CHECK(std::abs(low + 11.27f) < 0.3f);
        CHECK(tA >= 0.8 * attack);
        CHECK(tA <= attack + 5.0);
        CHECK(tR >= 0.8 * release);
        CHECK(tR <= 1.1 * release + 10.0);
    }
}

TEST_CASE("MultibandDynamics: output does not depend on the block size", "[dynamics][blocksize]") {
    auto make = [] {
        MultibandDynamics d;
        d.prepare(48000.0, 2048);
        d.setTimes(0.5f, 40.0f);
        d.setCrossovers(150.0f, 3000.0f);
        d.setBandGainDb(2, 3.0f);
        d.setInputGainDb(2.0f);
        return d;
    };
    const auto lIn = kicks(24000, 48000.0, 0.7f);
    const auto rIn = noise(24000, 0.2f, 9u);
    std::vector<float> refL, refR;
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
        auto d = make();
        std::vector<float> l = lIn, r = rIn;
        for (std::size_t i = 0; i < l.size(); i += block) {
            const std::size_t m = std::min(block, l.size() - i);
            d.process(l.data() + i, r.data() + i, m);
        }
        if (refL.empty()) {
            refL = l;
            refR = r;
        } else {
            INFO("block " << block);
            CHECK(maxAbsDiff(l, refL) == 0.0f);
            CHECK(maxAbsDiff(r, refR) == 0.0f);
        }
    }
}

TEST_CASE("MultibandDynamics: linked stereo, L = R matches mono", "[dynamics][stereo]") {
    MultibandDynamics a, b;
    a.prepare(48000.0, 64);
    b.prepare(48000.0, 64);
    const auto x = kicks(24000, 48000.0, 0.7f);
    std::vector<float> mono = x, l = x, r = x;
    a.process(mono.data(), nullptr, mono.size());
    b.process(l.data(), r.data(), l.size());
    CHECK(maxAbsDiff(mono, l) == 0.0f);
    CHECK(maxAbsDiff(l, r) == 0.0f);
}

TEST_CASE("MultibandDynamics: robustness", "[dynamics][robustness]") {
    MultibandDynamics d;
    d.prepare(48000.0, 64);
    const MultibandDynamics fresh = d;
    // Non-finite parameters are ignored.
    d.setDepth(kNaN);
    d.setTimes(kNaN, 10.0f);
    d.setCrossovers(kInf, 1000.0f);
    d.setBand(0, {kNaN, 2.0f, -40.0f, 2.0f});
    d.setBandGainDb(1, kInf);
    d.setInputGainDb(kNaN);
    d.setOutputGainDb(-kInf);
    d.setMaxUpwardDb(kNaN);
    d.setBand(7, {});
    d.setBandGainDb(-1, 3.0f);
    const auto x = kicks(9600, 48000.0, 0.7f);
    auto a = fresh;
    std::vector<float> ya = x, yb = x;
    a.process(ya.data(), nullptr, ya.size());
    d.process(yb.data(), nullptr, yb.size());
    CHECK(maxAbsDiff(ya, yb) == 0.0f);
    // Silence stays exact silence, upward boost included.
    std::vector<float> z(48000, 0.0f);
    auto s = fresh;
    s.setMode(DynamicsMode::UpwardOnly);
    s.process(z.data(), nullptr, z.size());
    CHECK(std::all_of(z.begin(), z.end(), [](float v) { return v == 0.0f; }));
    // Huge input stays finite; poisoned input is cleared by reset().
    auto h = noise(4800, 1.0e4f, 3u);
    auto p = fresh;
    p.process(h.data(), nullptr, h.size());
    CHECK(allFinite(h));
    auto q = poisonedNoise(2048);
    p.process(q.data(), nullptr, q.size());
    p.reset();
    auto c = fresh;
    std::vector<float> yc = x, yp = x;
    c.process(yc.data(), nullptr, yc.size());
    p.process(yp.data(), nullptr, yp.size());
    CHECK(maxAbsDiff(yc, yp) == 0.0f);
}
