// CombFilter (feature P3-DSP-006): key-tracked notch spacing, Thiran and Lagrange delay accuracy,
// feedback stability, polarity, robustness. BRIEF 6.1, DECISIONS D-053.
#include "dsp/CombFilter.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<CombFilter> make(double sr, double f0, float k, float fb, float mix, bool negative = false) {
    auto c = std::make_unique<CombFilter>();
    c->prepare(sr, 256);
    c->setNoteHz(static_cast<float>(f0));
    c->setDelayRatio(k);
    c->setFeedback(fb);
    c->setNegativePolarity(negative);
    c->setMix(mix);
    c->reset();
    return c;
}

/// Delay error in samples at frequency f: arg(H e^{j w D}) / w for a pure delay H ~ e^{-j w D}.
double phaseDelayError(const std::vector<float>& h, double d, double f, double sr) {
    const double w = 2.0 * std::numbers::pi * f / sr;
    const auto e = dtft(h, f, sr) * std::polar(1.0, w * d);
    return -std::arg(e) / w;
}

/// DC group delay (centroid) of an impulse response.
double centroid(const std::vector<float>& h) {
    double s = 0.0, sn = 0.0;
    for (std::size_t n = 0; n < h.size(); ++n) {
        s += h[n];
        sn += static_cast<double>(n) * h[n];
    }
    return sn / s;
}

/// With mix 1 and no feedback the output is (x + delayed x) / 2. The delay is at least 2 samples
/// (and its interpolators start at least 1 sample in), so the delayed path is 2 h[n] for n >= 1.
std::vector<float> delayedPath(std::vector<float> h) {
    h[0] = 0.0f;
    for (auto& v : h) v *= 2.0f;
    return h;
}

std::vector<float> modulatedImpulse(CombFilter& c, double d, std::size_t len) {
    std::vector<float> h(len, 0.0f), dl(len, static_cast<float>(d));
    h[0] = 1.0f;
    for (std::size_t i = 0; i < len; i += 64) c.processModulated(h.data() + i, dl.data() + i, std::min<std::size_t>(64, len - i));
    return delayedPath(h);
}

} // namespace

TEST_CASE("Comb: notch spacing equals f0 for k = 1 within 1% across F1 to C3", "[comb]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (int note : {29, 31, 33, 36, 38, 40, 43, 45, 48}) { // F1 to C3
            for (float fb : {0.0f, 0.5f}) {
                const double f0 = midiHz(note);
                auto c = make(sr, f0, 1.0f, fb, 1.0f);
                const auto h = impulseResponse(*c, fb > 0.0f ? static_cast<std::size_t>(24 * sr / f0) : static_cast<std::size_t>(2 * sr / f0));
                // Positive polarity: notches halfway between the harmonics of f0 / k.
                constexpr int kNotches = 10;
                const double first = refineNotchHz(h, sr, 0.25 * f0, 0.75 * f0);
                const double last = refineNotchHz(h, sr, (kNotches - 0.75) * f0, (kNotches - 0.25) * f0);
                const double spacing = (last - first) / (kNotches - 1);
                INFO("sr " << sr << " note " << note << " fb " << fb << " f0 " << f0 << " spacing " << spacing);
                CHECK(std::abs(spacing / f0 - 1.0) <= 0.01);
                CHECK(toDb(dtftMag(h, first, sr)) < -40.0); // a real notch
            }
        }
    }
}

TEST_CASE("Comb: delay ratio k scales the spacing to f0 / k", "[comb]") {
    const double sr = 48000.0, f0 = midiHz(36);
    for (float k : {0.5f, 2.0f, 3.0f}) {
        auto c = make(sr, f0, k, 0.0f, 1.0f);
        const auto h = impulseResponse(*c, static_cast<std::size_t>(2 * k * sr / f0) + 64);
        const double sp = f0 / k;
        const double first = refineNotchHz(h, sr, 0.25 * sp, 0.75 * sp);
        const double last = refineNotchHz(h, sr, 7.25 * sp, 7.75 * sp);
        INFO("k " << k);
        CHECK(std::abs((last - first) / 7.0 / sp - 1.0) <= 0.01);
    }
}

TEST_CASE("Comb: Thiran static delay accuracy within 0.01 sample", "[comb]") {
    const double sr = 48000.0;
    for (double d : {2.0, 2.25, 2.5, 3.75, 10.5, 100.37, 555.555, 1099.61, 4000.9}) {
        CombFilter c;
        c.prepare(sr, 256);
        c.setMix(1.0f);
        c.setFeedback(0.0f);
        c.setDelaySamples(d);
        c.reset();
        REQUIRE(c.delaySamples() == d);
        const auto h = delayedPath(impulseResponse(c, static_cast<std::size_t>(d) + 256));
        INFO("delay " << d << " centroid " << centroid(h));
        CHECK(std::abs(centroid(h) - d) <= 0.01);
        for (double f : {50.0, 200.0, 1000.0}) {
            INFO("f " << f << " error " << phaseDelayError(h, d, f, sr));
            CHECK(std::abs(phaseDelayError(h, d, f, sr)) <= 0.01);
        }
    }
}

