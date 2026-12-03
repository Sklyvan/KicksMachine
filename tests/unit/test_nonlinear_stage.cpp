// NonlinearStage: a chain of memoryless shapers (and linear blocks) inside ONE up/down pair.
// BRIEF 6.2 grouping rule. A bare Oversampler needs the caller's FTZ/DAZ (ScopedNoDenormals);
// NonlinearStage sets them itself.
#include "dsp/Denormals.h"
#include "dsp/NonlinearStage.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kSr = 48000.0;

/// Linear block that records the rate it was prepared at (runs between shapers at the high rate).
struct RecordingGain {
    double preparedRate = 0.0;
    int preparedBlock = 0;
    float gain = 0.5f;
    void prepare(double sr, int maxBlock) noexcept {
        preparedRate = sr;
        preparedBlock = maxBlock;
    }
    void reset() noexcept {}
    void process(float* d, std::size_t n) noexcept {
        for (std::size_t i = 0; i < n; ++i) d[i] *= gain;
    }
};

std::vector<float> testSignal(std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(0.8 * std::sin(0.013 * double(i)) + 0.3 * std::sin(0.41 * double(i)));
    return x;
}

/// Clears FTZ and DAZ for its scope (x86 MXCSR; no-op elsewhere, where they are off by default),
/// so a block under test cannot lean on a guard held by its caller.
class ScopedDenormalsAllowed {
public:
    ScopedDenormalsAllowed() noexcept {
#if KM_HAS_SSE_CSR
        previous_ = _mm_getcsr();
        _mm_setcsr(previous_ & ~0x8040u);
#endif
    }
    ~ScopedDenormalsAllowed() noexcept {
#if KM_HAS_SSE_CSR
        _mm_setcsr(previous_);
#endif
    }
    ScopedDenormalsAllowed(const ScopedDenormalsAllowed&) = delete;
    ScopedDenormalsAllowed& operator=(const ScopedDenormalsAllowed&) = delete;

private:
    [[maybe_unused]] unsigned int previous_ = 0; // unused where the guard is a no-op
};

template <typename Stage>
std::vector<float> runBlocks(Stage& st, std::vector<float> x, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) st.process(x.data() + i, std::min(block, x.size() - i));
    return x;
}

} // namespace

TEST_CASE("NonlinearStage runs the whole chain inside one up/down pair", "[nonlinear-stage]") {
    const ScopedNoDenormals ftz; // for the bare Oversampler below
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(3.0f);
        chain.stage<2>().setDrive(2.0f);
        chain.stage<2>().setOutputGain(0.9f);
        chain.setAdaaOrder(AdaaOrder::Second);
        chain.prepare(kSr, 256, 4, filter);
        CHECK(chain.stage<1>().preparedRate == kSr * 4);
        CHECK(chain.stage<1>().preparedBlock == 256 * 4);

        // Same thing by hand: one oversampler, three blocks at the high rate.
        Oversampler os;
        os.prepare(kSr, 256, 4, filter, 2); // two ADAA2 stages: two top-rate samples of delay
        ShaperStage<shape::Tanh> a;
        a.setDrive(3.0f);
        a.setOrder(AdaaOrder::Second);
        RecordingGain g;
        ShaperStage<shape::HardClip> b;
        b.setDrive(2.0f);
        b.setOutputGain(0.9f);
        b.setOrder(AdaaOrder::Second);
        a.reset();
        b.reset();

        const auto x = testSignal(1024);
        auto expected = x;
        for (std::size_t i = 0; i < x.size(); i += 256) {
            auto hi = os.upsample(expected.data() + i, 256);
            a.process(hi.data(), hi.size());
            g.process(hi.data(), hi.size());
            b.process(hi.data(), hi.size());
            os.downsample(expected.data() + i, 256);
        }
        CHECK(runBlocks(chain, x, 256) == expected);
        CHECK(chain.latencySamples() == os.latencySamples());
    }
}

TEST_CASE("a three-stage chain uses exactly one up/down pair per block", "[nonlinear-stage]") {
    NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::Cubic>> chain;
    chain.prepare(kSr, 128, RenderQuality::Live);
    auto x = testSignal(1280);
    chain.process(x.data(), x.size()); // 10 blocks of maxBlock
    CHECK(chain.oversampler().upsampleCalls() == 10);
    CHECK(chain.oversampler().downsampleCalls() == 10);
}

