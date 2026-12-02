// FdnReverb (feature P3-DSP-014): 8x8 FDN, Hadamard or Householder, modulated delays, per-line
// damping, short prime delays 7 to 40 ms, 100% wet capable. RT60 accuracy, echo density, SIMD
// paths, robustness, block-size and sample-rate invariance. BRIEF 6.1, DECISIONS D-070 to D-072.
#include "dsp/FdnReverb.h"
#include "ReverbUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

struct FdnSettings {
    double sr = 48000.0;
    float t60 = 1.0f;
    float hfRatio = 1.0f;
    float modDepthMs = 0.3f;
    float modRateHz = 0.7f;
    float preDelayMs = 0.0f;
    FdnMatrix matrix = FdnMatrix::Hadamard;
};

std::unique_ptr<FdnReverb> make(const FdnSettings& s, int maxBlock = 1031) {
    auto r = std::make_unique<FdnReverb>();
    r->prepare(s.sr, maxBlock);
    r->setDecay(s.t60);
    r->setHfDamping(s.hfRatio);
    r->setModulation(s.modDepthMs, s.modRateHz);
    r->setPreDelayMs(s.preDelayMs);
    r->setMatrix(s.matrix);
    r->setMix(1.0f);
    r->reset();
    return r;
}

std::vector<float> ir(const FdnSettings& s, double seconds) {
    auto r = make(s);
    return impulseResponse(*r, static_cast<std::size_t>(seconds * s.sr), 64);
}

} // namespace

TEST_CASE("FdnReverb: line lengths are distinct primes from 7 to 40 ms", "[fdn]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        FdnReverb r;
        r.prepare(sr, 64);
        for (int i = 0; i < FdnCore::kLines; ++i) {
            const int m = r.core().lineLength(i);
            INFO("sr " << sr << " line " << i << " length " << m);
            CHECK(m >= 7e-3 * sr);
            CHECK(m <= 40e-3 * sr);
            bool prime = m > 1;
            for (int d = 2; d * d <= m && prime; ++d) prime = (m % d) != 0;
            CHECK(prime);
            for (int j = 0; j < i; ++j) CHECK(r.core().lineLength(j) != m);
        }
    }
}

TEST_CASE("FdnReverb: RT60 matches the target within 10% for 3 settings", "[fdn][rt60]") {
    // 1: short, Hadamard, modulated, 48 kHz.  2: medium, Householder, unmodulated, 96 kHz.
    // 3: long, Hadamard, modulated, 44.1 kHz.  Flat damping: the decay is the same at every frequency.
    const FdnSettings cases[] = {
        {48000.0, 0.4f, 1.0f, 0.3f, 0.7f, 0.0f, FdnMatrix::Hadamard},
        {96000.0, 1.5f, 1.0f, 0.0f, 0.7f, 5.0f, FdnMatrix::Householder},
        {44100.0, 4.0f, 1.0f, 0.5f, 1.1f, 0.0f, FdnMatrix::Hadamard},
    };
    for (const auto& s : cases) {
        const auto h = ir(s, 1.5 * s.t60 + 0.2);
        const auto fit = fitDecay(h, s.sr);
        INFO("target " << s.t60 << " s at " << s.sr << " Hz: measured " << fit.t60 << " s, EDC deviation "
                       << fit.maxDevDb << " dB");
        CHECK(std::abs(fit.t60 / s.t60 - 1.0) < 0.10);
        CHECK(allFinite(h));
    }
}

TEST_CASE("FdnReverb: per-line damping keeps the low-band RT60 and shortens the high band", "[fdn][rt60]") {
    FdnSettings s{48000.0, 2.0f, 0.4f, 0.3f, 0.7f, 0.0f, FdnMatrix::Hadamard};
    const auto h = ir(s, 3.2);
    auto r = make(s);
    const auto lo = fitDecay(bandPass(h, s.sr, 250.0, 1.4), s.sr);
    const auto hi = fitDecay(bandPass(h, s.sr, 6000.0, 1.4), s.sr);
    const double loDesign = r->core().designT60(250.0);
    const double hiDesign = r->core().designT60(6000.0);
    INFO("250 Hz: " << lo.t60 << " s (design " << loDesign << "), 6 kHz: " << hi.t60 << " s (design " << hiDesign << ")");
    CHECK(std::abs(lo.t60 / loDesign - 1.0) < 0.10);
    CHECK(std::abs(loDesign / s.t60 - 1.0) < 0.05);
    CHECK(std::abs(hi.t60 / hiDesign - 1.0) < 0.15);
    CHECK(hi.t60 < 0.75 * lo.t60);
}

