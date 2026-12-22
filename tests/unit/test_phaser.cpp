// Phaser (feature P3-DSP-009): notch positions for a 6-stage chain, stability at maximum
// resonance, robustness. BRIEF 6.1, DECISIONS D-054.
#include "dsp/Phaser.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "ResponseUtils.h"
#include "SubsonicMeter.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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

TEST_CASE("Phaser: notches within 3% from a 20 Hz break, resonance up to the maximum", "[phaser][notch]") {
    // The evaluator found low notches off by more than 3% at resonance 0.5 to 0.98 (break 80 Hz:
    // notch 0 at -3.9% for r 0.9 and -5.3% for r 0.98; break 20 Hz up to -18%): the 1 Hz
    // high-pass in the feedback loop (D-058) shifts the minimum of the classic mix. Covered here:
    // the registry's whole break range (20 Hz to 5 kHz) at every resonance up to kMaxResonance,
    // 44.1 to 192 kHz, against the independent prediction. The depth check shows the notches
    // are real nulls, not shallow dips. The impulse runs until two 4096-sample blocks peak below
    // 1e-6: the loop rings for about chain delay / (1 - r), 4.8 s at a 20 Hz break and r 0.98,
    // and a shorter, truncated response moves the measured minimum by up to 12%.
    int checked = 0;
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (float fb : {20.0f, 30.0f, 50.0f, 80.0f, 150.0f, 600.0f, 2000.0f, 5000.0f}) {
            for (float res : {0.0f, 0.5f, 0.9f, 0.95f, Phaser::kMaxResonance}) {
                auto p = make(sr, 6, fb, res);
                std::vector<float> h, blk(4096);
                for (int quiet = 0; quiet < 2 && h.size() < (std::size_t(1) << 25);) {
                    std::fill(blk.begin(), blk.end(), 0.0f);
                    if (h.empty()) blk[0] = 1.0f;
                    p->process(blk.data(), blk.size());
                    quiet = peakAbs(blk) < 1e-6f ? quiet + 1 : 0;
                    h.insert(h.end(), blk.begin(), blk.end());
                }
                INFO("sr " << sr << " fb " << fb << " res " << res << " impulse length " << h.size());
                REQUIRE(peakAbs(std::vector<float>(h.end() - 8192, h.end())) < 1e-6f);
                for (int m = 0; m < 3; ++m) {
                    const double f = predictedNotch(sr, fb, 6, m);
                    if (f >= 0.45 * sr) continue;
                    const double got = goldenMin([&](double hz) { return dtftMag(h, hz, sr); }, 0.8 * f, 1.25 * f, 20);
                    INFO("sr " << sr << " fb " << fb << " res " << res << " notch " << m << " predicted " << f << " got " << got
                               << " depth " << toDb(dtftMag(h, got, sr)) << " dB");
                    CHECK(std::abs(got / f - 1.0) <= 0.03);
                    CHECK(toDb(dtftMag(h, got, sr)) < -40.0);
                    ++checked;
                }
            }
        }
    }
    CHECK(checked >= 400);
}

TEST_CASE("Phaser: registry ranges, 2 to 16 stages; resonance 0.99 clamps to 0.98", "[phaser]") {
    // Registry (PR #5, frozen schema v1): phaser.stages 2 to 16, phaser.resonance 0 to 0.99. The
    // block takes every stage count; resonance clamps at kMaxResonance 0.98 (D-177: at 0.99 the
    // tail of the P3-DSP-027 silence check is still at -93 dBFS after 10 s).
    CHECK(Phaser::kMaxStages >= 16);
    CHECK(Phaser::kMaxResonance == 0.98f);
    for (int stages : {2, 16}) {
        auto p = make(48000.0, stages, 1000.0f, 0.99f);
        CHECK(p->stages() == stages);
        CHECK(p->resonance() == Phaser::kMaxResonance);
        const int notches = stages / 2; // chain phase reaches -(2m + 1) pi below Nyquist
        CHECK(p->notchHz(notches - 1) > 0.0);
        CHECK(p->notchHz(notches) < 0.0);
        const auto h = impulseResponse(*p, 96000, 4096);
        for (int m = 0; m < notches; ++m) {
            const double f = predictedNotch(48000.0, 1000.0, stages, m);
            if (f >= 0.45 * 48000.0) continue;
            const double got = goldenMin([&](double hz) { return dtftMag(h, hz, 48000.0); }, 0.9 * f, 1.1 * f, 24);
            INFO("stages " << stages << " notch " << m << " predicted " << f << " got " << got);
            CHECK(std::abs(got / f - 1.0) <= 0.03);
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

namespace {

/// Largest sample-to-sample step of y in [from, to).
float maxStep(const std::vector<float>& y, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to; ++i) m = std::max(m, std::abs(y[i] - y[i - 1]));
    return m;
}

} // namespace

TEST_CASE("Phaser: frequency and resonance changes mid-note are ramped, no zipper step", "[phaser][robust]") {
    // A 50 Hz sine at mix 1; the setting changes at a call boundary. A step change jumped the
    // output by 3.7x (frequency) or 80x (resonance) the steady sample-to-sample step; the
    // 32-sample ramp keeps it within 2x.
    const double sr = 48000.0;
    std::vector<float> x(6000);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 50.0 * static_cast<double>(i) / sr));
    constexpr std::size_t kAt = 3000;
    auto check = [&](const char* what, float hz, float res, auto change) {
        auto p = make(sr, 6, hz, res, 1.0f);
        auto y = x;
        p->process(y.data(), kAt);
        change(*p);
        p->process(y.data() + kAt, y.size() - kAt);
        const float steady = std::max(maxStep(y, 1000, kAt), maxStep(y, kAt + 2000, y.size()));
        const float atChange = maxStep(y, kAt, kAt + 64);
        INFO(what << ": step at the change " << atChange << ", steady " << steady);
        REQUIRE(allFinite(y));
        CHECK(atChange <= 2.0f * steady);
    };
    check("frequency 400 to 800 Hz", 400.0f, 0.5f, [](Phaser& p) { p.setFrequency(800.0f); });
    check("resonance 0 to 0.95", 600.0f, 0.0f, [](Phaser& p) { p.setResonance(0.95f); });
}

