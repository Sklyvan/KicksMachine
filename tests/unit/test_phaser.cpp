// Phaser (feature P3-DSP-009): notch positions for a 6-stage chain, stability at maximum
// resonance, robustness. BRIEF 6.1, DECISIONS D-054.
#include "dsp/Phaser.h"
#include "PresetCorpus.h"
#include "ResponseUtils.h"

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

TEST_CASE("Phaser: spread stages put the notches where the sum of the stage phases says", "[phaser][p4-eng-003][fast]") {
    for (const double sr : {44100.0, 96000.0})
        for (const int stages : {2, 6, 7})
            for (const float octaves : {0.5f, 2.0f, 6.0f})
                for (const float res : {0.0f, 0.9f}) {
                    auto p = make(sr, stages, 600.0f, res);
                    p->setSpread(octaves);
                    p->reset();
                    const auto h = impulseResponse(*p, static_cast<std::size_t>(1.5 * sr));
                    // Own prediction: a fine scan for the crossings of the summed phase.
                    std::vector<double> notches;
                    double before = 0.0;
                    for (double hz = 1.0; hz < 0.4999 * sr; hz *= 1.0002) {
                        double phase = 0.0;
                        for (int k = 0; k < stages; ++k) {
                            const double fk = 600.0 * std::pow(2.0, static_cast<double>(octaves) * (static_cast<double>(k) / (stages - 1) - 0.5));
                            phase += 2.0 * std::atan(std::tan(std::numbers::pi * hz / sr) / std::tan(std::numbers::pi * fk / sr));
                        }
                        const double next = (2.0 * static_cast<double>(notches.size()) + 1.0) * std::numbers::pi;
                        if (before < next && phase >= next) notches.push_back(hz);
                        before = phase;
                    }
                    INFO("sr " << sr << " stages " << stages << " spread " << octaves << " res " << res);
                    REQUIRE(notches.size() == static_cast<std::size_t>(stages / 2));
                    CHECK(p->notchHz(stages / 2) < 0.0);
                    for (std::size_t m = 0; m < notches.size(); ++m) {
                        const double got = refineNotchHz(h, sr, 0.9 * notches[m], 1.1 * notches[m]);
                        INFO("notch " << m << " predicted " << notches[m] << " got " << got);
                        CHECK(std::abs(p->notchHz(static_cast<int>(m)) / notches[m] - 1.0) < 5e-4);
                        CHECK(std::abs(got / notches[m] - 1.0) <= 0.03);
                        if (res == 0.0f) CHECK(toDb(dtftMag(h, got, sr)) < -40.0);
                    }
                }
}

