// Oversampler: half-band designs, image and alias rejection, latency, delay trimming,
// reconstruction, block-size independence, decaying tails. BRIEF 6.2, DECISIONS D-015.
// Precondition of the Oversampler: the caller holds FTZ/DAZ (ScopedNoDenormals), so every test
// that runs audio through it holds one.
#include "dsp/Denormals.h"
#include "dsp/Oversampler.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kSr = 48000.0;
constexpr double kPi = std::numbers::pi;
constexpr int kFactors[] = {2, 4, 8, 16};
// Live IIR stopband design targets per factor (D-015): 2x 80 dB, 4x 64 dB (latency capped at
// 3 samples), 8x 80 dB, 16x 96 dB. The reference FIR must reach 100 dB everywhere.
constexpr double kIirMinStopDb[] = {80.0, 64.0, 80.0, 96.0};
constexpr double kFirMinStopDb = 100.0;

double fir_amplitude(std::span<const float> side, double w) {
    // Zero-phase amplitude of the half-band: 1/2 + sum_t h[2t] cos(w (2t - c)), c = 2M - 1.
    const double c = static_cast<double>(side.size()) - 1.0;
    double a = 0.5;
    for (std::size_t t = 0; t < side.size(); ++t) a += side[t] * std::cos(w * (2.0 * static_cast<double>(t) - c));
    return std::abs(a);
}

std::complex<double> allpassPath(std::span<const float> coefs, std::size_t first, std::complex<double> zInv2) {
    std::complex<double> h(1.0, 0.0);
    for (std::size_t i = first; i < coefs.size(); i += 2) {
        const double a = coefs[i];
        h *= (a + zInv2) / (1.0 + a * zInv2);
    }
    return h;
}

double iir_magnitude(std::span<const float> coefs, double w) {
    const std::complex<double> zInv = std::polar(1.0, -w);
    return std::abs(0.5 * (allpassPath(coefs, 0, zInv * zInv) + zInv * allpassPath(coefs, 1, zInv * zInv)));
}

struct Spec {
    double fsHigh, fPass, fStop;
};
Spec stageSpec(int stage) {
    const double fsHigh = kSr * std::pow(2.0, stage);
    const double fStop = fsHigh / 2.0 - 20000.0;
    return {fsHigh, fsHigh / 2.0 - fStop, fStop};
}

template <typename MagFn>
void measureStage(int stage, MagFn mag, double& stopDb, double& rippleDb) {
    const Spec s = stageSpec(stage);
    double worstStop = 0.0, pMax = 0.0, pMin = 1e9;
    for (int i = 0; i <= 20000; ++i) {
        const double f = s.fStop + (s.fsHigh / 2.0 - s.fStop) * i / 20000.0;
        worstStop = std::max(worstStop, mag(2.0 * kPi * f / s.fsHigh));
    }
    for (int i = 0; i <= 4000; ++i) {
        const double m = mag(2.0 * kPi * s.fPass * i / 4000.0 / s.fsHigh);
        pMax = std::max(pMax, m);
        pMin = std::min(pMin, m);
    }
    stopDb = -20.0 * std::log10(worstStop);
    rippleDb = 20.0 * std::log10(pMax / pMin);
}

std::vector<float> sineAtBin(std::size_t bin, std::size_t frame, std::size_t len, float amp = 1.0f) {
    std::vector<float> x(len);
    for (std::size_t i = 0; i < len; ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * kPi * static_cast<double>(bin) * static_cast<double>(i % frame) /
                                                 static_cast<double>(frame)));
    return x;
}

/// Runs x through up then down (identity in between) in blocks, returns the base-rate output.
std::vector<float> roundTrip(Oversampler& os, const std::vector<float>& x, std::size_t block) {
    std::vector<float> y(x.size());
    for (std::size_t i = 0; i < x.size(); i += block) {
        const std::size_t n = std::min(block, x.size() - i);
        (void)os.upsample(x.data() + i, n);
        os.downsample(y.data() + i, n);
    }
    return y;
}

