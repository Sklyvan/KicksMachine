// AllpassDisperser (feature P3-DSP-008): flat magnitude, group-delay bump at the set frequency,
// 128-stage stability at 192 kHz, SIMD paths, block-size and sample-rate independence.
// BRIEF 6.1, DECISIONS D-052.
#include "dsp/AllpassDisperser.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<AllpassDisperser> make(double sr, int stages, float hz, float pinch, simd::Path p = simd::best()) {
    auto d = std::make_unique<AllpassDisperser>();
    d->prepare(sr, 256);
    d->setStages(stages);
    d->setFrequency(hz);
    d->setPinch(pinch);
    d->setSimdPath(p);
    d->reset(); // settings apply at note-on (D-058)
    return d;
}

} // namespace

TEST_CASE("Disperser: magnitude flat within 0.01 dB", "[disperser]") {
    struct Case { double sr; int stages; float hz, pinch; };
    for (const auto c : {Case{48000.0, 32, 1000.0f, 2.0f}, Case{48000.0, 8, 200.0f, 1.0f}, Case{48000.0, 32, 5000.0f, 8.0f},
                         Case{96000.0, 32, 300.0f, 4.0f}, Case{44100.0, 16, 80.0f, 0.7f}}) {
        auto d = make(c.sr, c.stages, c.hz, c.pinch);
        const auto h = impulseResponse(*d, 1 << 17);
        // The tail is fully decayed, so the DFT is the frequency response.
        REQUIRE(peakAbs(std::vector<float>(h.end() - 1024, h.end())) < 1e-7f);
        const std::size_t nfft = 1 << 17;
        const auto m = magnitude(h, nfft);
        double worst = 0.0;
        for (std::size_t k = 1; k < m.size(); ++k) {
            const double f = static_cast<double>(k) * c.sr / static_cast<double>(nfft);
            if (f < 20.0 || f > 20000.0) continue;
            worst = std::max(worst, std::abs(toDb(m[k])));
        }
        INFO("sr " << c.sr << " stages " << c.stages << " hz " << c.hz << " pinch " << c.pinch << " worst dB " << worst);
        CHECK(worst <= 0.01);
    }
}

TEST_CASE("Disperser: group-delay bump at the configured frequency within 5%", "[disperser]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (float hz : {60.0f, 150.0f, 400.0f, 1000.0f, 3000.0f, 8000.0f}) {
            for (float pinch : {AllpassDisperser::kMinPinch, 1.0f, 2.0f, 8.0f}) {
                auto d = make(sr, 16, hz, pinch);
                const auto h = impulseResponse(*d, 1 << 17);
                const std::size_t nfft = 1 << 17;
                const auto g = groupDelay(h, nfft);
                std::size_t best = 1;
                for (std::size_t k = 1; k < g.size(); ++k)
                    if (g[k] > g[best]) best = k;
                const double peakHz = static_cast<double>(best) * sr / static_cast<double>(nfft);
                INFO("sr " << sr << " hz " << hz << " pinch " << pinch << " peak " << peakHz << " Hz, " << g[best] << " samples");
                CHECK(std::abs(peakHz / hz - 1.0) <= 0.05);
                CHECK(g[best] > 1.5 * g[1]); // a real bump, not a low-pass-like slope
            }
        }
    }
}

TEST_CASE("Disperser: 128-stage reference render stable at 192 kHz", "[disperser]") {
    const double sr = 192000.0;
    for (float hz : {10.0f, 30.0f, 1000.0f, 20000.0f, 86000.0f}) {
        for (float pinch : {AllpassDisperser::kMinPinch, AllpassDisperser::kMaxPinch}) {
            auto d = make(sr, AllpassDisperser::kMaxStages, hz, pinch);
            auto x = noise(static_cast<std::size_t>(sr), 1.0f, 3u);
            x.resize(4 * static_cast<std::size_t>(sr), 0.0f); // 1 s noise then 3 s silence
            const auto y = processChunked(*d, x, 512);
            INFO("hz " << hz << " pinch " << pinch);
            REQUIRE(allFinite(y));
            CHECK(peakAbs(y) < 64.0f);
            // An allpass is lossless: it cannot put out more energy than it was given (at 10 Hz
            // and pinch 30 the dispersion lasts far longer than 4 s, so only part comes out).
            double ein = 0.0, eout = 0.0;
            for (float v : x) ein += static_cast<double>(v) * v;
            for (float v : y) eout += static_cast<double>(v) * v;
            CHECK(eout <= 1.001 * ein);
        }
    }
}