TEST_CASE("FdnReverb: echo density in the first 50 ms exceeds 1000 per second", "[fdn][density]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (float depth : {0.0f, 0.3f}) {
            FdnSettings s{sr, 1.0f, 1.0f, depth, 0.7f, 0.0f, FdnMatrix::Hadamard};
            const auto h = ir(s, 0.2);
            const double d = echoDensityPerSecond(h, sr, 0.05);
            const double onsetMs = 1e3 * static_cast<double>(onsetIndex(h)) / sr;
            INFO("sr " << sr << " depth " << depth << " ms: " << d << " echoes/s, onset " << onsetMs << " ms");
            CHECK(d > 1000.0);
            CHECK(onsetMs < 8.0); // the shortest line (7 ms) arrives first
        }
    }
    // With a pre-delay the onset moves by the pre-delay and the density is unchanged.
    FdnSettings s{48000.0, 1.0f, 1.0f, 0.0f, 0.7f, 12.0f, FdnMatrix::Hadamard};
    const auto h = ir(s, 0.25);
    const double onsetMs = 1e3 * static_cast<double>(onsetIndex(h)) / s.sr;
    CHECK(onsetMs > 18.0);
    CHECK(onsetMs < 20.5);
    CHECK(echoDensityPerSecond(h, s.sr, 0.05) > 1000.0);
}

TEST_CASE("FdnReverb: no NaN over 10 s at 192 kHz", "[fdn][robust]") {
    FdnSettings s{192000.0, FdnCore::kMaxDecay, 1.0f, FdnCore::kMaxModDepthMs, 5.0f, 0.0f, FdnMatrix::Hadamard};
    auto r = make(s, 512);
    auto x = noise(static_cast<std::size_t>(10.0 * s.sr), 1.0f, 99u);
    std::fill(x.begin() + static_cast<std::ptrdiff_t>(s.sr), x.end(), 0.0f); // 1 s of noise, 9 s of tail
    const auto y = processChunked(*r, x, 512);
    CHECK(allFinite(y));
    CHECK(peakAbs(y) < 100.0f);
}

TEST_CASE("FdnReverb: extreme inputs stay finite and silence stays silent", "[fdn][robust]") {
    for (float level : {1e6f, 1e-30f, 1e-40f, 0.0f}) {
        auto r = make({48000.0, 3.0f, 0.5f, 0.3f, 0.7f, 10.0f, FdnMatrix::Hadamard});
        std::vector<float> x(48000, level);
        const auto y = processChunked(*r, x, 64);
        INFO("level " << level);
        CHECK(allFinite(y));
        if (level == 0.0f) CHECK(peakAbs(y) == 0.0f);
    }
}

TEST_CASE("FdnReverb: bounded and decays to silence, no DC drift over 10 s", "[fdn][robust]") {
    auto r = make({48000.0, 2.0f, 0.5f, 0.3f, 0.7f, 0.0f, FdnMatrix::Hadamard});
    auto x = noise(480000, 0.5f, 7u);
    std::fill(x.begin() + 48000, x.end(), 0.0f);
    const auto y = processChunked(*r, x, 128);
    CHECK(allFinite(y));
    CHECK(peakAbs(y) < 4.0f);
    CHECK(std::abs(mean(y, 96000)) < 1e-4);
    const std::vector<float> last(y.end() - 48000, y.end());
    CHECK(peakAbs(last) < 1e-4f); // 8 s after a 2 s reverb: about -240 dB
}

TEST_CASE("FdnReverb: mix 0 is the dry signal and mix 1 has no dry path", "[fdn]") {
    auto r = make({48000.0, 1.0f, 1.0f, 0.3f, 0.7f, 0.0f, FdnMatrix::Hadamard});
    r->setMix(0.0f);
    r->reset();
    const auto x = noise(4800, 0.5f, 3u);
    CHECK(maxAbsDiff(processChunked(*r, x, 64), x) == 0.0f);
    auto w = make({48000.0, 1.0f, 1.0f, 0.3f, 0.7f, 0.0f, FdnMatrix::Hadamard});
    const auto h = impulseResponse(*w, 4800, 64);
    for (std::size_t i = 0; i < 300; ++i) CHECK(h[i] == 0.0f); // nothing before the 7 ms line
}

