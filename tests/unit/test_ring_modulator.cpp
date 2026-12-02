// RingModulator (feature P3-DSP-007): sidebands only, wet 0 bit-identical, carrier ratio to the
// note, ramped mix, determinism. BRIEF 6.1, DECISIONS D-056.
#include "dsp/RingModulator.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kN = 16384;

std::vector<float> sineOnBin(std::size_t bin, std::size_t n, double amp = 1.0) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * static_cast<double>(bin * i) / static_cast<double>(n)));
    return x;
}

double binDb(const std::vector<double>& p, std::size_t k) { return 10.0 * std::log10(std::max(p[k], 1e-30)); }

} // namespace

TEST_CASE("Ring mod: sine at f0 with ratio 2 gives sidebands at f0 and 3 f0 only", "[ringmod]") {
    for (std::size_t bin : {15u, 31u, 47u}) { // f0 = 43.9, 90.8, 137.7 Hz (coherent with the frame)
        const double f0 = static_cast<double>(bin) * kSr / static_cast<double>(kN);
        RingModulator r;
        r.prepare(kSr, 512);
        r.setNoteHz(static_cast<float>(f0));
        r.setRatio(2.0f);
        r.setMix(1.0f);
        r.reset();
        auto x = sineOnBin(bin, kN);
        for (std::size_t i = 0; i < kN; i += 512) r.process(x.data() + i, 512);
        const auto p = coherentPowerDbfsLinear(x.data(), kN);
        // sin(a) sin(2a) = (cos a - cos 3a) / 2: two components at -6.02 dBFS each.
        INFO("bin " << bin << " f0 " << binDb(p, bin) << " dB, 3 f0 " << binDb(p, 3 * bin) << " dB");
        CHECK(std::abs(binDb(p, bin) + 6.0206) < 0.01);
        CHECK(std::abs(binDb(p, 3 * bin) + 6.0206) < 0.01);
        double other = 0.0;
        for (std::size_t k = 1; k < p.size(); ++k)
            if (k != bin && k != 3 * bin) other += p[k];
        INFO("everything else " << 10.0 * std::log10(std::max(other, 1e-30)) << " dBFS");
        CHECK(10.0 * std::log10(std::max(other, 1e-30)) < -100.0);
    }
}

TEST_CASE("Ring mod: wet 0 is bit-identical to the input", "[ringmod]") {
    auto in = noise(10000, 1.0f, 17u);
    in[3] = -0.0f;
    in[4] = 1.0e-40f;
    in[5] = std::numeric_limits<float>::infinity();
    in[6] = std::numeric_limits<float>::quiet_NaN();
    in[7] = 1.0e30f;
    for (std::size_t block : {1u, 17u, 64u, 1031u}) {
        RingModulator r;
        r.prepare(kSr, 1031);
        r.setNoteHz(55.0f);
        r.setRatio(3.7f);
        r.setMix(0.0f);
        r.reset();
        auto y = in;
        for (std::size_t i = 0; i < y.size(); i += block) r.process(y.data() + i, std::min(block, y.size() - i));
        INFO("block " << block);
        CHECK(std::memcmp(in.data(), y.data(), in.size() * sizeof(float)) == 0);
    }
    // Also after ramping back down to 0.
    RingModulator r;
    r.prepare(kSr, 64);
    r.setNoteHz(55.0f);
    r.setMix(1.0f);
    r.reset();
    auto y = in;
    r.process(y.data(), 64);
    r.setMix(0.0f);
    r.process(y.data() + 64, 64); // ramp (32 samples) finishes inside this block
    auto tail = std::vector<float>(in.begin() + 128, in.end());
    r.process(y.data() + 128, y.size() - 128);
    CHECK(std::memcmp(tail.data(), y.data() + 128, tail.size() * sizeof(float)) == 0);
}