TEST_CASE("Phaser: DC step settles near unity with resonance at the maximum", "[phaser][robust]") {
    // Positive feedback through an allpass chain peaks at DC: 1 / (1 - r), +34 dB at r = 0.98.
    // The high-pass in the feedback path removes that peak, so DC (a shaper offset) comes out at
    // unity gain instead of 50. The loop still needs its own decay time (chain delay / (1 - r),
    // up to about 0.6 s for 12 stages at 300 Hz) to settle, so the level is read from the last
    // second of a 3 s step; the onset transient stays below half the unfiltered DC gain.
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (int stages : {1, 6, Phaser::kMaxStages}) {
            for (float hz : {300.0f, 2000.0f}) {
                auto p = make(sr, stages, hz, Phaser::kMaxResonance, 1.0f);
                const auto sec = static_cast<std::size_t>(sr);
                const auto y = processChunked(*p, std::vector<float>(3 * sec, 1.0f), 256);
                const double settled = mean(std::vector<float>(y.end() - static_cast<std::ptrdiff_t>(sec), y.end()));
                INFO("sr " << sr << " stages " << stages << " hz " << hz << " settled " << settled << " peak " << peakAbs(y));
                REQUIRE(allFinite(y));
                CHECK(std::abs(settled - 1.0) < 0.01);
                CHECK(peakAbs(y) < 0.5f / (1.0f - Phaser::kMaxResonance));
            }
        }
    }
}

TEST_CASE("Phaser: non-finite parameters are ignored, NaN input does not latch", "[phaser][robust]") {
    const auto in = noise(20000, 0.5f, 16u);
    auto ref = make(48000.0, 6, 700.0f, 0.8f);
    const auto yr = processChunked(*ref, in, 64);
    auto bad = make(48000.0, 6, 700.0f, 0.8f);
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setFrequency(v);
        bad->setResonance(v);
        bad->setMix(v);
    }
    CHECK(bad->notchHz(0) == ref->notchHz(0));
    CHECK(maxAbsDiff(yr, processChunked(*bad, in, 64)) == 0.0f);

    auto p = make(48000.0, 6, 700.0f, 0.8f);
    (void)processChunked(*p, poisonedNoise(2048), 64);
    p->reset();
    auto fresh = make(48000.0, 6, 700.0f, 0.8f);
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*p, in, 64)) == 0.0f);
}

TEST_CASE("Phaser: no ringing below 15 Hz on the bus of effects_all_on", "[phaser][p4-eng-001][fast]") {
    // P4-ENG-001 row 5, the block alone: the bus signal the phaser of that fixture gets (every later
    // bus block and the bus clipper off), through a Phaser with the fixture's settings. The loop
    // high-pass at 1 Hz (D-058) lets the loop ring near 5 Hz at resonance 0.95 and 12 stages. What the
    // input itself holds below 15 Hz is taken out first, so the output reading is the phaser's own.
    namespace eng = km::engine;
    const CorpusEntry* e = findEntry("effects_all_on");
    REQUIRE(e != nullptr);
    const auto fx = [](eng::pid::Fx f, std::uint32_t slot) { return eng::pid::fx(f, slot); };
    const eng::ParamValues p = e->effective.quantised();
    eng::ParamValues bus = e->effective;
    for (const auto f : {eng::pid::Fx::Phaser, eng::pid::Fx::Resonator, eng::pid::Fx::ReverbB, eng::pid::Fx::BusClip})
        bus.set(fx(f, eng::pid::kFxEnabled), 0.0f);
    for (int note : {29, 36}) {
        auto x = renderLive(bus, RenderQuality::Live, note, 127, 150.0, 48000.0, 512);
        const auto low = subsonicPart(x, 48000.0, 25.0);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(static_cast<double>(x[i]) - low[i]);
        auto ph = make(48000.0, p.getInt(fx(eng::pid::Fx::Phaser, 4)), p.get(fx(eng::pid::Fx::Phaser, 2)),
                       p.get(fx(eng::pid::Fx::Phaser, 3)), p.get(fx(eng::pid::Fx::Phaser, 6)));
        const auto y = processChunked(*ph, x, 64);
        const double in = subsonicRms(x, 48000.0), out = subsonicRms(y, 48000.0);
        INFO("note " << note << ": below 15 Hz in " << in << " out " << out);
        CHECK(in <= 0.02); // control: the input is clean
        CHECK(out <= 0.02);
    }
}
