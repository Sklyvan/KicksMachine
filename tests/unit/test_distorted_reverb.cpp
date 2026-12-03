// DistortedReverb (feature P3-DSP-015): FDN with a shaper inside the feedback loop. Oversampling
// only, never ADAA in feedback (BRIEF 6.2): the feedback template rejects stateful (ADAA)
// shapers at compile time (also checked by the compile-fail tests in tests/compile_fail/).
// Stable and bounded at maximum drive. DECISIONS D-075 and D-076.
#include "dsp/DistortedReverb.h"
#include "dsp/FeedbackShaper.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Shapers.h"
#include "ReverbUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

// Static analysis: only stateless shapes with a float / SIMD apply() fit the feedback template.
static_assert(kFeedbackSafe<loopshape::Linear>);
static_assert(kFeedbackSafe<loopshape::Tanh>);
static_assert(kFeedbackSafe<loopshape::HardClip>);
static_assert(!kFeedbackSafe<Adaa1<shape::Tanh>>);
static_assert(!kFeedbackSafe<Adaa2<shape::Tanh>>);
static_assert(!kFeedbackSafe<Adaa1<shape::HardClip>>);
static_assert(!kFeedbackSafe<ShaperStage<shape::Tanh>>);
static_assert(!kFeedbackSafe<shape::Tanh>); // the ADAA function set is not a loop shape either

namespace {

std::unique_ptr<DistortedReverb> make(double sr, LoopShape shape, float drive, float t60, RenderQuality q = RenderQuality::Live,
                                      int maxBlock = 1031) {
    auto r = std::make_unique<DistortedReverb>();
    r->prepare(sr, maxBlock, q);
    r->setShape(shape);
    r->setDrive(drive);
    r->setDecay(t60);
    r->setHfDamping(1.0f);
    r->setModulation(0.3f, 0.7f);
    r->setMix(1.0f);
    r->reset();
    return r;
}

} // namespace

TEST_CASE("Loop shapes are passive: odd, monotonic, |f(x)| <= |x|, slope <= 1, saturating at 1", "[distorted][shape]") {
    const auto check = [](auto f, const char* name) {
        float prev = f(-100.0f);
        for (int i = -100000; i <= 100000; ++i) {
            const float x = static_cast<float>(i) * 1e-3f;
            const float y = f(x);
            INFO(name << " at " << x);
            REQUIRE(y == -f(-x));
            REQUIRE(std::abs(y) <= std::abs(x));
            REQUIRE(y >= prev - 3e-7f); // monotonic to float rounding (a few ulps just below 1)
            REQUIRE(y - prev <= 1e-3f * 1.0001f + 1e-7f);
            prev = y;
        }
        CHECK(f(1e6f) == f(100.0f));
        CHECK(std::abs(f(100.0f)) <= 1.0f);
        CHECK(f(100.0f) > 0.999f);
    };
    check([](float x) { return loopshape::Tanh::apply(x); }, "Tanh");
    check([](float x) { return loopshape::HardClip::apply(x); }, "HardClip");
    CHECK(loopshape::HardClip::apply(64.0f) == 1.0f); // the clamp point is already 1 in float
    CHECK(loopshape::HardClip::apply(1.0f) > loopshape::Tanh::apply(1.0f)); // the harder knee
}

TEST_CASE("DistortedReverb: the loop is oversampled for every render quality", "[distorted]") {
    // D-076: Reference 16x FIR; Live and LiveHq 8x IIR at every drive and decay (Live 4x fails the
    // -60 dBFS gate at long decays even at drive 1); Eco 2x.
    struct Q {
        RenderQuality q;
        int factor;
        OversamplingFilter filter;
    };
    for (const Q c : {Q{RenderQuality::Eco, 2, OversamplingFilter::LiveIir}, Q{RenderQuality::Live, 8, OversamplingFilter::LiveIir},
                      Q{RenderQuality::LiveHq, 8, OversamplingFilter::LiveIir},
                      Q{RenderQuality::Reference, 16, OversamplingFilter::ReferenceFir}}) {
        DistortedReverb r;
        r.prepare(48000.0, 64, c.q);
        INFO("quality " << static_cast<int>(c.q));
        CHECK(r.oversamplingFactor() == c.factor);
        CHECK(r.coreRate() == 48000.0 * c.factor);
        CHECK(DistortedReverb::loopQuality(c.q).factor == c.factor);
        CHECK(DistortedReverb::loopQuality(c.q).filter == c.filter);
        CHECK(DistortedReverb::loopQuality(c.q).order == AdaaOrder::None); // never ADAA in a loop
    }
    DistortedReverb def;
    def.prepare(48000.0, 64);
    CHECK(def.oversamplingFactor() == 8); // Live
}

