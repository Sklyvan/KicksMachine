// NonlinearStage: a chain of memoryless shapers (and linear blocks) inside ONE up/down pair.
// BRIEF 6.2 grouping rule.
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

template <typename Stage>
std::vector<float> runBlocks(Stage& st, std::vector<float> x, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) st.process(x.data() + i, std::min(block, x.size() - i));
    return x;
}

} // namespace

TEST_CASE("NonlinearStage runs the whole chain inside one up/down pair", "[nonlinear-stage]") {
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
    CHECK(km::test::peakAbs(x) < 1.5f); // clipper output plus FIR overshoot
}