const char* name(OversamplingFilter f) { return f == OversamplingFilter::LiveIir ? "IIR" : "FIR"; }

} // namespace

TEST_CASE("FIR half-band stages reach 100 dB stopband with negligible ripple", "[oversampler][fir]") {
    for (int stage = 1; stage <= Oversampler::kMaxStages; ++stage) {
        const auto side = Oversampler::firStageTaps(stage);
        double stopDb = 0.0, rippleDb = 0.0;
        measureStage(stage, [&](double w) { return fir_amplitude(side, w); }, stopDb, rippleDb);
        INFO("FIR stage " << stage << ": stopband " << stopDb << " dB, ripple " << rippleDb << " dB");
        CHECK(stopDb >= kFirMinStopDb);
        CHECK(rippleDb < 0.001);
        // Exact half-band structure: centre delay 2M - 1 is odd, so the round trip is linear phase.
        CHECK(side.size() % 2 == 0);
    }
}

TEST_CASE("IIR half-band stages meet their per-factor stopband targets", "[oversampler][iir]") {
    for (int fi = 0; fi < 4; ++fi) {
        const int factor = kFactors[fi];
        for (int stage = 1; (1 << stage) <= factor; ++stage) {
            const auto coefs = Oversampler::iirStageCoefs(factor, stage);
            REQUIRE(!coefs.empty());
            double stopDb = 0.0, rippleDb = 0.0;
            measureStage(stage, [&](double w) { return iir_magnitude(coefs, w); }, stopDb, rippleDb);
            INFO("IIR " << factor << "x stage " << stage << ": stopband " << stopDb << " dB, ripple " << rippleDb);
            CHECK(stopDb >= kIirMinStopDb[fi]);
            CHECK(rippleDb < 0.001);
        }
    }
}

TEST_CASE("upsampling images and downsampling aliases are rejected", "[oversampler]") {
    const ScopedNoDenormals ftz;
    const std::size_t frame = 4096, warm = 4096;
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        for (int fi = 0; fi < 4; ++fi) {
            const int factor = kFactors[fi];
            const double limit = filter == OversamplingFilter::ReferenceFir ? -kFirMinStopDb : -kIirMinStopDb[fi];
            INFO(name(filter) << " " << factor << "x");

            // Images: a 0 dBFS 15 kHz tone upsampled must contain nothing but itself.
            {
                Oversampler os;
                os.prepare(kSr, static_cast<int>(frame), factor, filter);
                const std::size_t bin = 1281; // 15.01 kHz, odd
                auto x = sineAtBin(bin, frame, warm + frame);
                std::vector<float> hi;
                for (std::size_t i = 0; i < x.size(); i += frame) {
                    const auto s = os.upsample(x.data() + i, frame);
                    hi.assign(s.begin(), s.end()); // keeps the last frame (steady state)
                }
                const auto p = km::test::coherentPowerDbfsLinear(hi.data(), hi.size());
                double image = 0.0;
                for (std::size_t k = 1; k < p.size(); ++k)
                    if (k != bin) image = std::max(image, p[k]);
                CHECK(p[bin] == Approx(1.0).margin(1e-3));
                CHECK(10.0 * std::log10(image + 1e-30) < limit);
            }
            // Aliases: for every stage, a top-rate tone that this stage would fold onto 5 kHz.
            for (int stage = 1; (1 << stage) <= factor; ++stage) {
                Oversampler os;
                os.prepare(kSr, static_cast<int>(frame), factor, filter);
                const double fTone = kSr * std::pow(2.0, stage - 1) - 5000.0;
                const std::size_t topFrame = frame * static_cast<std::size_t>(factor);
                const auto bin = static_cast<std::size_t>(std::lround(fTone / (kSr / frame)));
                const auto tone = sineAtBin(bin, topFrame, topFrame);
                std::vector<float> y(frame);
                for (int rep = 0; rep < 2; ++rep) {
                    std::vector<float> dummy(frame, 0.0f);
                    auto s = os.upsample(dummy.data(), frame);
                    std::copy(tone.begin(), tone.end(), s.begin());
                    os.downsample(y.data(), frame);
                }
                INFO("alias stage " << stage << " tone " << fTone);
                CHECK(km::test::levelDbfs(y.data(), y.size()) < limit);
            }
        }
    }
}

