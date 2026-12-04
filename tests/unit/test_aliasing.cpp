// Aliasing gate (BRIEF 6.2, skill adaa-and-oversampling-rules): a 0 dBFS sine swept from 1 kHz
// to 20 kHz at 48 kHz through each memoryless shaper inside a NonlinearStage. Aliased
// (non-harmonic) energy in the audio band must stay below -80 dBFS with the reference settings
// (FIR 8x + ADAA2) and below -60 dBFS with the live settings (IIR 4x + ADAA1, IIR 8x where the
// D-018 rule selects live HQ; D-089 counts each shaper's small-signal gain toward that rule).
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
#include <cstdio>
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

/// Runs the sweep through a prepared chain and, if limitDbfs is finite, checks every tone; returns
/// the worst aliased energy in dBFS. perTone, if given, receives every tone's aliased energy.
template <typename Chain>
double sweepChain(Chain& chain, const char* shaperName, const char* settingsName, float drive,
                  double limitDbfs = HUGE_VAL, std::vector<double>* perTone = nullptr) {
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
        INFO(shaperName << ", " << settingsName << ", drive " << drive << ", tone " << hz << " Hz: "
                        << a << " dBFS aliased");
        if (std::isfinite(limitDbfs)) CHECK(a < limitDbfs);
        if (perTone) perTone->push_back(a);
        worst = std::max(worst, a);
    }
    return worst;
}

/// One shaper Fn at pre-gain `drive` in a NonlinearStage with settings s (see sweepChain).
template <typename Fn>
double sweep(const char* shaperName, const Settings& s, float drive, double limitDbfs = HUGE_VAL,
             std::vector<double>* perTone = nullptr) {
    NonlinearStage<ShaperStage<Fn>> chain;
    chain.template stage<0>().setDrive(drive);
    chain.setAdaaOrder(s.order);
    chain.prepare(kSr, static_cast<int>(kBlock), s.factor, s.filter);
    return sweepChain(chain, shaperName, s.name, drive, limitDbfs, perTone);
}

/// The live settings the renderer runs for a render quality (Live or LiveHq).
Settings liveSettings(RenderQuality q) {
    return q == RenderQuality::LiveHq ? kLiveHq : kLive;
}

template <typename Fn>
void gate(const char* shaperName) {
    const double refUnity = sweep<Fn>(shaperName, kReference, 1.0f, -80.0);
    const double refDriven = sweep<Fn>(shaperName, kReference, 4.0f, -80.0);
    // Live: the quality the D-018 rule picks at each drive, counting the shaper's own small-signal
    // gain (D-089). For the unit-slope shapers (HardClip, Tanh, SineFold) these are the D-017
    // settings: unity at IIR 4x, drive 4 at IIR 8x.
    const double liveUnity = sweep<Fn>(shaperName, liveSettings(liveQualityFor<Fn>(1.0f)), 1.0f, -60.0);
    const double liveDriven = sweep<Fn>(shaperName, liveSettings(liveQualityFor<Fn>(4.0f)), 4.0f, -60.0);
    // Live 4x at the highest drive the rule keeps at 4x: just below the shape's own switch level
    // (D-089, amended in PR #3 review round 5; no clamp to unity, where the hard clipper never
    // clips). HardClip switches at level 1, the others at +3 dB.
    float drive4x = std::nextafter(static_cast<float>(Fn::kLiveHqSwitchLevel / Fn::kSmallSignalGain), 0.0f);
    while (liveQualityFor<Fn>(drive4x) != RenderQuality::Live) drive4x = std::nextafter(drive4x, 0.0f);
    REQUIRE(liveQualityFor<Fn>(std::nextafter(drive4x, 100.0f) * 1.001f) == RenderQuality::LiveHq);
    const double live4x = sweep<Fn>(shaperName, kLive, drive4x, -60.0);
    std::printf("%s: live IIR 4x at drive %.6f (top of its 4x range): %.1f dBFS\n", shaperName,
                static_cast<double>(drive4x), live4x);
    // Worst cases, visible with `km_tests "[sweep]" -s`.
    CHECK(refUnity < -80.0);
    CHECK(refDriven < -80.0);
    CHECK(liveUnity < -60.0);
    CHECK(liveDriven < -60.0);
    CHECK(live4x < -60.0);
}

} // namespace

