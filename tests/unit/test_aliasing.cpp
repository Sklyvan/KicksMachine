// Aliasing gate (BRIEF 6.2, skill adaa-and-oversampling-rules): a 0 dBFS sine swept from 1 kHz
// to 20 kHz at 48 kHz through each memoryless shaper inside a NonlinearStage. Aliased
// (non-harmonic) energy in the audio band must stay below -80 dBFS with the reference settings
// (FIR 8x + ADAA2) and below -60 dBFS with the live settings (IIR 4x + ADAA1).
//
// Method (DECISIONS D-017): stepped sweep, 27 sixth-octave tones, each on an odd bin of a
// 16384-point frame (coherent sampling, rectangular window, no leakage), analysed after 8192
// samples of settling. Every bin up to 20 kHz that is not a harmonic bin counts as aliasing.
// "drive" is the shaper pre-gain: 1 is the literal 0 dBFS case, 4 (+12 dB) drives every shaper
// hard into its nonlinearity (at drive 1 the hard clipper barely touches its threshold).
#include "dsp/NonlinearStage.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 8192;
constexpr std::size_t kBlock = 4096;

struct Settings {
    const char* name;
    int factor;
    OversamplingFilter filter;
    AdaaOrder order;
};
constexpr Settings kReference{"reference FIR 8x + ADAA2", 8, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
constexpr Settings kLive{"live IIR 4x + ADAA1", 4, OversamplingFilter::LiveIir, AdaaOrder::First};
constexpr Settings kLiveHq{"live HQ IIR 8x + ADAA1", 8, OversamplingFilter::LiveIir, AdaaOrder::First};

/// Runs the sweep and, if limitDbfs is finite, checks every tone; returns the worst aliased energy in dBFS.
template <typename Fn>
double sweep(const char* shaperName, const Settings& s, float drive, double limitDbfs = HUGE_VAL) {
    NonlinearStage<ShaperStage<Fn>> chain;
    chain.template stage<0>().setDrive(drive);
    chain.setAdaaOrder(s.order);
    chain.prepare(kSr, static_cast<int>(kBlock), s.factor, s.filter);

    double worst = -400.0;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(shaperName << ", " << s.name << ", drive " << drive << ", tone " << hz << " Hz: "
                        << a << " dBFS aliased");
        if (std::isfinite(limitDbfs)) CHECK(a < limitDbfs);
        worst = std::max(worst, a);
    }
    return worst;
}

template <typename Fn>
void gate(const char* shaperName) {
    const double refUnity = sweep<Fn>(shaperName, kReference, 1.0f, -80.0);
    const double refDriven = sweep<Fn>(shaperName, kReference, 4.0f, -80.0);
    const double liveUnity = sweep<Fn>(shaperName, kLive, 1.0f, -60.0);
    const double liveHqDriven = sweep<Fn>(shaperName, kLiveHq, 4.0f, -60.0);
    // Worst cases, visible with `km_tests "[sweep]" -s`.
    CHECK(refUnity < -80.0);
    CHECK(refDriven < -80.0);
    CHECK(liveUnity < -60.0);
    CHECK(liveHqDriven < -60.0);
}

} // namespace

TEST_CASE("aliasing sweep: hard clip", "[aliasing][sweep]") { gate<shape::HardClip>("HardClip"); }
TEST_CASE("aliasing sweep: tanh", "[aliasing][sweep]") { gate<shape::Tanh>("Tanh"); }
TEST_CASE("aliasing sweep: cubic", "[aliasing][sweep]") { gate<shape::Cubic>("Cubic"); }
TEST_CASE("aliasing sweep: sine fold", "[aliasing][sweep]") { gate<shape::SineFold>("SineFold"); }

TEST_CASE("aliasing harness detects a naive clipper and passes an ADAA2 + 4x clipper", "[aliasing][sweep]") {
    // Harness sanity: a hard clipper at +12 dB drive with neither oversampling nor ADAA aliases badly.
    const Settings naive{"naive 1x", 1, OversamplingFilter::ReferenceFir, AdaaOrder::None};
    const double naiveWorst = sweep<shape::HardClip>("HardClip", naive, 4.0f);
    CHECK(naiveWorst > -40.0);
    // ADAA2 + FIR 4x soft clipper at 0 dBFS (reference mode). At +12 dB drive 4x reaches only
    // -66 dBFS on the hard clipper, which is why the reference renderer runs at 8x (D-017).
    const Settings ref4x{"reference FIR 4x + ADAA2", 4, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
    const double adaaWorst = sweep<shape::Tanh>("Tanh", ref4x, 1.0f, -80.0);
    CHECK(adaaWorst < -80.0);
}

TEST_CASE("ADAA2 improves the reference sweep over ADAA1", "[aliasing][sweep][adaa2]") {
    // Feature P1-DSP-013: at least 6 dB better for the clipping shapers, measured at +12 dB drive
    // with the reference oversampler (at unity drive both are near the numerical floor).
    const Settings refAdaa1{"reference FIR 8x + ADAA1", 8, OversamplingFilter::ReferenceFir, AdaaOrder::First};
    auto improvement = [&](auto shaper, const char* name) {
        using Fn = decltype(shaper);
        const double a1 = sweep<Fn>(name, refAdaa1, 4.0f);
        const double a2 = sweep<Fn>(name, kReference, 4.0f);
        INFO(name << ": ADAA1 " << a1 << " dBFS, ADAA2 " << a2 << " dBFS");
        return a1 - a2;
    };
    CHECK(improvement(shape::HardClip{}, "HardClip") >= 6.0);
    CHECK(improvement(shape::Tanh{}, "Tanh") >= 6.0);
    CHECK(improvement(shape::Cubic{}, "Cubic") >= 6.0);
    // The sine fold is band-limited enough that both orders sit at the filter floor (about
    // -109 dBFS): ADAA2 must not be worse and both must stay far below the gate.
    const double f1 = sweep<shape::SineFold>("SineFold", refAdaa1, 4.0f);
    const double f2 = sweep<shape::SineFold>("SineFold", kReference, 4.0f);
    INFO("SineFold: ADAA1 " << f1 << " dBFS, ADAA2 " << f2 << " dBFS");
    CHECK(f2 <= f1 + 1.0);
    CHECK(f2 < -100.0);
}