TEST_CASE("FIR round trip delay is an exact integer and the impulse lands on it", "[oversampler][fir]") {
    const ScopedNoDenormals ftz;
    for (int factor : {1, 2, 4, 8, 16}) {
        for (int inner : {0, 1, 3}) {
            Oversampler os;
            os.prepare(kSr, 256, factor, OversamplingFilter::ReferenceFir, inner);
            const int latency = os.latencySamples();
            const auto L = static_cast<std::size_t>(latency);
            INFO("factor " << factor << " inner delay " << inner << " latency " << latency);
            CHECK(os.latencyExact() == static_cast<double>(latency));

            std::vector<float> x(256, 0.0f), y(256, 0.0f);
            const std::size_t at = 10;
            x[at] = 1.0f;
            std::vector<float> line(static_cast<std::size_t>(inner) + 1, 0.0f);
            auto hi = os.upsample(x.data(), x.size());
            for (auto& v : hi) { // simulate inner processing that adds `inner` top-rate samples of delay
                line.insert(line.begin(), v);
                v = line[static_cast<std::size_t>(inner)];
                line.pop_back();
            }
            os.downsample(y.data(), y.size());

            const auto peak = static_cast<std::size_t>(std::max_element(y.begin(), y.end(), [](float a, float b) {
                                                           return std::abs(a) < std::abs(b);
                                                       }) - y.begin());
            CHECK(peak == at + L);
            if (factor == 1) {
                CHECK(y[at + L] == 1.0f);
            } else {
                // Linear phase: the response is symmetric about the integer delay.
                for (std::size_t j = 1; j < 40 && at + L + j < y.size() && j <= at + L; ++j)
                    CHECK(y[at + L + j] == Approx(y[at + L - j]).margin(1e-6));
                CHECK(y[at + L] > 0.8f); // band-limited impulse (flat to 20 kHz)
            }
        }
    }
}

TEST_CASE("trimmed FIR round trip of a 1 kHz sine has its cross-correlation peak at lag 0", "[oversampler][fir]") {
    const ScopedNoDenormals ftz;
    const std::size_t len = 4800;
    std::vector<float> x(len);
    for (std::size_t i = 0; i < len; ++i) x[i] = static_cast<float>(std::sin(2.0 * kPi * 1000.0 * double(i) / kSr));
    for (int factor : kFactors) {
        Oversampler os;
        os.prepare(kSr, 480, factor, OversamplingFilter::ReferenceFir);
        const auto y = roundTrip(os, x, 480);
        const auto L = static_cast<std::size_t>(os.latencySamples());
        // Cross-correlate the trimmed output y[n + L] with x[n] over lags -20..20 (one period is 48).
        int best = 99;
        double bestC = -1e300;
        for (int lag = -20; lag <= 20; ++lag) {
            double c = 0.0;
            for (std::size_t n = 200; n + 200 < len - L; ++n)
                c += double(x[n]) * double(y[static_cast<std::size_t>(static_cast<long long>(n + L) + lag)]);
            if (c > bestC) {
                bestC = c;
                best = lag;
            }
        }
        INFO("FIR " << factor << "x");
        CHECK(best == 0);
    }
}

