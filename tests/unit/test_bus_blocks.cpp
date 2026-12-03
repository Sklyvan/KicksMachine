// Bus blocks (feature P3-DSP-019): mono-below-crossover, stereo widener with low bypass,
// transient shaper. BRIEF 6.1, DECISIONS D-103 to D-105.
//
// Phase 2 measured side/mid of -22 to -28 dB at 60 to 120 Hz in most styles: mono-below-crossover
// must take that to (numerically) exact mono, so the test signal carries a -22 dB side there.
#include "dsp/StereoBus.h"
#include "dsp/TransientShaper.h"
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

constexpr std::size_t kN = 1 << 16;

/// Hann-windowed power spectrum (power per bin) of x[from, from + kN).
std::vector<double> hannPower(const std::vector<float>& x, std::size_t from) {
    std::vector<std::complex<double>> a(kN);
    for (std::size_t i = 0; i < kN; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kN));
        a[i] = w * x[from + i];
    }
    fftInPlace(a);
    std::vector<double> p(kN / 2 + 1);
    for (std::size_t k = 0; k < p.size(); ++k) p[k] = std::norm(a[k]);
    return p;
}

double bandDb(const std::vector<double>& p, double sr, double lo, double hi) {
    double e = 0.0;
    for (std::size_t k = 1; k < p.size(); ++k) {
        const double f = static_cast<double>(k) * sr / static_cast<double>(kN);
        if (f >= lo && f < hi) e += p[k];
    }
    return 10.0 * std::log10(std::max(e, 1e-300));
}

std::vector<float> sideOf(const std::vector<float>& l, const std::vector<float>& r) {
    std::vector<float> s(l.size());
    for (std::size_t i = 0; i < l.size(); ++i) s[i] = 0.5f * (l[i] - r[i]);
    return s;
}

std::vector<float> midOf(const std::vector<float>& l, const std::vector<float>& r) {
    std::vector<float> m(l.size());
    for (std::size_t i = 0; i < l.size(); ++i) m[i] = 0.5f * (l[i] + r[i]);
    return m;
}

/// Amplitude at exactly `bin` cycles per n samples (rectangular window, coherent).
double toneAmp(const std::vector<float>& x, std::size_t from, std::size_t n, std::size_t bin) {
    std::complex<double> acc(0.0);
    for (std::size_t i = 0; i < n; ++i)
        acc += static_cast<double>(x[from + i]) *
               std::polar(1.0, -2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i) / static_cast<double>(n));
    return 2.0 * std::abs(acc) / static_cast<double>(n);
}

std::vector<float> tone(std::size_t n, std::size_t bin, std::size_t frame, float amp, double phase = 0.0) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i) / static_cast<double>(frame) + phase));
    return x;
}

/// A kick train: 50 Hz body with a pitch drop, 2 ms click, exponential decay, every 375 ms.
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

template <class Block>
void runStereo(Block& b, std::vector<float>& l, std::vector<float>& r, std::size_t block = 64) {
    for (std::size_t i = 0; i < l.size(); i += block) {
        const std::size_t m = std::min(block, l.size() - i);
        b.process(l.data() + i, r.data() + i, m);
    }
}

} // namespace

TEST_CASE("MonoBelowCrossover: side below the crossover under -60 dB for a wide input", "[bus][mono]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (float fc : {120.0f, 200.0f}) {
            MonoBelowCrossover m;
            m.setCrossoverHz(fc);
            m.prepare(sr, 64);
            // Uncorrelated channels: side and mid have equal energy everywhere.
            auto l = noise(kN + 8192, 0.5f, 11u), r = noise(kN + 8192, 0.5f, 12u);
            const auto sIn = hannPower(sideOf(l, r), 8192);
            const auto mIn = hannPower(midOf(l, r), 8192);
            runStereo(m, l, r);
            const auto sOut = hannPower(sideOf(l, r), 8192);
            const auto mOut = hannPower(midOf(l, r), 8192);
            const double below = bandDb(sOut, sr, 10.0, fc) - bandDb(sIn, sr, 10.0, fc);
            const double above = bandDb(sOut, sr, 1.5 * fc, 0.45 * sr) - bandDb(sIn, sr, 1.5 * fc, 0.45 * sr);
            const double mid = bandDb(mOut, sr, 10.0, 0.45 * sr) - bandDb(mIn, sr, 10.0, 0.45 * sr);
            INFO("sr " << sr << ", crossover " << fc << ": side below " << below << " dB, above " << above << " dB, mid " << mid << " dB");
            CHECK(below < -60.0);
            CHECK(std::abs(above) < 0.1);
            CHECK(std::abs(mid) < 0.01);
        }
    }
}