TEST_CASE("Comb: Lagrange modulated delay accuracy and smoothness", "[comb]") {
    const double sr = 48000.0;
    for (double d : {2.0, 2.3, 7.5, 100.37, 1099.61}) {
        CombFilter c;
        c.prepare(sr, 256);
        c.setMix(1.0f);
        c.reset();
        const auto h = modulatedImpulse(c, d, static_cast<std::size_t>(d) + 64);
        INFO("delay " << d);
        CHECK(std::abs(centroid(h) - d) <= 0.01);
        CHECK(std::abs(phaseDelayError(h, d, 200.0, sr)) <= 0.01);
    }
    // Slow sweep of the delay on a 100 Hz sine: no jumps beyond the sine's own slope.
    CombFilter c;
    c.prepare(sr, 256);
    c.setMix(1.0f);
    c.setFeedback(0.6f);
    c.reset();
    const std::size_t n = 48000;
    std::vector<float> x(n), dl(n);
    for (std::size_t i = 0; i < n; ++i) {
        x[i] = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(i) / sr));
        dl[i] = static_cast<float>(150.0 + 100.0 * std::sin(2.0 * std::numbers::pi * 0.5 * static_cast<double>(i) / sr));
    }
    for (std::size_t i = 0; i < n; i += 128) c.processModulated(x.data() + i, dl.data() + i, 128);
    REQUIRE(allFinite(x));
    float jump = 0.0f;
    for (std::size_t i = 1; i < n; ++i) jump = std::max(jump, std::abs(x[i] - x[i - 1]));
    CHECK(jump < 0.1f);
}

TEST_CASE("Comb: feedback stable for gain up to 0.95, both polarities and interpolators", "[comb]") {
    const double sr = 48000.0;
    for (bool negative : {false, true}) {
        for (bool modulated : {false, true}) {
            for (int note : {29, 48, 72}) {
                auto c = make(sr, midiHz(note), 1.0f, CombFilter::kMaxFeedback, 1.0f, negative);
                c->setFeedback(1.5f); // clamps to the maximum
                auto x = noise(4800, 1.0f, 13u);
                x.resize(10 * 48000, 0.0f);
                std::vector<float> dl(x.size(), static_cast<float>(c->delaySamples()));
                for (std::size_t i = 0; i < x.size(); i += 256) {
                    if (modulated) c->processModulated(x.data() + i, dl.data() + i, 256);
                    else c->process(x.data() + i, 256);
                }
                INFO("negative " << negative << " modulated " << modulated << " note " << note);
                REQUIRE(allFinite(x));
                CHECK(peakAbs(x) < 100.0f);
                CHECK(peakAbs(std::vector<float>(x.end() - 4800, x.end())) < 1e-4f); // decays
                CHECK_FALSE(anySubnormal(x));
            }
        }
    }
}

TEST_CASE("Comb: negative polarity puts the notches on the harmonics", "[comb]") {
    const double sr = 48000.0, f0 = midiHz(36);
    auto c = make(sr, f0, 1.0f, 0.0f, 1.0f, true);
    const auto h = impulseResponse(*c, static_cast<std::size_t>(2 * sr / f0));
    CHECK(toDb(dtftMag(h, 0.0, sr)) < -60.0);
    const double n2 = refineNotchHz(h, sr, 1.5 * f0, 2.5 * f0);
    CHECK(std::abs(n2 / (2.0 * f0) - 1.0) <= 0.01);
}

TEST_CASE("Comb: block-size independence, sample rates, extreme inputs, no DC drift", "[comb]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto in = noise(30000, 0.5f, 4u);
        auto ref = make(sr, 61.7, 1.0f, 0.8f, 0.6f);
        const auto yr = processChunked(*ref, in, 64);
        REQUIRE(allFinite(yr));
        for (std::size_t block : {1u, 17u, 64u, 1031u}) {
            auto c = make(sr, 61.7, 1.0f, 0.8f, 0.6f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(yr, processChunked(*c, in, block)) == 0.0f);
        }
    }
    for (float v : {1.0e6f, 1.0e-30f, 1.0e-40f, 0.0f}) {
        auto c = make(48000.0, 55.0, 1.0f, 0.95f, 0.5f);
        std::vector<float> x(48000, v);
        x[0] = -v;
        const auto y = processChunked(*c, x, 256);
        INFO("value " << v);
        CHECK(allFinite(y));
        if (std::fpclassify(v) != FP_SUBNORMAL) CHECK_FALSE(anySubnormal(y)); // a subnormal input may pass the dry path
    }
    auto c = make(48000.0, 55.0, 1.0f, 0.9f, 0.5f);
    const auto y = processChunked(*c, noise(480000, 0.5f, 12u), 32);
    CHECK(peakAbs(y) < 20.0f);
    CHECK(std::abs(mean(y)) < 1e-2);
}

