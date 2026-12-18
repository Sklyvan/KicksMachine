// P3-DSP-020: reprocess passes. An EQ/clip/distortion sub-chain repeated N times as one block
// (BRIEF 4 "EQ, distortion, EQ, distortion, 3 to 5 passes"). Acceptance: N = 1..5 passes give
// monotonically increasing odd-harmonic energy on a sine; one oversampling pair per group whatever N.
// Built against the P1 NonlinearStage and shapers; the shaper groups and EQ bells of PR #7 plug in
// through the same stage interface.
#include "dsp/NonlinearStage.h"
#include "dsp/Reprocess.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {
constexpr double kSr = 48000.0;

/// Stateful linear test "EQ": one-pole high-pass at 200 Hz, designed at the rate it is prepared at.
struct TestHighPass {
    double rate = 0.0;
    int prepares = 0;
    float r = 0.0f, x1 = 0.0f, y1 = 0.0f;
    void prepare(double highRate, int /*highBlock*/) {
        rate = highRate;
        ++prepares;
        r = static_cast<float>(std::exp(-2.0 * std::numbers::pi * 200.0 / highRate));
        reset();
    }
    void reset() noexcept { x1 = y1 = 0.0f; }
    void process(float* d, std::size_t n) noexcept {
        for (std::size_t i = 0; i < n; ++i) {
            const float y = d[i] - x1 + r * y1;
            x1 = d[i];
            y1 = y;
            d[i] = y;
        }
    }
};

/// Records the rate and block sizes it sees (one pass of the sub-chain).
struct Probe {
    double rate = 0.0;
    std::size_t calls = 0, samples = 0;
    void prepare(double highRate, int /*highBlock*/) { rate = highRate; }
    void reset() noexcept {}
    void process(float*, std::size_t n) noexcept {
        ++calls;
        samples += n;
    }
};

using Pass = SubChain<TestHighPass, ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>>;

std::vector<float> sine(double hz, float amp, std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / kSr));
    return x;
}

/// Odd-harmonic power (3rd and up, below 20 kHz) of a coherently sampled sine on odd bin `bin`.
double oddHarmonicPower(const std::vector<float>& y, std::size_t off, std::size_t n, std::size_t bin) {
    const auto p = km::test::coherentPowerDbfsLinear(y.data() + off, n);
    double e = 0.0;
    for (std::size_t h = 3; h * bin < p.size() && static_cast<double>(h * bin) * kSr / static_cast<double>(n) < 20000.0;
         h += 2)
        e += p[h * bin];
    return e;
}
} // namespace

TEST_CASE("one to five passes give monotonically increasing odd-harmonic energy", "[reprocess]") {
    constexpr std::size_t kN = 16384;
    constexpr std::size_t kBin = 171; // about 501 Hz, odd
    const double hz = static_cast<double>(kBin) * kSr / static_cast<double>(kN);
    for (RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        double previous = -1.0;
        for (int passes = 1; passes <= 5; ++passes) {
            NonlinearStage<Reprocess<Pass>> st;
            st.stage<0>().setPasses(passes);
            st.stage<0>().forEachPass([](Pass& p) {
                p.stage<1>().setDrive(2.0f);  // +6 dB into tanh each pass
                p.stage<2>().setDrive(1.25f); // hard clip just above the tanh ceiling
            });
            st.prepare(kSr, 256, q);
            auto x = sine(hz, 0.5f, 8192 + kN);
            st.process(x.data(), x.size());
            const double e = oddHarmonicPower(x, 8192, kN, kBin);
            INFO("passes " << passes << ": odd harmonics " << 10.0 * std::log10(e) << " dBFS");
            CHECK(e > previous);
            previous = e;
        }
    }
}

TEST_CASE("one oversampling pair per group whatever the number of passes", "[reprocess]") {
    for (int passes = 1; passes <= 5; ++passes) {
        INFO("passes " << passes);
        NonlinearStage<Reprocess<SubChain<Probe>>> st;
        st.stage<0>().setPasses(passes);
        st.prepare(kSr, 64, RenderQuality::Live);
        std::vector<float> x(64, 0.1f);
        st.process(x.data(), x.size());
        int seen = 0;
        st.stage<0>().forEachPass([&](SubChain<Probe>& p) {
            const auto& probe = p.stage<0>();
            if (seen++ >= passes) return;
            CHECK(probe.rate == 4.0 * kSr);       // every pass runs at the oversampled rate
            CHECK(probe.calls == 1);              // once per base-rate block
            CHECK(probe.samples == 64u * 4u);     // the whole upsampled block
        });
        CHECK(st.stage<0>().passes() == passes);
        CHECK(st.oversampler().factor() == 4);
    }
    // Latency grows only by the ADAA half samples of the extra passes (no extra filter pair).
    auto latency = [](int passes) {
        NonlinearStage<Reprocess<SubChain<ShaperStage<shape::Tanh>>>> st;
        st.stage<0>().setPasses(passes);
        st.prepare(kSr, 64, RenderQuality::Live); // ADAA1: half a high-rate sample per shaper
        return st.latencyExact();
    };
    for (int passes = 2; passes <= 5; ++passes)
        CHECK(std::abs(latency(passes) - latency(1) - 0.5 * (passes - 1) / 4.0) < 1e-9);
    // Absolute (PR #9 re-review: on MSVC 19.44 a nested detection made SubChain report no ADAA delay
    // at all): one pass in a SubChain declares the latency of the same shaper as a direct stage.
    NonlinearStage<ShaperStage<shape::Tanh>> direct;
    direct.prepare(kSr, 64, RenderQuality::Live);
    CHECK(std::abs(latency(1) - direct.latencyExact()) < 1e-12);
    CHECK(direct.latencyExact() > direct.oversampler().latencyExact()); // the ADAA half sample is in it
}

TEST_CASE("each pass keeps its own filter state and sees the oversampled rate", "[reprocess]") {
    // Two passes equal two explicit copies of the sub-chain in one NonlinearStage, sample for sample.
    NonlinearStage<Reprocess<Pass>> rep;
    NonlinearStage<Pass, Pass> two;
    rep.stage<0>().setPasses(2);
    rep.stage<0>().forEachPass([](Pass& p) { p.stage<1>().setDrive(3.0f); });
    two.stage<0>().stage<1>().setDrive(3.0f);
    two.stage<1>().stage<1>().setDrive(3.0f);
    rep.prepare(kSr, 128, RenderQuality::Reference);
    two.prepare(kSr, 128, RenderQuality::Reference);
    auto a = sine(220.0, 0.8f, 4096);
    auto b = a;
    rep.process(a.data(), a.size());
    two.process(b.data(), b.size());
    CHECK(a == b);
    int prepared = 0;
    rep.stage<0>().forEachPass([&](Pass& p) {
        if (prepared++ < 2) CHECK(p.stage<0>().rate == 8.0 * kSr);
    });
}

TEST_CASE("passes clamp to 1..5", "[reprocess]") {
    Reprocess<SubChain<Probe>> r;
    r.setPasses(0);
    CHECK(r.passes() == 1);
    r.setPasses(9);
    CHECK(r.passes() == 5);
    CHECK(Reprocess<SubChain<Probe>>::kMaxPasses == 5);
}