TEST_CASE("grouped chain matches a per-stage oversampled chain within -80 dB RMS", "[nonlinear-stage]") {
    // Kick-like low-frequency content through smooth shapers: grouping must not change the sound,
    // only save conversions. Each chain's integer latency is trimmed before comparing.
    const std::size_t len = 16384;
    std::vector<float> x(len);
    for (std::size_t i = 0; i < len; ++i)
        x[i] = static_cast<float>(0.7 * std::sin(2.0 * 3.141592653589793 * 55.0 * double(i) / kSr) +
                                  0.25 * std::sin(2.0 * 3.141592653589793 * 170.0 * double(i) / kSr));
    const auto q = RenderQuality::Reference;

    NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::SineFold>> grouped;
    grouped.stage<0>().setDrive(2.0f);
    grouped.stage<2>().setDrive(1.5f);
    grouped.prepare(kSr, 512, q);
    const auto yg = runBlocks(grouped, x, 512);

    NonlinearStage<ShaperStage<shape::Tanh>> s1;
    NonlinearStage<RecordingGain> s2;
    NonlinearStage<ShaperStage<shape::SineFold>> s3;
    s1.stage<0>().setDrive(2.0f);
    s3.stage<0>().setDrive(1.5f);
    s1.prepare(kSr, 512, q);
    s2.prepare(kSr, 512, q);
    s3.prepare(kSr, 512, q);
    const auto yp = runBlocks(s3, runBlocks(s2, runBlocks(s1, x, 512), 512), 512);

    const auto lg = static_cast<std::size_t>(grouped.latencySamples());
    const auto lp = static_cast<std::size_t>(s1.latencySamples() + s2.latencySamples() + s3.latencySamples());
    double diff = 0.0, ref = 0.0;
    for (std::size_t n = 2048; n + std::max(lg, lp) < len; ++n) {
        const double a = yg[n + lg], b = yp[n + lp];
        diff += (a - b) * (a - b);
        ref += b * b;
    }
    const double db = 10.0 * std::log10(diff / ref);
    INFO("grouped vs per-stage RMS difference " << db << " dB");
    CHECK(db < -80.0);
}

TEST_CASE("render quality maps to the BRIEF settings and live never uses ADAA2", "[nonlinear-stage]") {
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        const auto s = qualitySettings(q);
        CHECK(s.order == AdaaOrder::First);
        CHECK(s.filter == OversamplingFilter::LiveIir);
    }
    CHECK(qualitySettings(RenderQuality::Eco).factor == 2);
    CHECK(qualitySettings(RenderQuality::Live).factor == 4);
    CHECK(qualitySettings(RenderQuality::LiveHq).factor == 8);
    const auto r = qualitySettings(RenderQuality::Reference);
    CHECK(r.factor == 8);
    CHECK(r.filter == OversamplingFilter::ReferenceFir);
    CHECK(r.order == AdaaOrder::Second);

    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> live;
    live.prepare(kSr, 64, RenderQuality::Live);
    CHECK(live.stage<0>().order() == AdaaOrder::First);
    CHECK(live.stage<1>().order() == AdaaOrder::First);
    CHECK(live.oversampler().factor() == 4);
    CHECK(live.oversampler().filter() == OversamplingFilter::LiveIir);
}

TEST_CASE("NonlinearStage latency includes the ADAA delay and stays exact for the reference", "[nonlinear-stage]") {
    // Reference: FIR 8x and two ADAA2 shapers (one top-rate sample each): still a whole number.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Cubic>> ref;
    ref.setAdaaOrder(AdaaOrder::Second);
    ref.prepare(kSr, 512, 8, OversamplingFilter::ReferenceFir);
    CHECK(ref.latencyExact() == static_cast<double>(ref.latencySamples()));

    // At tiny level the chain is linear (tanh(x) ~ x, cubic ~ 1.5x) and ADAA2 of a linear map is
    // a symmetric 3-tap average, so the impulse must land exactly on the reported latency.
    std::vector<float> x(512, 0.0f);
    x[20] = 1e-4f;
    const auto y = runBlocks(ref, x, 512);
    const auto L = static_cast<std::size_t>(ref.latencySamples());
    const auto peak = static_cast<std::size_t>(std::max_element(y.begin(), y.end()) - y.begin());
    CHECK(peak == 20 + L);
    for (std::size_t j = 1; j < 30; ++j) CHECK(y[20 + L + j] == Approx(y[20 + L - j]).margin(1e-6 * y[peak]));

    // Live: IIR 4x with ADAA1 (half a top-rate sample each).
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> live;
    live.setAdaaOrder(AdaaOrder::First);
    live.prepare(kSr, 512, 4, OversamplingFilter::LiveIir);
    Oversampler bare;
    bare.prepare(kSr, 512, 4, OversamplingFilter::LiveIir);
    CHECK(live.latencyExact() == Approx(bare.latencyExact() + 2 * 0.5 / 4.0));
    CHECK(live.latencySamples() == static_cast<int>(std::lround(live.latencyExact())));
}