TEST_CASE("Comb: a feedback change mid-note is ramped over 32 samples", "[comb][robust]") {
    // Mix 1, positive polarity: y = (w + d) / 2 with w = x + g d. Against a run with g = 0, the
    // difference is g d / 2 for as long as d still comes from before the change (D = 873 samples),
    // so the effective gain per sample is 2 (yB - yA) / d with d = 2 yA - x.
    const auto in = noise(4096, 0.5f, 14u);
    constexpr std::size_t kAt = 2000;
    auto run = [&](float gAfter) {
        auto c = make(48000.0, 55.0, 1.0f, 0.0f, 1.0f);
        auto y = in;
        c->process(y.data(), kAt);
        c->setFeedback(gAfter);
        c->process(y.data() + kAt, y.size() - kAt);
        return y;
    };
    const auto ya = run(0.0f), yb = run(0.9f);
    auto gainAt = [&](std::size_t i) {
        const double d = 2.0 * ya[i] - in[i];
        return 2.0 * (static_cast<double>(yb[i]) - ya[i]) / d;
    };
    for (std::size_t i = 0; i < 32; ++i) {
        const double d = 2.0 * ya[kAt + i] - in[kAt + i];
        if (std::abs(d) < 0.05) continue; // too small to read the gain from
        INFO("sample " << i << " gain " << gainAt(kAt + i));
        CHECK(std::abs(gainAt(kAt + i) - 0.9 * static_cast<double>(i + 1) / 32.0) < 1e-3);
    }
    for (std::size_t i = kAt + 32; i < kAt + 800; ++i) {
        const double d = 2.0 * ya[i] - in[i];
        if (std::abs(d) < 0.05) continue;
        CHECK(std::abs(gainAt(i) - 0.9) < 1e-3);
    }
}

TEST_CASE("Comb: non-finite parameters and delays are ignored, NaN input does not latch", "[comb][robust]") {
    const auto in = noise(20000, 0.5f, 15u);
    auto ref = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    const auto yr = processChunked(*ref, in, 64);
    auto bad = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setNoteHz(v);
        bad->setDelayRatio(v);
        bad->setFeedback(v);
        bad->setMix(v);
    }
    CHECK(bad->delaySamples() == ref->delaySamples());
    CHECK(maxAbsDiff(yr, processChunked(*bad, in, 64)) == 0.0f);

    // setDelaySamples with a non-finite value is ignored too (and casting NaN to an index is UB).
    auto direct = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    direct->setDelaySamples(500.25);
    for (double v : {std::nan(""), HUGE_VAL, -HUGE_VAL}) direct->setDelaySamples(v);
    CHECK(direct->delaySamples() == 500.25);

    // Modulated delay: a non-finite per-sample delay falls back to the static delay.
    auto m1 = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    auto m2 = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    std::vector<float> dl(in.size()), dlClean(in.size());
    for (std::size_t i = 0; i < dl.size(); ++i) {
        dl[i] = dlClean[i] = static_cast<float>(300.0 + 100.0 * std::sin(1e-3 * static_cast<double>(i)));
        if (i % 97 == 5) dl[i] = kNaN;
        if (i % 97 == 50) dl[i] = kInf;
        if (i % 97 == 70) dl[i] = -kInf;
        if (!std::isfinite(dl[i])) dlClean[i] = static_cast<float>(m1->delaySamples());
    }
    auto y1 = in, y2 = in;
    for (std::size_t i = 0; i < in.size(); i += 64) {
        const std::size_t n = std::min<std::size_t>(64, in.size() - i);
        m1->processModulated(y1.data() + i, dl.data() + i, n);
        m2->processModulated(y2.data() + i, dlClean.data() + i, n);
    }
    CHECK(allFinite(y1));
    CHECK(maxAbsDiff(y1, y2) == 0.0f);

    // NaN and infinite input samples: reset() (note-on) brings the comb back.
    auto c = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    (void)processChunked(*c, poisonedNoise(2048), 64);
    c->reset();
    auto fresh = make(48000.0, 61.7, 1.0f, 0.8f, 0.6f);
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*c, in, 64)) == 0.0f);
}