TEST_CASE("FIR up then down reconstructs a band-limited signal sample-exactly after trimming", "[oversampler][fir]") {
    const ScopedNoDenormals ftz;
    const std::size_t len = 8192;
    std::vector<float> x(len);
    const double freqs[] = {43.0, 100.0, 1000.0, 5000.0, 12000.0, 18000.0};
    for (std::size_t i = 0; i < len; ++i) {
        double s = 0.0;
        for (double f : freqs) s += 0.16 * std::sin(2.0 * kPi * f * static_cast<double>(i) / kSr + f);
        x[i] = static_cast<float>(s);
    }
    for (int factor : kFactors) {
        Oversampler os;
        os.prepare(kSr, 512, factor, OversamplingFilter::ReferenceFir);
        const auto y = roundTrip(os, x, 512);
        const auto L = static_cast<std::size_t>(os.latencySamples());
        double err = 0.0;
        for (std::size_t i = 1024; i < len; ++i) err = std::max(err, std::abs(double(y[i]) - double(x[i - L])));
        INFO("FIR " << factor << "x max reconstruction error " << err);
        CHECK(err < 1e-4); // below -80 dBFS
    }
}

TEST_CASE("IIR up then down keeps tone levels and reports its latency", "[oversampler][iir]") {
    const ScopedNoDenormals ftz;
    for (int factor : kFactors) {
        Oversampler os;
        os.prepare(kSr, 1024, factor, OversamplingFilter::LiveIir);
        INFO("IIR " << factor << "x latency " << os.latencyExact());
        // Passband gain: 100 Hz to 18 kHz within 0.01 dB.
        for (std::size_t bin : {9u, 85u, 427u, 1281u, 1537u}) {
            os.reset();
            const std::size_t frame = 4096;
            const auto x = sineAtBin(bin, frame, 3 * frame);
            const auto y = roundTrip(os, x, 1024);
            const double gainDb = km::test::levelDbfs(y.data() + 2 * frame, frame);
            CHECK(std::abs(gainDb) < 0.01);
        }
        // Latency = round-trip group delay at low frequency (50 Hz phase delay).
        {
            os.reset();
            const double f = 50.0;
            const std::size_t len = 48000; // 1 s, exactly 50 periods
            std::vector<float> x(len);
            for (std::size_t i = 0; i < len; ++i) x[i] = static_cast<float>(std::sin(2.0 * kPi * f * double(i) / kSr));
            const auto y = roundTrip(os, x, 1024);
            std::complex<double> cx = 0.0, cy = 0.0;
            for (std::size_t i = 9600; i < len; ++i) {
                const auto e = std::polar(1.0, -2.0 * kPi * f * double(i) / kSr);
                cx += double(x[i]) * e;
                cy += double(y[i]) * e;
            }
            const double delay = -std::arg(cy / cx) / (2.0 * kPi * f) * kSr;
            CHECK(delay == Approx(os.latencyExact()).margin(0.02));
        }
        CHECK(os.latencySamples() == static_cast<int>(std::lround(os.latencyExact())));
        if (factor <= 4) { // BRIEF 6.2 target for the live renderer: 1 to 3 samples
            CHECK(os.latencyExact() >= 1.0);
            CHECK(os.latencyExact() <= 3.0);
        }
    }
}

TEST_CASE("IIR round trip has no pre-ringing", "[oversampler][iir]") {
    const ScopedNoDenormals ftz;
    for (int factor : kFactors) {
        Oversampler os;
        os.prepare(kSr, 64, factor, OversamplingFilter::LiveIir);
        std::vector<float> x(64, 0.0f), y(64);
        x[0] = 1.0f;
        (void)os.upsample(x.data(), x.size());
        os.downsample(y.data(), y.size());
        const auto peak = static_cast<std::size_t>(std::max_element(y.begin(), y.end()) - y.begin());
        INFO("IIR " << factor << "x impulse peak at " << peak);
        CHECK(peak <= 6);
        // Minimum phase: before the peak the response rises monotonically, it never rings.
        for (std::size_t i = 0; i < peak; ++i) {
            CHECK(y[i] >= -1e-6f);
            CHECK(y[i + 1] >= y[i]);
        }
    }
}