TEST_CASE("Phaser: spread 0 is the phaser without it, and a spread moved mid-note ramps in any block size",
          "[phaser][p4-eng-003][fast]") {
    std::vector<float> in(9600);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<float>(std::sin(0.03 * static_cast<double>(i)));
    auto plain = make(48000.0, 12, 1000.0f, 0.95f, 0.8f), back = make(48000.0, 12, 1000.0f, 0.95f, 0.8f);
    back->setSpread(2.0f);
    back->reset();
    auto wide = make(48000.0, 12, 1000.0f, 0.95f, 0.8f);
    wide->setSpread(2.0f);
    wide->reset();
    back->setSpread(std::nanf("")); // ignored: still 2 octaves, also for the next setter
    back->setFrequency(1500.0f);
    wide->setFrequency(1500.0f);
    CHECK(maxAbsDiff(processChunked(*wide, in, 64), processChunked(*back, in, 64)) == 0.0f);
    back->setFrequency(1000.0f);
    back->setSpread(0.0f);
    back->reset();
    CHECK(maxAbsDiff(processChunked(*plain, in, 64), processChunked(*back, in, 64)) == 0.0f);

    // Another number of stages spreads them anew, whatever the order of the setters.
    auto after = make(48000.0, 4, 700.0f, 0.5f), before = make(48000.0, 9, 700.0f, 0.5f);
    after->setSpread(1.5f);
    after->setStages(9);
    after->reset();
    before->setSpread(1.5f);
    before->reset();
    CHECK(maxAbsDiff(processChunked(*after, in, 64), processChunked(*before, in, 64)) == 0.0f);

    back->setSpread(-1.0f); // no such thing: identical stages
    back->reset();
    plain->reset();
    CHECK(maxAbsDiff(processChunked(*plain, in, 64), processChunked(*back, in, 64)) == 0.0f);

    // 15 kHz: the last stage sits at the frequency limit before and after, the others still move.
    for (const float hz : {500.0f, 15000.0f}) {
        std::vector<std::vector<float>> runs;
        for (const std::size_t block : {std::size_t{1}, std::size_t{32}, std::size_t{4096}}) {
            auto p = make(48000.0, 8, hz, 0.5f);
            p->setSpread(2.0f);
            p->reset();
            processChunked(*p, in, block);
            p->setSpread(4.0f);
            runs.push_back(processChunked(*p, in, block));
        }
        auto still = make(48000.0, 8, hz, 0.5f);
        still->setSpread(4.0f);
        still->reset();
        processChunked(*still, in, 32);
        const auto want = processChunked(*still, in, 32);
        INFO("break " << hz << " Hz");
        CHECK(maxAbsDiff(runs[0], runs[1]) == 0.0f);
        CHECK(maxAbsDiff(runs[0], runs[2]) == 0.0f);
        float late = 0.0f; // after the ramp and the old state's tail it is the phaser set to 4 octaves from the start
        for (std::size_t i = 6000; i < want.size(); ++i) late = std::max(late, std::abs(want[i] - runs[0][i]));
        CHECK(late < 1e-4f);
    }
}

TEST_CASE("Phaser: the response below 15 Hz stays within the loop bound", "[phaser][p4-eng-001][fast]") {
    // P4-ENG-001 row 5, the block alone at the settings of effects_all_on: magnitude below 15 Hz at
    // most 0.5 / (1 - r), half of the peak 1 / (1 - r) a loop without the DC fix would have (D-058).
    // On main the 1 Hz loop high-pass moves that peak to a few Hz instead of removing it: 18.2
    // against a bound of 10 (+25.2 dB against +20 dB).
    namespace eng = km::engine;
    const CorpusEntry* e = findEntry("effects_all_on");
    REQUIRE(e != nullptr);
    const eng::ParamValues p = e->effective.quantised();
    const auto slot = [&](std::uint32_t s) { return eng::pid::fx(eng::pid::Fx::Phaser, s); };
    const float r = p.get(slot(3));
    REQUIRE(r > 0.9f); // the fixture still asks for a high resonance
    REQUIRE(r <= Phaser::kMaxResonance);
    const double bound = 0.5 / (1.0 - static_cast<double>(r));
    constexpr double kSr = 48000.0;
    auto ph = make(kSr, p.getInt(slot(4)), p.get(slot(2)), r, p.get(slot(6)));
    std::vector<float> h(std::size_t(1) << 19, 0.0f); // 10.9 s
    h[0] = 1.0f;
    ph->process(h.data(), h.size());
    REQUIRE(peakAbs(std::vector<float>(h.end() - 8192, h.end())) < 1e-6f); // the response is complete
    double worst = 0.0, worstHz = 0.0;
    for (int i = 0; i <= 300; ++i) {
        const double hz = 0.05 * i;
        const double m = dtftMag(h, hz, kSr);
        if (m > worst) {
            worst = m;
            worstHz = hz;
        }
    }
    INFO("largest response below 15 Hz " << worst << " (" << toDb(worst) << " dB) at " << worstHz << " Hz, bound " << bound << " ("
                                         << toDb(bound) << " dB)");
    CHECK(worst <= bound);
}