TEST_CASE("aliasing sweep: hard clip", "[aliasing][sweep]") { gate<shape::HardClip>("HardClip"); }
TEST_CASE("aliasing sweep: tanh", "[aliasing][sweep]") { gate<shape::Tanh>("Tanh"); }
TEST_CASE("aliasing sweep: cubic", "[aliasing][sweep]") {
    gate<shape::Cubic>("Cubic");
    // Cubic's slope 1.5 (+3.5 dB) moves unity drive to IIR 8x under D-089; the D-017 check of the
    // live default IIR 4x at 0 dBFS and unity drive stays.
    CHECK(sweep<shape::Cubic>("Cubic", kLive, 1.0f, -60.0) < -60.0);
}
TEST_CASE("aliasing sweep: sine fold", "[aliasing][sweep]") { gate<shape::SineFold>("SineFold"); }
TEST_CASE("aliasing sweep: overdrive", "[aliasing][sweep]") { gate<shape::Overdrive>("Overdrive"); }

TEST_CASE("aliasing sweep: cascades at the quality liveQuality() returns", "[aliasing][sweep]") {
    // PR #3 review round 4: a group's live quality carries the level through the chain (D-089).
    // Both cascades returned Live under the per-stage maximum and failed the gate at IIR 4x
    // (-53.7 and -61.0 dBFS); at the returned quality they must stay below -60 dBFS. IIR 4x is
    // printed for comparison.
    auto run = [](auto& chain, const char* name) {
        const RenderQuality q = chain.liveQuality();
        REQUIRE(q == RenderQuality::LiveHq);
        const Settings s = liveSettings(q);
        chain.prepare(kSr, static_cast<int>(kBlock), q);
        const double atQuality = sweepChain(chain, name, s.name, 1.0f, -60.0);
        chain.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live);
        const double at4x = sweepChain(chain, name, kLive.name, 1.0f);
        std::printf("%s: %s %.1f dBFS (returned), %s %.1f dBFS\n", name, s.name, atQuality, kLive.name, at4x);
        CHECK(atQuality < -60.0);
    };
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        chain.stage<1>().setDrive(0.35f);
        run(chain, "HardClip x4 -> Overdrive 0.35");
    }
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        run(chain, "HardClip x4 -> Tanh 1");
    }
    // PR #3 review round 5: a hard clipper that clips by 0 to +3 dB stayed at 4x (-51.8 to
    // -59.9 dBFS). Alone, and behind shapers that leave the level just under +3 dB.
    for (float drive : {1.1f, 1.2f, 1.3f, 1.41f}) {
        NonlinearStage<ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(drive);
        char name[48];
        std::snprintf(name, sizeof name, "HardClip %.2f", static_cast<double>(drive));
        run(chain, name);
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setOutputGain(1.85f); // level 1.85 tanh(1) = 1.409
        run(chain, "Tanh 1 x1.85 -> HardClip 1");
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(1.41f);
        chain.stage<0>().setOutputGain(1.59f); // level 1.59 tanh(1.41) = 1.411
        run(chain, "Tanh 1.41 x1.59 -> HardClip 1");
    }
    {
        NonlinearStage<ShaperStage<shape::Cubic>, ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.94f);
        chain.stage<1>().setDrive(1.41f);
        chain.stage<2>().setDrive(0.353f);
        run(chain, "Cubic 0.94 -> HardClip 1.41 -> Overdrive 0.353");
    }
}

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