TEST_CASE("FdnReverb: block-size independent at 44.1 to 192 kHz", "[fdn][invariance]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const FdnSettings s{sr, 1.2f, 0.5f, 0.4f, 0.9f, 3.0f, FdnMatrix::Hadamard};
        const auto x = noise(static_cast<std::size_t>(0.3 * sr), 0.5f, 11u);
        auto ref = make(s);
        const auto y0 = processChunked(*ref, x, 1);
        for (std::size_t block : {17u, 64u, 1031u}) {
            auto r = make(s);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(processChunked(*r, x, block), y0) == 0.0f);
        }
    }
}

TEST_CASE("FdnReverb: scalar, baseline and AVX2 paths agree", "[fdn][simd]") {
    const FdnSettings s{48000.0, 1.5f, 0.5f, 0.5f, 1.3f, 2.0f, FdnMatrix::Hadamard};
    const auto x = noise(24000, 0.7f, 21u);
    for (FdnMatrix m : {FdnMatrix::Hadamard, FdnMatrix::Householder}) {
        auto ref = make(s);
        ref->setMatrix(m);
        ref->setSimdPath(simd::Path::Scalar);
        const auto y0 = processChunked(*ref, x, 64);
        for (simd::Path p : {simd::Path::Baseline, simd::Path::Avx2}) {
            if (!simd::isAvailable(p)) continue;
            auto r = make(s);
            r->setMatrix(m);
            r->setSimdPath(p);
            const float d = maxAbsDiff(processChunked(*r, x, 64), y0);
            INFO(simd::name(p) << " matrix " << static_cast<int>(m) << ": max diff " << d);
            CHECK(d <= 1e-6f);
        }
    }
}

TEST_CASE("FdnReverb: deterministic after reset", "[fdn]") {
    auto r = make({48000.0, 1.0f, 0.5f, 0.3f, 0.7f, 4.0f, FdnMatrix::Hadamard});
    const auto x = syntheticKick(48000.0);
    const auto a = processChunked(*r, x, 64);
    r->reset();
    const auto b = processChunked(*r, x, 64);
    CHECK(maxAbsDiff(a, b) == 0.0f);
}

TEST_CASE("FdnReverb: RT60 within 10% at both ends of the decay range, 44.1 and 192 kHz", "[fdn][rt60]") {
    for (double sr : {44100.0, 192000.0}) {
        for (float t60 : {FdnCore::kMinDecay, FdnCore::kMaxDecay}) {
            for (float depth : {0.0f, 0.5f}) {
                const auto h = ir({sr, t60, 1.0f, depth, 0.7f, 0.0f, FdnMatrix::Hadamard}, std::max(0.6, 0.75 * t60 + 0.3));
                const auto fit = fitDecay(h, sr);
                INFO("sr " << sr << " T60 " << t60 << " depth " << depth << ": measured " << fit.t60 << " s, EDC deviation "
                           << fit.maxDevDb << " dB");
                CHECK(std::abs(fit.t60 / t60 - 1.0) < 0.10);
            }
        }
    }
}

TEST_CASE("FdnReverb: a copy is an independent reverb (no shared delay memory)", "[fdn][copy]") {
    const FdnSettings s{48000.0, 1.0f, 0.5f, 0.3f, 0.7f, 4.0f, FdnMatrix::Hadamard};
    const auto proc = [](auto& r, std::vector<float>& x) { r.process(x.data(), x.size()); };
    CHECK(copyIsIndependent([&] { return make(s); }, proc, 4800, 9600));
    // The core alone, as DistortedReverb holds it.
    const auto makeCore = [] {
        auto c = std::make_unique<FdnCore>();
        c->prepare(48000.0);
        c->setDecay(1.0f);
        c->reset();
        return c;
    };
    const auto procCore = [](FdnCore& c, std::vector<float>& x) { c.process(x.data(), x.data(), x.size()); };
    CHECK(copyIsIndependent(makeCore, procCore, 4800, 9600));
    // Copy assignment over a block prepared at another rate.
    auto src = makeCore();
    auto dst = std::make_unique<FdnCore>();
    dst->prepare(96000.0);
    *dst = *src;
    auto x1 = noise(4800, 0.5f, 7u);
    auto x2 = x1;
    procCore(*src, x1);
    procCore(*dst, x2);
    CHECK(x1 == x2);
}