TEST_CASE("IIR round trip is causal: exact zeros before an impulse off the block edge", "[oversampler][iir]") {
    // P1-DSP-016B: "zero output before the input impulse" needs earlier output samples to inspect.
    // The impulse sits at index 101, processed in 48-sample blocks, so it lands 5 samples into
    // the third block (not on a block boundary). Before the peak the response is strictly
    // non-negative (no tolerance) and non-decreasing.
    const ScopedNoDenormals ftz;
    constexpr std::size_t kImpulse = 101, kBlock = 48, kLen = 256;
    static_assert(kImpulse % kBlock != 0);
    for (int factor : kFactors) {
        Oversampler os;
        os.prepare(kSr, static_cast<int>(kBlock), factor, OversamplingFilter::LiveIir);
        std::vector<float> x(kLen, 0.0f);
        x[kImpulse] = 1.0f;
        const auto y = roundTrip(os, x, kBlock);
        INFO("IIR " << factor << "x");
        for (std::size_t i = 0; i < kImpulse; ++i) {
            INFO("sample " << i << " before the impulse: " << y[i]);
            CHECK(y[i] == 0.0f);
        }
        const auto peak = static_cast<std::size_t>(std::max_element(y.begin(), y.end()) - y.begin());
        INFO("peak at " << peak);
        REQUIRE(peak >= kImpulse);
        CHECK(peak - kImpulse <= 6);
        for (std::size_t i = kImpulse; i < peak; ++i) {
            INFO("sample " << i << ": " << y[i] << " then " << y[i + 1]);
            CHECK(y[i] >= 0.0f);
            CHECK(y[i + 1] >= y[i]);
        }
    }
}

TEST_CASE("Oversampler::process equals upsample, callable, downsample", "[oversampler]") {
    // P1-DSP-001: the high-rate host form of process() is the two-call form, chunked by maxBlock.
    // Bit-identical output for both filter families at 2x, 4x and 8x and for block sizes below,
    // equal to and above maxBlock (256).
    const ScopedNoDenormals ftz;
    constexpr int kMaxBlock = 256;
    auto shaper = [](std::span<float> hi) {
        for (float& v : hi) v = static_cast<float>(std::tanh(3.0 * static_cast<double>(v)));
    };
    std::vector<float> x(4000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.9f * static_cast<float>(std::sin(2.0 * kPi * 997.0 * static_cast<double>(i) / kSr)) +
               0.1f * static_cast<float>(std::sin(2.0 * kPi * 13001.0 * static_cast<double>(i) / kSr));
    for (OversamplingFilter filter : {OversamplingFilter::LiveIir, OversamplingFilter::ReferenceFir}) {
        for (int factor : {2, 4, 8}) {
            for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
                Oversampler a, b;
                a.prepare(kSr, kMaxBlock, factor, filter);
                b.prepare(kSr, kMaxBlock, factor, filter);
                std::vector<float> ya = x, yb = x;
                std::size_t calls = 0;
                for (std::size_t i = 0; i < x.size(); i += block) {
                    const std::size_t n = std::min(block, x.size() - i);
                    a.process(ya.data() + i, n, [&](std::span<float> hi) noexcept {
                        CHECK(hi.size() <= static_cast<std::size_t>(kMaxBlock * factor));
                        ++calls;
                        shaper(hi);
                    });
                    // Reference: the documented two-call form, which needs n <= maxBlock.
                    for (std::size_t j = 0; j < n; j += kMaxBlock) {
                        const std::size_t m = std::min<std::size_t>(kMaxBlock, n - j);
                        auto hi = b.upsample(yb.data() + i + j, m);
                        shaper(hi);
                        b.downsample(yb.data() + i + j, m);
                    }
                }
                INFO(name(filter) << " " << factor << "x, block " << block);
                CHECK(calls == b.upsampleCalls());
                CHECK(a.upsampleCalls() == b.upsampleCalls());
                CHECK(a.downsampleCalls() == b.downsampleCalls());
                std::size_t mismatches = 0;
                for (std::size_t i = 0; i < x.size(); ++i)
                    if (std::bit_cast<std::uint32_t>(ya[i]) != std::bit_cast<std::uint32_t>(yb[i])) ++mismatches;
                CHECK(mismatches == 0);
            }
        }
    }
}