TEST_CASE("MonoBelowCrossover: the Phase 2 low side (-22 dB re mid at 60 to 120 Hz) becomes mono", "[bus][mono]") {
    constexpr double sr = 48000.0;
    constexpr std::size_t frame = 1 << 15;
    MonoBelowCrossover m;
    m.prepare(sr, 64); // default crossover 200 Hz
    for (std::size_t bin : {std::size_t{41}, std::size_t{55}, std::size_t{81}}) { // 60, 80.6, 118.7 Hz
        // Mid 0.5, side -22 dB re mid, out of phase with it; plus a wide 1 kHz side that must stay.
        const auto mid = tone(frame * 3, bin, frame, 0.5f);
        const auto side = tone(frame * 3, bin, frame, 0.5f * 0.0794f, 1.0);
        const auto hi = tone(frame * 3, 683, frame, 0.2f);
        std::vector<float> l(frame * 3), r(frame * 3);
        for (std::size_t i = 0; i < l.size(); ++i) {
            l[i] = mid[i] + side[i] + hi[i];
            r[i] = mid[i] - side[i] - hi[i];
        }
        m.reset();
        runStereo(m, l, r);
        const auto s = sideOf(l, r), md = midOf(l, r);
        const double sideDb = toDb(toneAmp(s, 2 * frame, frame, bin) / toneAmp(md, 2 * frame, frame, bin));
        const double hiDb = toDb(toneAmp(s, 2 * frame, frame, 683) / 0.2);
        INFO("bin " << bin << ": low side re mid " << sideDb << " dB, 1 kHz side " << hiDb << " dB");
        CHECK(sideDb < -90.0);
        CHECK(std::abs(hiDb) < 0.1);
        CHECK(std::abs(toneAmp(md, 2 * frame, frame, bin) - 0.5) < 1e-4);
    }
}

TEST_CASE("MonoBelowCrossover: the crossover applies at reset", "[bus][mono]") {
    MonoBelowCrossover m;
    m.prepare(48000.0, 64);
    m.setCrossoverHz(400.0f);
    CHECK(m.crossoverHz() == 200.0f);
    m.reset();
    CHECK(m.crossoverHz() == 400.0f);
    m.setCrossoverHz(kNaN);
    m.reset();
    CHECK(m.crossoverHz() == 400.0f);
}

TEST_CASE("StereoWidener: width 1, spread 0 is a bit-exact passthrough", "[bus][widener]") {
    StereoWidener w;
    w.prepare(48000.0, 64);
    auto l = noise(9600, 0.5f, 1u), r = noise(9600, 0.5f, 2u);
    const auto l0 = l, r0 = r;
    runStereo(w, l, r);
    CHECK(maxAbsDiff(l, l0) == 0.0f);
    CHECK(maxAbsDiff(r, r0) == 0.0f);
}