TEST_CASE("DistortedReverb: loop with drive at maximum stays bounded below 4.0 over 60 s of noise", "[distorted][stability]") {
    for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
        auto r = make(48000.0, shape, DistortedReverb::kMaxDrive, FdnCore::kMaxDecay, RenderQuality::Live, 512);
        const auto x = noise(static_cast<std::size_t>(60.0 * 48000.0), 1.0f, 31u);
        float peak = 0.0f;
        bool finite = true;
        std::vector<float> buf(512);
        for (std::size_t i = 0; i < x.size(); i += 512) {
            std::copy(x.begin() + static_cast<std::ptrdiff_t>(i), x.begin() + static_cast<std::ptrdiff_t>(i + 512), buf.begin());
            r->process(buf.data(), 512);
            finite = finite && allFinite(buf);
            peak = std::max(peak, peakAbs(buf));
        }
        INFO("shape " << static_cast<int>(shape) << ": peak " << peak);
        CHECK(finite);
        CHECK(peak < 4.0f);
    }
}

TEST_CASE("DistortedReverb: maximum drive and decay stay bounded over 60 s of noise at 192 kHz and in Reference",
          "[distorted][stability][sweep]") {
    // Same check as above for the other loop rates: Live at 192 kHz (8x, 1.5 MHz loop), Reference
    // at 48 and 192 kHz (16x FIR, loop at 768 kHz and 3.1 MHz).
    struct C {
        double sr;
        RenderQuality q;
    };
    for (const C c : {C{192000.0, RenderQuality::Live}, C{48000.0, RenderQuality::Reference}, C{192000.0, RenderQuality::Reference}}) {
        for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
            auto r = make(c.sr, shape, DistortedReverb::kMaxDrive, FdnCore::kMaxDecay, c.q, 512);
            const auto x = noise(static_cast<std::size_t>(60.0 * c.sr), 1.0f, 31u);
            float peak = 0.0f;
            bool finite = true;
            std::vector<float> buf(512);
            for (std::size_t i = 0; i < x.size(); i += 512) {
                std::copy(x.begin() + static_cast<std::ptrdiff_t>(i), x.begin() + static_cast<std::ptrdiff_t>(i + 512), buf.begin());
                r->process(buf.data(), 512);
                finite = finite && allFinite(buf);
                peak = std::max(peak, peakAbs(buf));
            }
            INFO("sr " << c.sr << " quality " << static_cast<int>(c.q) << " (" << r->oversamplingFactor() << "x) shape "
                       << static_cast<int>(shape) << ": peak " << peak);
            CHECK(finite);
            CHECK(peak < 4.0f);
        }
    }
}

TEST_CASE("DistortedReverb: a copy is an independent reverb", "[distorted][copy]") {
    const auto proc = [](DistortedReverb& r, std::vector<float>& x) { r.process(x.data(), x.size()); };
    CHECK(copyIsIndependent([] { return make(48000.0, LoopShape::Tanh, 6.0f, 1.0f); }, proc, 4800, 9600));
}

TEST_CASE("DistortedReverb: every drive and shape decays to silence after the input stops", "[distorted][stability]") {
    for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
        for (float drive : {1.0f, 4.0f, DistortedReverb::kMaxDrive}) {
            auto r = make(48000.0, shape, drive, 1.0f);
            auto x = noise(6 * 48000, 1.0f, 41u);
            std::fill(x.begin() + 48000, x.end(), 0.0f);
            const auto y = processChunked(*r, x, 256);
            const std::vector<float> last(y.end() - 24000, y.end());
            INFO("shape " << static_cast<int>(shape) << " drive " << drive << ": tail peak " << peakAbs(last));
            CHECK(allFinite(y));
            CHECK(peakAbs(last) < 1e-4f); // 4.5 s after a 1 s reverb
        }
    }
}