TEST_CASE("Oversampler::process and the block-interface defaults", "[oversampler]") {
    // prepare(sampleRate, maxBlock) alone selects the BRIEF 6.2 default: live IIR at 4x.
    Oversampler os;
    os.prepare(kSr, 64);
    CHECK(os.factor() == 4);
    CHECK(os.filter() == OversamplingFilter::LiveIir);
}

TEST_CASE("oversampler output is independent of block size and stays finite", "[oversampler]") {
    const ScopedNoDenormals ftz;
    std::vector<float> x(4133);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(0.9 * std::sin(0.05 * double(i)) + 0.1 * std::sin(1.7 * double(i)));
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        for (int factor : {1, 2, 4, 8, 16}) {
            INFO(name(filter) << " " << factor << "x");
            Oversampler ref;
            ref.prepare(kSr, 1031, factor, filter);
            const auto yRef = roundTrip(ref, x, 1031);
            for (std::size_t block : {1u, 17u, 64u}) {
                Oversampler os;
                os.prepare(kSr, 1031, factor, filter);
                CHECK(roundTrip(os, x, block) == yRef);
            }
            // reset() restores the initial state exactly.
            ref.reset();
            CHECK(roundTrip(ref, x, 1031) == yRef);
        }
    }
}

TEST_CASE("oversampler survives extreme input and works at 44.1 to 192 kHz", "[oversampler]") {
    const ScopedNoDenormals ftz;
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
            Oversampler os;
            os.prepare(sr, 64, 8, filter);
            std::vector<float> x = {1e6f, -1e6f, 0.0f, 1e-30f, -1e-38f, 3.0f, -3.0f, 0.0f};
            x.resize(64, 0.0f);
            const auto y = roundTrip(os, x, 64);
            CHECK(km::test::allFinite(y));
            std::vector<float> silence(4096, 0.0f);
            const auto tail = roundTrip(os, silence, 64);
            CHECK(km::test::allFinite(tail));
            CHECK(std::abs(tail.back()) < 1e-3f); // decays after the burst
            // Latency in base-rate samples does not depend on the sample rate (normalised designs).
            Oversampler o48;
            o48.prepare(48000.0, 64, 8, filter);
            CHECK(os.latencyExact() == Approx(o48.latencyExact()));
        }
    }
}

TEST_CASE("factor 1 is an exact pass-through", "[oversampler]") {
    const ScopedNoDenormals ftz;
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        Oversampler os;
        os.prepare(kSr, 32, 1, filter);
        CHECK(os.latencySamples() == 0);
        std::vector<float> x(32);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(i) * 0.01f - 0.1f;
        auto hi = os.upsample(x.data(), x.size());
        CHECK(hi.size() == x.size());
        std::vector<float> y(32);
        os.downsample(y.data(), y.size());
        CHECK(y == x);
    }
}