TEST_CASE("StereoWidener: low bypass leaves L = R below the bypass frequency", "[bus][widener]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        StereoWidener w;
        w.prepare(sr, 64);
        w.setWidth(2.0f);
        w.setSpread(1.0f);
        w.reset();
        // Mono input: every bit of side in the output comes from the widener.
        auto l = noise(kN + 8192, 0.5f, 21u);
        auto r = l;
        const auto mIn = hannPower(midOf(l, r), 8192);
        runStereo(w, l, r);
        const auto sOut = hannPower(sideOf(l, r), 8192);
        const auto mOut = hannPower(midOf(l, r), 8192);
        const double below = bandDb(sOut, sr, 10.0, 200.0) - bandDb(mIn, sr, 10.0, 200.0);
        const double above = bandDb(sOut, sr, 1000.0, 0.45 * sr) - bandDb(mIn, sr, 1000.0, 0.45 * sr);
        const double mid = bandDb(mOut, sr, 10.0, 0.45 * sr) - bandDb(mIn, sr, 10.0, 0.45 * sr);
        INFO("sr " << sr << ": side below 200 Hz " << below << " dB re mid, above 1 kHz " << above << " dB, mid " << mid << " dB");
        CHECK(below < -60.0);
        CHECK(above > -6.0);
        CHECK(std::abs(mid) < 0.01);
    }
}

TEST_CASE("StereoWidener: width scales the side above the bypass, never below", "[bus][widener]") {
    constexpr double sr = 48000.0;
    constexpr std::size_t frame = 1 << 15;
    for (float width : {1.25f, 1.5f, 2.0f}) {
        StereoWidener w;
        w.prepare(sr, 64);
        w.setWidth(width);
        w.reset();
        const auto lowSide = tone(frame * 3, 55, frame, 0.1f);  // 80.6 Hz
        const auto hiSide = tone(frame * 3, 1365, frame, 0.1f); // 2 kHz
        const auto mid = tone(frame * 3, 341, frame, 0.3f);
        std::vector<float> l(frame * 3), r(frame * 3);
        for (std::size_t i = 0; i < l.size(); ++i) {
            l[i] = mid[i] + lowSide[i] + hiSide[i];
            r[i] = mid[i] - lowSide[i] - hiSide[i];
        }
        runStereo(w, l, r);
        const auto s = sideOf(l, r), m = midOf(l, r);
        const double lowGain = toneAmp(s, 2 * frame, frame, 55) / 0.1;
        const double hiGain = toneAmp(s, 2 * frame, frame, 1365) / 0.1;
        INFO("width " << width << ": low side gain " << lowGain << ", high side gain " << hiGain);
        CHECK(std::abs(lowGain - 1.0) < 1e-3);
        CHECK(std::abs(toDb(hiGain / width)) < 0.5);
        CHECK(std::abs(toneAmp(m, 2 * frame, frame, 341) - 0.3) < 1e-4);
    }
}

TEST_CASE("Stereo bus blocks: non-finite parameters are ignored, reset clears poison", "[bus][robustness]") {
    StereoWidener w;
    w.prepare(48000.0, 64);
    w.setWidth(1.5f);
    w.setSpread(0.5f);
    w.reset();
    const StereoWidener fresh = w;
    w.setWidth(kNaN);
    w.setSpread(kInf);
    w.setBypassHz(kNaN);
    auto pl = poisonedNoise(2048), pr = poisonedNoise(2048, 78u);
    runStereo(w, pl, pr);
    w.reset();
    auto a = fresh;
    auto l1 = noise(4800, 0.5f, 3u), r1 = noise(4800, 0.5f, 4u);
    auto l2 = l1, r2 = r1;
    runStereo(a, l1, r1);
    runStereo(w, l2, r2);
    CHECK(maxAbsDiff(l1, l2) == 0.0f);
    CHECK(maxAbsDiff(r1, r2) == 0.0f);
}

TEST_CASE("TransientShaper: neutral settings are an exact passthrough", "[bus][transient]") {
    TransientShaper t;
    t.prepare(48000.0, 64);
    auto l = kicks(24000, 48000.0, 0.8f), r = noise(24000, 0.3f, 5u);
    const auto l0 = l, r0 = r;
    runStereo(t, l, r);
    CHECK(maxAbsDiff(l, l0) == 0.0f);
    CHECK(maxAbsDiff(r, r0) == 0.0f);
}