TEST_CASE("DistortedReverb: drive adds harmonics, unity drive at low level is nearly linear", "[distorted]") {
    // A quiet impulse through drive 1 must look like the linear FDN (tanh(x) ~ x); at high drive
    // and high level the output must differ from a scaled copy of the quiet one.
    const auto quiet = [](float drive, float level) {
        auto r = make(48000.0, LoopShape::Tanh, drive, 1.0f);
        std::vector<float> x(48000, 0.0f);
        x[0] = level;
        auto y = processChunked(*r, x, 64);
        for (auto& v : y) v /= level;
        return y;
    };
    const auto a = quiet(1.0f, 1e-3f);
    const auto b = quiet(1.0f, 2e-3f);
    CHECK(maxAbsDiff(a, b) < 1e-3f * peakAbs(a));
    const auto c = quiet(DistortedReverb::kMaxDrive, 1.0f);
    CHECK(maxAbsDiff(a, c) > 0.05f * peakAbs(a));
}

TEST_CASE("DistortedReverb: DC after the asymmetric input stays below 1e-3", "[distorted][dc]") {
    auto r = make(48000.0, LoopShape::Tanh, 8.0f, 1.5f);
    // Half-wave rectified noise: strongly asymmetric, large DC.
    auto x = noise(10 * 48000, 1.0f, 51u);
    for (auto& v : x) v = std::max(v, 0.0f);
    const auto y = processChunked(*r, x, 128);
    CHECK(allFinite(y));
    const double dc = mean(y, 5 * 48000);
    INFO("DC " << dc);
    CHECK(std::abs(dc) < 1e-3);
}

TEST_CASE("DistortedReverb: block-size independent, sample rates 44.1 to 192 kHz", "[distorted][invariance]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto x = noise(static_cast<std::size_t>(0.2 * sr), 0.8f, 61u);
        auto ref = make(sr, LoopShape::Tanh, 6.0f, 1.0f);
        const auto y0 = processChunked(*ref, x, 1);
        CHECK(allFinite(y0));
        for (std::size_t block : {17u, 64u, 1031u}) {
            auto r = make(sr, LoopShape::Tanh, 6.0f, 1.0f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(processChunked(*r, x, block), y0) == 0.0f);
        }
    }
}

TEST_CASE("DistortedReverb: scalar, baseline and AVX2 paths agree with the shaper in the loop", "[distorted][simd]") {
    const auto x = noise(12000, 1.0f, 71u);
    for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
        auto ref = make(48000.0, shape, 10.0f, 1.0f);
        ref->setSimdPath(simd::Path::Scalar);
        const auto y0 = processChunked(*ref, x, 64);
        for (simd::Path p : {simd::Path::Baseline, simd::Path::Avx2}) {
            if (!simd::isAvailable(p)) continue;
            auto r = make(48000.0, shape, 10.0f, 1.0f);
            r->setSimdPath(p);
            const float d = maxAbsDiff(processChunked(*r, x, 64), y0);
            INFO(simd::name(p) << " shape " << static_cast<int>(shape) << ": " << d);
            CHECK(d <= 1e-6f);
        }
    }
}

TEST_CASE("DistortedReverb: extreme inputs stay finite", "[distorted][robust]") {
    for (float level : {1e6f, -1e6f, 1e-30f, 1e-40f, 0.0f}) {
        auto r = make(48000.0, LoopShape::HardClip, DistortedReverb::kMaxDrive, 5.0f);
        const auto y = processChunked(*r, std::vector<float>(24000, level), 64);
        INFO("level " << level);
        CHECK(allFinite(y));
        if (level == 0.0f) CHECK(peakAbs(y) == 0.0f);
    }
}