TEST_CASE("NonlinearStage output is independent of block size", "[nonlinear-stage]") {
    const auto x = testSignal(4133);
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        for (auto order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
            auto make = [&] {
                NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::SineFold>> st;
                st.stage<0>().setDrive(4.0f);
                st.setAdaaOrder(order);
                st.prepare(kSr, 1031, 4, filter);
                return st;
            };
            auto ref = make();
            const auto yRef = runBlocks(ref, x, 1031);
            CHECK(km::test::allFinite(yRef));
            for (std::size_t block : {1u, 17u, 64u}) {
                auto st = make();
                CHECK(runBlocks(st, x, block) == yRef);
            }
            ref.reset();
            CHECK(runBlocks(ref, x, 1031) == yRef);
        }
    }
}

TEST_CASE("NonlinearStage accepts blocks larger than maxBlock and extreme input", "[nonlinear-stage]") {
    const ScopedNoDenormals ftz; // for the bare Oversampler below
    NonlinearStage<ShaperStage<shape::HardClip>> st;
    st.stage<0>().setDrive(10.0f);
    st.setAdaaOrder(AdaaOrder::Second);
    st.prepare(kSr, 32, 8, OversamplingFilter::ReferenceFir);
    std::vector<float> x(1000, 0.0f);
    x[0] = 1e6f;
    x[1] = -1e6f;
    x[2] = 1e-30f;
    x[3] = -1e-38f;
    st.process(x.data(), x.size()); // 1000 > maxBlock 32: processed in chunks
    CHECK(km::test::allFinite(x));

    // The clipper output is within [-1, 1], so the result is bounded by the L1 norm of the
    // decimation path's top-rate impulse response: one output sample sums over every top-rate
    // input position, i.e. over all 8 phases.
    double l1 = 0.0;
    for (std::size_t phase = 0; phase < 8; ++phase) {
        Oversampler os;
        os.prepare(kSr, 32, 8, OversamplingFilter::ReferenceFir, 1);
        std::vector<float> zeros(32, 0.0f), y(32);
        double sum = 0.0;
        for (int block = 0; block < 4; ++block) {
            auto hi = os.upsample(zeros.data(), 32);
            if (block == 0) hi[phase] = 1.0f;
            os.downsample(y.data(), 32);
            for (float v : y) sum += std::abs(v);
        }
        l1 += sum;
    }
    INFO("peak " << km::test::peakAbs(x) << ", L1 bound " << l1);
    CHECK(km::test::peakAbs(x) <= l1 + 1e-4);
}