TEST_CASE("TransientShaper: attack lifts the onset, sustain shapes the tail", "[bus][transient]") {
    constexpr double sr = 48000.0;
    const std::size_t period = 18000;
    auto run = [&](float attack, float sustain) {
        TransientShaper t;
        t.prepare(sr, 64);
        t.setAttack(attack);
        t.setSustain(sustain);
        t.reset();
        auto x = kicks(period * 3, sr, 0.5f);
        for (std::size_t i = 0; i < x.size(); i += 64) t.process(x.data() + i, nullptr, std::min<std::size_t>(64, x.size() - i));
        return x;
    };
    auto peak = [&](const std::vector<float>& x, std::size_t from, std::size_t to) {
        float p = 0.0f;
        for (std::size_t i = from; i < to; ++i) p = std::max(p, std::abs(x[i]));
        return toDb(p);
    };
    auto rms = [&](const std::vector<float>& x, std::size_t from, std::size_t to) {
        double s = 0.0;
        for (std::size_t i = from; i < to; ++i) s += static_cast<double>(x[i]) * x[i];
        return 10.0 * std::log10(s / static_cast<double>(to - from));
    };
    const auto ref = run(0.0f, 0.0f);
    const auto punch = run(1.0f, 0.0f);
    const auto soft = run(-1.0f, 0.0f);
    const auto dry = run(0.0f, -1.0f);
    const auto wet = run(0.0f, 1.0f);
    // Second kick: onset is its first 10 ms, the tail 80 to 300 ms.
    const std::size_t on0 = period, on1 = period + 480, t0 = period + 3840, t1 = period + 14400;
    const double up = peak(punch, on0, on1) - peak(ref, on0, on1);
    const double down = peak(soft, on0, on1) - peak(ref, on0, on1);
    const double tailDry = rms(dry, t0, t1) - rms(ref, t0, t1);
    const double tailWet = rms(wet, t0, t1) - rms(ref, t0, t1);
    INFO("onset peak: attack +1 " << up << " dB, attack -1 " << down << " dB; tail: sustain -1 " << tailDry << " dB, +1 " << tailWet << " dB");
    CHECK(up > 3.0);
    CHECK(down < -3.0);
    CHECK(tailDry < -3.0);
    CHECK(tailWet > 3.0);
}

TEST_CASE("TransientShaper: a steady tone keeps its level", "[bus][transient]") {
    constexpr std::size_t frame = 1 << 14;
    for (std::size_t bin : {std::size_t{21}, std::size_t{341}, std::size_t{3413}}) { // 61.5 Hz, 1 kHz, 10 kHz
        TransientShaper t;
        t.prepare(48000.0, 64);
        t.setAttack(1.0f);
        t.setSustain(1.0f);
        t.reset();
        auto x = tone(frame * 4, bin, frame, 0.5f);
        for (std::size_t i = 0; i < x.size(); i += 64) t.process(x.data() + i, nullptr, 64);
        const double g = toDb(toneAmp(x, 3 * frame, frame, bin) / 0.5);
        INFO("bin " << bin << ": " << g << " dB");
        CHECK(std::abs(g) < 0.1);
    }
}

TEST_CASE("TransientShaper: output does not depend on the block size", "[bus][transient][blocksize]") {
    std::vector<float> ref;
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
        TransientShaper t;
        t.prepare(48000.0, 2048);
        t.setAttack(0.7f);
        t.setSustain(-0.4f);
        auto x = kicks(24000, 48000.0, 0.6f);
        for (std::size_t i = 0; i < x.size(); i += block) t.process(x.data() + i, nullptr, std::min(block, x.size() - i));
        if (ref.empty())
            ref = x;
        else {
            INFO("block " << block);
            CHECK(maxAbsDiff(x, ref) == 0.0f);
        }
    }
}

TEST_CASE("Stereo bus blocks: output does not depend on the block size", "[bus][blocksize]") {
    std::vector<float> refL, refR;
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
        MonoBelowCrossover m;
        m.prepare(48000.0, 2048);
        StereoWidener w;
        w.prepare(48000.0, 2048);
        w.setWidth(1.6f);
        w.setSpread(0.4f);
        auto l = noise(24000, 0.5f, 31u), r = noise(24000, 0.5f, 32u);
        runStereo(m, l, r, block);
        runStereo(w, l, r, block);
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