TEST_CASE("IIR tails after a burst reach exact zero and never output a subnormal", "[oversampler][iir][denormal]") {
    // The allpass sections are recursive: without FTZ/DAZ their state decays into subnormals and
    // stays there (a limit cycle near 1e-45 at 20x to 30x the CPU). Under the stated precondition
    // the tail must flush to exact zeros at both rates.
    const ScopedNoDenormals ftz;
    const std::size_t block = 64, burst = 12000, silence = 96000; // 0.25 s of 60 Hz, then 2 s
    for (int factor : {2, 4, 8, 16}) {
        INFO("IIR " << factor << "x");
        Oversampler os;
        os.prepare(kSr, static_cast<int>(block), factor, OversamplingFilter::LiveIir);
        std::vector<float> x(burst + silence, 0.0f), y(x.size(), 0.0f);
        for (std::size_t i = 0; i < burst; ++i) x[i] = static_cast<float>(0.8 * std::sin(2.0 * kPi * 60.0 * double(i) / kSr));
        std::size_t subnormal = 0, highNonZero = 0;
        for (std::size_t i = 0; i < x.size(); i += block) {
            const std::size_t n = std::min(block, x.size() - i);
            auto hi = os.upsample(x.data() + i, n);
            for (float v : hi) {
                if (std::fpclassify(v) == FP_SUBNORMAL) ++subnormal;
                if (i + n == x.size() && v != 0.0f) ++highNonZero;
            }
            os.downsample(y.data() + i, n);
        }
        for (float v : y)
            if (std::fpclassify(v) == FP_SUBNORMAL) ++subnormal;
        std::size_t lastNonZero = 0;
        for (std::size_t i = 0; i < y.size(); ++i)
            if (y[i] != 0.0f) lastNonZero = i;
        INFO("last non-zero output sample " << lastNonZero << " of " << y.size());
        CHECK(subnormal == 0);
        CHECK(highNonZero == 0);          // the up-sampler state has flushed too
        CHECK(lastNonZero + 48000 < y.size()); // exact zeros for (at least) the last second
    }
}

TEST_CASE("Oversampler::process holds FTZ/DAZ itself and restores the caller's mode", "[oversampler][iir][denormal]") {
    // process() is an audio-path entry point: unlike bare upsample()/downsample() it must not rely
    // on the caller's ScopedNoDenormals (realtime-safety checklist).
#if KM_HAS_SSE_CSR
    struct DenormalsAllowed {
        unsigned int previous = _mm_getcsr();
        DenormalsAllowed() noexcept { _mm_setcsr(previous & ~0x8040u); }
        ~DenormalsAllowed() noexcept { _mm_setcsr(previous); }
    } allow;
#endif
    const std::size_t block = 64, burst = 12000, silence = 96000; // 0.25 s of 60 Hz, then 2 s
    for (int factor : {2, 4, 8, 16}) {
        INFO("IIR " << factor << "x");
        Oversampler os;
        os.prepare(kSr, static_cast<int>(block), factor, OversamplingFilter::LiveIir);
        std::vector<float> y(burst + silence, 0.0f);
        for (std::size_t i = 0; i < burst; ++i) y[i] = static_cast<float>(0.8 * std::sin(2.0 * kPi * 60.0 * double(i) / kSr));
        std::size_t subnormal = 0, callsWithoutFtz = 0;
        for (std::size_t i = 0; i < y.size(); i += block) {
            os.process(y.data() + i, std::min(block, y.size() - i), [&](std::span<float> hi) noexcept {
#if KM_HAS_SSE_CSR
                if ((_mm_getcsr() & 0x8040u) != 0x8040u) ++callsWithoutFtz;
#endif
                for (float v : hi)
                    if (std::fpclassify(v) == FP_SUBNORMAL) ++subnormal;
            });
        }
        std::size_t lastNonZero = 0;
        for (std::size_t i = 0; i < y.size(); ++i) {
            if (std::fpclassify(y[i]) == FP_SUBNORMAL) ++subnormal;
            if (y[i] != 0.0f) lastNonZero = i;
        }
        INFO("last non-zero output sample " << lastNonZero << " of " << y.size());
        CHECK(callsWithoutFtz == 0);
        CHECK(subnormal == 0);
        CHECK(lastNonZero + 48000 < y.size()); // exact zeros for (at least) the last second
#if KM_HAS_SSE_CSR
        CHECK((_mm_getcsr() & 0x8040u) == 0u); // the caller's mode is back
#endif
    }
}