// D-130: a drive glide moves the pre-gain per sample (linear part, then two one-poles), lands
// exactly on the target and then runs the fixed-drive kernel, so the output after the glide equals
// a stage that was set to the target directly (the ADAA state holds the last driven inputs, which
// are the same).
TEST_CASE("ShaperStage drive glide is smooth, block-split safe and lands on the fixed-drive kernel", "[nonlinear-stage]") {
    constexpr int kRamp = 100;
    for (double k : {1.0, 0.05}) {
        for (AdaaOrder order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
            INFO("order " << static_cast<int>(order) << " smoothing coefficient " << k);
            std::vector<float> x(1200);
            for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.6f * std::sin(0.037f * static_cast<float>(i));
            const auto make = [&](float drive) {
                ShaperStage<shape::Tanh> s;
                s.setOrder(order);
                s.setDriveGlide(kRamp, k);
                s.setDrive(drive);
                s.reset();
                return s;
            };

            // Glide from 2 to 6, one sample per call, recording the drive and where it lands.
            auto single = make(2.0f);
            single.glideDrive(6.0f);
            CHECK(single.driveGliding());
            CHECK(single.driveTarget() == 6.0f);
            auto a = x;
            std::size_t landed = 0;
            float prev = 2.0f, maxStep = 0.0f;
            bool monotonic = true;
            for (std::size_t i = 0; i < a.size(); ++i) {
                single.process(a.data() + i, 1);
                const float d = single.drive();
                monotonic = monotonic && d >= prev && d <= 6.0f;
                maxStep = std::max(maxStep, d - prev);
                prev = d;
                if (landed == 0 && !single.driveGliding()) landed = i + 1;
            }
            CHECK(monotonic);
            CHECK(maxStep <= 4.0f / kRamp * 1.0001f); // never faster than the linear part
            CHECK(single.drive() == 6.0f);
            REQUIRE(landed >= static_cast<std::size_t>(kRamp));
            CHECK(landed < x.size() - 10);

            // The same glide in uneven blocks and in one call.
            auto uneven = make(2.0f);
            uneven.glideDrive(6.0f);
            auto b = x;
            for (std::size_t i = 0, n = 7; i < b.size(); i += n, n = n * 3 % 61 + 1)
                uneven.process(b.data() + i, std::min(n, b.size() - i));
            CHECK(a == b);
            auto whole = make(2.0f);
            whole.glideDrive(6.0f);
            auto c = x;
            whole.process(c.data(), c.size());
            CHECK(a == c);

            // After the glide (plus the ADAA memory) the output is bit for bit a stage held at 6.
            auto fixed = make(6.0f);
            auto f = x;
            fixed.process(f.data(), f.size());
            bool same = true;
            for (std::size_t i = landed + 2; i < x.size(); ++i) same = same && a[i] == f[i];
            CHECK(same);

            // A new target mid-glide continues from the current value: no jump in the drive.
            auto re = make(2.0f);
            re.glideDrive(6.0f);
            auto r = x;
            re.process(r.data(), 40);
            const float before = re.drive();
            re.glideDrive(3.0f);
            re.process(r.data() + 40, 1);
            CHECK(std::abs(re.drive() - before) <= 4.0f / kRamp * 1.0001f);

            // Re-targeting to the current target does nothing; reset() lands a running glide.
            single.glideDrive(6.0f);
            CHECK_FALSE(single.driveGliding());
            single.glideDrive(1.0f);
            single.reset();
            CHECK_FALSE(single.driveGliding());
            CHECK(single.drive() == 1.0f);
        }
    }

    // With the one-poles off the glide is linear: drive(k) = 2 + 4 (k + 1) / kRamp.
    ShaperStage<shape::Tanh> naive;
    naive.setOrder(AdaaOrder::None);
    naive.setDriveGlide(kRamp, 1.0);
    naive.setDrive(2.0f);
    naive.glideDrive(6.0f);
    std::vector<float> small(kRamp, 0.01f);
    naive.process(small.data(), small.size());
    CHECK_FALSE(naive.driveGliding());
    for (int k = 0; k < kRamp; ++k) {
        const double d = 2.0 + 4.0 * (k + 1) / kRamp;
        CHECK(small[static_cast<std::size_t>(k)] == Approx(std::tanh(0.01 * d)).epsilon(1e-5));
    }

    // No glide configured: glideDrive() steps like setDrive().
    ShaperStage<shape::Tanh> step;
    step.glideDrive(3.0f);
    CHECK_FALSE(step.driveGliding());
    CHECK(step.drive() == 3.0f);
}

TEST_CASE("NonlinearStage tails after a burst reach exact zero without the caller's FTZ/DAZ", "[nonlinear-stage][denormal]") {
    // The stage holds ScopedNoDenormals itself (the half-band IIRs are feedback paths). Without it
    // a tanh group's tail sits near 1e-45 for good and costs 4x to 8x the CPU (PR #3 review).
    const ScopedDenormalsAllowed allow;
    const std::size_t block = 128, burst = 12000, silence = 96000; // 0.25 s of 60 Hz, then 2 s
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        INFO("quality " << static_cast<int>(q));
        NonlinearStage<ShaperStage<shape::Tanh>> st;
        st.prepare(kSr, static_cast<int>(block), q);
        std::vector<float> x(burst + silence, 0.0f);
        for (std::size_t i = 0; i < burst; ++i) x[i] = static_cast<float>(0.8 * std::sin(2.0 * 3.141592653589793 * 60.0 * double(i) / kSr));
        const auto y = runBlocks(st, x, block);
        std::size_t subnormal = 0, lastNonZero = 0;
        for (std::size_t i = 0; i < y.size(); ++i) {
            if (std::fpclassify(y[i]) == FP_SUBNORMAL) ++subnormal;
            if (y[i] != 0.0f) lastNonZero = i;
        }
        INFO("last non-zero output sample " << lastNonZero << " of " << y.size());
        CHECK(km::test::allFinite(y));
        CHECK(subnormal == 0);
        CHECK(lastNonZero + 48000 < y.size()); // exact zeros for (at least) the last second
#if KM_HAS_SSE_CSR
        CHECK((_mm_getcsr() & 0x8040u) == 0u); // the stage restored the caller's mode
#endif
    }
}