TEST_CASE("Ring mod: carrier follows ratio x note and resets to the start phase", "[ringmod]") {
    // DC input at wet 1 outputs the carrier itself.
    for (float ratio : {0.5f, 1.0f, 1.5f, 4.0f}) {
        const std::size_t bin = 41;
        const double f0 = static_cast<double>(bin) * kSr / static_cast<double>(kN);
        RingModulator r;
        r.prepare(kSr, 256);
        r.setNoteHz(static_cast<float>(f0 / ratio));
        r.setRatio(ratio);
        r.setMix(1.0f);
        r.reset();
        CHECK(std::abs(r.carrierHz() - f0) < 1e-3);
        std::vector<float> x(kN, 1.0f);
        for (std::size_t i = 0; i < kN; i += 256) r.process(x.data() + i, 256);
        const auto ref = sineOnBin(bin, kN);
        INFO("ratio " << ratio);
        CHECK(maxAbsDiff(x, ref) < 2e-6f);
    }
    RingModulator r;
    r.prepare(kSr, 256);
    r.setNoteHz(60.0f);
    r.setRatio(1.0f);
    r.setStartPhase(std::numbers::pi / 2.0);
    r.setMix(1.0f);
    r.reset();
    std::vector<float> a(1000, 1.0f), b(1000, 1.0f);
    r.process(a.data(), a.size());
    CHECK(std::abs(a[0] - 1.0f) < 1e-6f); // cos at t = 0
    r.reset();
    r.process(b.data(), b.size());
    CHECK(std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

TEST_CASE("Ring mod: ramped mix, block-size independence, extreme inputs", "[ringmod]") {
    const auto in = sineOnBin(31, 8192, 0.5);
    auto run = [&](std::size_t block) {
        RingModulator r;
        r.prepare(kSr, 1031);
        r.setNoteHz(90.0f);
        r.setRatio(1.0f);
        r.setMix(0.0f);
        r.reset();
        auto y = in;
        for (std::size_t i = 0; i < y.size(); i += block) {
            if (i >= 4000) r.setMix(1.0f); // a step request, applied as a 32-sample ramp
            r.process(y.data() + i, std::min(block, y.size() - i));
        }
        return y;
    };
    const auto yr = run(1);
    float jump = 0.0f;
    for (std::size_t i = 1; i < yr.size(); ++i) jump = std::max(jump, std::abs(yr[i] - yr[i - 1]));
    CHECK(jump < 0.05f); // no click from the mix change
    // Block size only moves the point where the change is requested; with the request on a
    // block boundary common to every size the output is identical.
    for (std::size_t block : {1u, 16u, 32u, 1000u}) {
        INFO("block " << block);
        CHECK(maxAbsDiff(yr, run(block)) == 0.0f);
    }
    for (float v : {1.0e6f, 1.0e-30f, 1.0e-40f, 0.0f}) {
        RingModulator r;
        r.prepare(kSr, 256);
        r.setMix(0.5f);
        r.reset();
        std::vector<float> x(48000, v);
        for (std::size_t i = 0; i < x.size(); i += 256) r.process(x.data() + i, std::min<std::size_t>(256, x.size() - i));
        CHECK(allFinite(x));
    }
}

TEST_CASE("Ring mod: bypass decided per sample, raw bytes equal across block sizes", "[ringmod][robust]") {
    // Signed zeros between normal samples; the mix ramps from 0.8 to 0 from sample 0. A per-call
    // bypass decision would turn some -0.0f into +0.0f in one block size and not in another.
    auto in = noise(4096, 0.5f, 9u);
    for (std::size_t i = 0; i < in.size(); i += 3) in[i] = -0.0f;
    auto run = [&](std::size_t block) {
        RingModulator r;
        r.prepare(kSr, 256);
        r.setNoteHz(55.0f);
        r.setRatio(1.5f);
        r.setMix(0.8f);
        r.reset();
        r.setMix(0.0f); // the ramp to dry starts at sample 0
        return processChunked(r, in, block);
    };
    const auto ref = run(1);
    for (std::size_t block : {2u, 3u, 7u, 31u, 32u, 33u, 64u, 1000u, 4096u}) {
        const auto y = run(block);
        INFO("block " << block);
        CHECK(std::memcmp(ref.data(), y.data(), ref.size() * sizeof(float)) == 0);
    }
    // After the 32-sample ramp the output is the input, bit for bit (signed zeros included).
    CHECK(std::memcmp(ref.data() + 32, in.data() + 32, (in.size() - 32) * sizeof(float)) == 0);
}

TEST_CASE("Ring mod: non-finite parameters are ignored, NaN input does not latch", "[ringmod][robust]") {
    const auto in = noise(8192, 0.5f, 10u);
    auto make = [] {
        auto r = std::make_unique<RingModulator>();
        r->prepare(kSr, 256);
        r->setNoteHz(55.0f);
        r->setRatio(2.0f);
        r->setStartPhase(0.3);
        r->setMix(0.7f);
        r->reset();
        return r;
    };
    auto ref = make();
    const auto yr = processChunked(*ref, in, 64);
    auto bad = make();
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setNoteHz(v);
        bad->setRatio(v);
        bad->setMix(v);
        bad->setStartPhase(static_cast<double>(v));
    }
    bad->reset();
    CHECK(bad->carrierHz() == 110.0f);
    const auto yb = processChunked(*bad, in, 64);
    CHECK(allFinite(yb));
    CHECK(maxAbsDiff(yr, yb) == 0.0f);

    // A NaN or infinite input sample has no state to poison: the next samples are clean.
    auto r = make();
    const auto yp = processChunked(*r, poisonedNoise(1024), 64);
    CHECK(allFinite(std::vector<float>(yp.begin() + 301, yp.end())));
    r->reset();
    auto fresh = make();
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*r, in, 64)) == 0.0f);
}