TEST_CASE("Disperser: SIMD paths match scalar within 1e-6", "[disperser][simd]") {
    const auto in = noise(8192, 1.0f, 21u);
    for (int stages : {1, 5, 8, 32, 128}) {
        auto ref = make(48000.0, stages, 700.0f, 3.0f, simd::Path::Scalar);
        const auto yr = processChunked(*ref, in, 128);
        for (auto p : simd::kAllPaths) {
            if (!simd::isAvailable(p)) continue;
            auto d = make(48000.0, stages, 700.0f, 3.0f, p);
            REQUIRE(d->simdPath() == p);
            INFO("path " << simd::name(p) << " stages " << stages);
            CHECK(maxAbsDiff(yr, processChunked(*d, in, 128)) <= 1e-6f);
        }
    }
}

TEST_CASE("Disperser: block-size independence and extreme inputs", "[disperser]") {
    const auto in = noise(20000, 0.8f, 5u);
    auto ref = make(48000.0, 32, 500.0f, 2.0f);
    const auto yr = processChunked(*ref, in, 64);
    for (std::size_t block : {1u, 17u, 64u, 1031u}) {
        auto d = make(48000.0, 32, 500.0f, 2.0f);
        INFO("block " << block);
        CHECK(maxAbsDiff(yr, processChunked(*d, in, block)) == 0.0f);
    }
    for (float v : {1.0e6f, 1.0e-30f, 1.0e-40f, 0.0f}) {
        auto d = make(48000.0, 32, 500.0f, 2.0f);
        std::vector<float> x(48000, v);
        x[0] = -v;
        const auto y = processChunked(*d, x, 256);
        INFO("value " << v);
        CHECK(allFinite(y));
        if (std::fpclassify(v) != FP_SUBNORMAL) CHECK_FALSE(anySubnormal(y)); // a subnormal input may pass the dry path
    }
}

TEST_CASE("Disperser: bounded with no DC drift over 10 s, bypass at 0 stages", "[disperser]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        auto d = make(sr, 32, 400.0f, 4.0f);
        const auto y = processChunked(*d, noise(static_cast<std::size_t>(10 * sr), 0.5f, 8u), 32);
        INFO("sr " << sr);
        CHECK(allFinite(y));
        CHECK(peakAbs(y) < 8.0f);
        CHECK(std::abs(mean(y)) < 1e-3);
    }
    auto d = make(48000.0, 0, 400.0f, 4.0f);
    const auto in = noise(1000, 1.0f, 2u);
    CHECK(maxAbsDiff(in, processChunked(*d, in, 100)) == 0.0f);
}

TEST_CASE("Disperser: settings are note-on only, applied at reset() and never mid-note", "[disperser][robust]") {
    // The pole solve makes a per-sample ramp costly, so a change mid-note would step the
    // coefficients; the API holds it pending until the next reset() (note-on) instead (D-058).
    const auto in = noise(8192, 0.5f, 17u);
    auto ref = make(48000.0, 32, 500.0f, 2.0f);
    const auto yr = processChunked(*ref, in, 64);
    auto d = make(48000.0, 32, 500.0f, 2.0f);
    const double r0 = d->poleRadius(), th0 = d->poleAngle();
    auto y = in;
    d->process(y.data(), 3000);
    d->setFrequency(2000.0f);
    d->setPinch(8.0f);
    d->setStages(64);
    CHECK(d->stages() == 32);
    CHECK(d->poleRadius() == r0);
    CHECK(d->poleAngle() == th0);
    for (std::size_t i = 3000; i < y.size(); i += 64) d->process(y.data() + i, std::min<std::size_t>(64, y.size() - i));
    CHECK(maxAbsDiff(yr, y) == 0.0f); // the rest of the note is untouched

    d->reset(); // note-on: the pending settings apply now
    auto fresh = make(48000.0, 64, 2000.0f, 8.0f);
    CHECK(d->stages() == 64);
    CHECK(d->poleRadius() == fresh->poleRadius());
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*d, in, 64)) == 0.0f);
}

TEST_CASE("Disperser: non-finite parameters are ignored, NaN input does not latch", "[disperser][robust]") {
    const auto in = noise(8192, 0.5f, 18u);
    auto ref = make(48000.0, 32, 500.0f, 2.0f);
    const auto yr = processChunked(*ref, in, 64);
    auto bad = make(48000.0, 32, 500.0f, 2.0f);
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setFrequency(v);
        bad->setPinch(v);
    }
    bad->reset();
    CHECK(bad->poleRadius() == ref->poleRadius());
    CHECK(bad->poleAngle() == ref->poleAngle());
    const auto yb = processChunked(*bad, in, 64);
    CHECK(allFinite(yb));
    CHECK(maxAbsDiff(yr, yb) == 0.0f);

    auto d = make(48000.0, 32, 500.0f, 2.0f);
    (void)processChunked(*d, poisonedNoise(2048), 64);
    d->reset();
    auto fresh = make(48000.0, 32, 500.0f, 2.0f);
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*d, in, 64)) == 0.0f);
}