TEST_CASE("ADAA1 improves the live sweep over the naive shaper", "[aliasing][sweep][adaa1]") {
    // P1-DSP-011, read per D-088 (approved by Joan, 2026-12-03): "ADAA1 aliasing at 1 to 20 kHz
    // 0 dBFS sweep is at least 20 dB below non-ADAA output". Same NonlinearStage and D-017 sweep,
    // drive 4 (+12 dB), the live default IIR 4x, AdaaOrder::First against AdaaOrder::None, worst
    // tone against worst tone. Gated for HardClip, Tanh, Cubic and Overdrive. Not at IIR 8x: there
    // the naive tanh below about 11 kHz already sits at the IIR 8x decimator leakage floor
    // (harmonics above 24 kHz through the 80 dB stage), so worst against worst measures the
    // filter, not ADAA1. Printed only: the sine fold, IIR 8x and the base rate.
    const Settings iir8None{"live IIR 8x, no ADAA", 8, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings iir8First{"live IIR 8x + ADAA1", 8, OversamplingFilter::LiveIir, AdaaOrder::First};
    const Settings iir4None{"live IIR 4x, no ADAA", 4, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings iir4First{"live IIR 4x + ADAA1", 4, OversamplingFilter::LiveIir, AdaaOrder::First};
    const Settings baseNone{"base rate, no ADAA", 1, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings baseFirst{"base rate + ADAA1", 1, OversamplingFilter::LiveIir, AdaaOrder::First};
    constexpr float kDrive = 4.0f;

    auto improvement = [&](auto shaper, const char* name, const Settings& off, const Settings& on) {
        using Fn = decltype(shaper);
        std::vector<double> offTones, onTones;
        const double worstOff = sweep<Fn>(name, off, kDrive, HUGE_VAL, &offTones);
        const double worstOn = sweep<Fn>(name, on, kDrive, HUGE_VAL, &onTones);
        const auto bins = km::test::sweepBins(kSr, kFrame);
        std::printf("%s, %s against %s, drive %.0f: worst %.1f dBFS -> %.1f dBFS, improvement %.1f dB\n", name,
                    on.name, off.name, static_cast<double>(kDrive), worstOff, worstOn, worstOff - worstOn);
        for (std::size_t i = 0; i < onTones.size() && i < bins.size(); ++i)
            std::printf("    %8.1f Hz: %7.1f -> %7.1f dBFS (margin %5.1f dB)\n",
                        static_cast<double>(bins[i]) * kSr / static_cast<double>(kFrame), offTones[i], onTones[i],
                        offTones[i] - onTones[i]);
        return worstOff - worstOn;
    };

    // Gate (IIR 4x, D-088).
    const double hard = improvement(shape::HardClip{}, "HardClip", iir4None, iir4First);
    const double th = improvement(shape::Tanh{}, "Tanh", iir4None, iir4First);
    const double cubic = improvement(shape::Cubic{}, "Cubic", iir4None, iir4First);
    const double od = improvement(shape::Overdrive{}, "Overdrive", iir4None, iir4First);
    INFO("ADAA1 improvement at IIR 4x, drive 4: HardClip " << hard << " dB, Tanh " << th << " dB, Cubic " << cubic
                                                          << " dB, Overdrive " << od << " dB");
    CHECK(hard >= 20.0);
    CHECK(th >= 20.0);
    CHECK(cubic >= 20.0);
    CHECK(od >= 20.0);

    // Printed only (D-088): the sine fold at IIR 4x, and every shaper at IIR 8x and at the base rate.
    (void)improvement(shape::SineFold{}, "SineFold", iir4None, iir4First);
    for (const auto* pair : {&iir8None, &baseNone}) {
        const Settings& on = pair == &iir8None ? iir8First : baseFirst;
        (void)improvement(shape::HardClip{}, "HardClip", *pair, on);
        (void)improvement(shape::Tanh{}, "Tanh", *pair, on);
        (void)improvement(shape::Cubic{}, "Cubic", *pair, on);
        (void)improvement(shape::Overdrive{}, "Overdrive", *pair, on);
        (void)improvement(shape::SineFold{}, "SineFold", *pair, on);
    }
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
        std::printf("%s, reference FIR 8x, drive 4: ADAA1 %.1f dBFS, ADAA2 %.1f dBFS, improvement %.1f dB\n", name, a1,
                    a2, a1 - a2);
        return a1 - a2;
    };
    CHECK(improvement(shape::HardClip{}, "HardClip") >= 6.0);
    CHECK(improvement(shape::Tanh{}, "Tanh") >= 6.0);
    CHECK(improvement(shape::Cubic{}, "Cubic") >= 6.0);
    CHECK(improvement(shape::Overdrive{}, "Overdrive") >= 6.0);
    // The sine fold is band-limited enough that both orders sit at the filter floor (about
    // -109 dBFS): ADAA2 must not be worse and both must stay far below the gate.
    const double f1 = sweep<shape::SineFold>("SineFold", refAdaa1, 4.0f);
    const double f2 = sweep<shape::SineFold>("SineFold", kReference, 4.0f);
    INFO("SineFold: ADAA1 " << f1 << " dBFS, ADAA2 " << f2 << " dBFS");
    CHECK(f2 <= f1 + 1.0);
    CHECK(f2 < -100.0);
}
