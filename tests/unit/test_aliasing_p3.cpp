// Aliasing gate for the P3 shapers (P3-DSP-004, P3-DSP-005), same method and thresholds as
// test_aliasing.cpp (DECISIONS D-017): stepped 1 to 20 kHz sweep at 0 dBFS and 48 kHz, coherent
// sampling, aliased energy of every non-harmonic bin up to 20 kHz.
//   reference (FIR 8x + ADAA2): below -80 dBFS at drive 1 and drive 4
//   live (IIR 4x + ADAA1):      below -60 dBFS at drive 1
//   live HQ (IIR 8x + ADAA1):   below -60 dBFS at drive 4 (D-018: hard-driven groups run at 8x)
//   live per the D-089 rule:    below -60 dBFS in the quality the rule picks at drive 1 and 4 for
//                               the stage's current slope at the origin (D-122), and at IIR 4x at
//                               the highest drive the rule keeps at 4x
// Asymmetric shapers run with their DC blocker (each asymmetric ShaperStage runs its own).
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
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

/// Sweeps a single-stage chain whose stage<0> was configured by `setup`; returns the worst dBFS.
template <typename Stage, typename Setup>
double sweep(const char* name, const Settings& s, float drive, double limitDbfs, Setup&& setup) {
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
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
        INFO(name << ", " << s.name << ", drive " << drive << ", tone " << hz << " Hz: " << a << " dBFS aliased");
        CHECK(a < limitDbfs);
        worst = std::max(worst, a);
    }
    return worst;
}

/// The live quality the D-018 rule picks for the configured stage at `drive`, counting the stage's
/// slope at the origin for its current parameters (D-089, D-122): the group's own liveQuality().
template <typename Stage, typename Setup>
RenderQuality ruleQuality(float drive, Setup& setup) {
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
    chain.template stage<0>().setDrive(drive);
    return chain.liveQuality();
}

const Settings& liveSettings(RenderQuality q) {
    return q == RenderQuality::LiveHq ? kLiveHq : kLive;
}

template <typename Stage, typename Setup>
void gate(const char* name, Setup&& setup) {
    const double refUnity = sweep<Stage>(name, kReference, 1.0f, -80.0, setup);
    const double refDriven = sweep<Stage>(name, kReference, 4.0f, -80.0, setup);
    const double liveUnity = sweep<Stage>(name, kLive, 1.0f, -60.0, setup);
    const double liveHqDriven = sweep<Stage>(name, kLiveHq, 4.0f, -60.0, setup);
    // D-089 rule (as in test_aliasing.cpp): live in the quality the rule picks at unity and at
    // drive 4, plus IIR 4x just below the stage's own switch level (its kLiveHqSwitchLevel for the
    // current parameters, PR #3 review round 5), the highest drive the rule keeps at 4x. Settings
    // already swept above are not repeated.
    const RenderQuality qUnity = ruleQuality<Stage>(1.0f, setup);
    const RenderQuality qDriven = ruleQuality<Stage>(4.0f, setup);
    const double ruleUnity =
        qUnity == RenderQuality::Live ? liveUnity : sweep<Stage>(name, liveSettings(qUnity), 1.0f, -60.0, setup);
    const double ruleDriven =
        qDriven == RenderQuality::LiveHq ? liveHqDriven : sweep<Stage>(name, liveSettings(qDriven), 4.0f, -60.0, setup);
    float drive4x = 1.0f;
    {
        NonlinearStage<Stage> probe;
        setup(probe.template stage<0>());
        probe.template stage<0>().setDrive(1.0f);
        const double slope = probe.template stage<0>().smallSignalGain();
        const double level = probe.template stage<0>().liveHqSwitchLevel();
        drive4x = std::nextafter(static_cast<float>(level / slope), 0.0f);
        if (ruleQuality<Stage>(drive4x, setup) != RenderQuality::Live) drive4x = std::nextafter(drive4x, 0.0f);
    }
    REQUIRE(ruleQuality<Stage>(drive4x, setup) == RenderQuality::Live);
    REQUIRE(ruleQuality<Stage>(std::nextafter(drive4x * 1.001f, 2.0f * drive4x), setup) == RenderQuality::LiveHq);
    const double live4x = drive4x == 1.0f ? liveUnity : sweep<Stage>(name, kLive, drive4x, -60.0, setup);
    // Worst cases, visible with `km_tests "[sweep]" -s`.
    INFO(name << " worst dBFS: reference drive 1 " << refUnity << ", reference drive 4 " << refDriven
              << ", live drive 1 " << liveUnity << ", live HQ drive 4 " << liveHqDriven << ", rule: drive 1 "
              << ruleUnity << ", drive 4 " << ruleDriven << ", live 4x at drive " << drive4x << " " << live4x);
    CHECK(refUnity < -80.0);
    CHECK(refDriven < -80.0);
    CHECK(liveUnity < -60.0);
    CHECK(liveHqDriven < -60.0);
    CHECK(ruleUnity < -60.0);
    CHECK(ruleDriven < -60.0);
    CHECK(live4x < -60.0);
    WARN(name << " worst dBFS: reference drive 1 " << refUnity << ", reference drive 4 " << refDriven
              << ", live drive 1 " << liveUnity << ", live HQ drive 4 " << liveHqDriven << ", rule: drive 1 "
              << ruleUnity << ", drive 4 " << ruleDriven << ", live 4x at drive " << drive4x << " " << live4x);
}

template <typename Fn>
auto with(Fn fn) {
    return [fn](ShaperStage<Fn>& st) { st.setShaper(fn); };
}

} // namespace

TEST_CASE("aliasing sweep: diode", "[aliasing][sweep][p3]") {
    shape::Diode d;
    d.setAsymmetry(0.5f);
    gate<ShaperStage<shape::Diode>>("Diode", with(d));
}

TEST_CASE("aliasing sweep: half-sine", "[aliasing][sweep][p3]") {
    gate<ShaperStage<shape::HalfSine>>("HalfSine", with(shape::HalfSine{}));
}

TEST_CASE("aliasing sweep: inflator", "[aliasing][sweep][p3]") {
    shape::Inflator inf; // curve 0, effect 100%
    gate<ShaperStage<shape::Inflator>>("Inflator", with(inf));
    inf.setCurve(0.5f);
    gate<ShaperStage<shape::Inflator>>("Inflator curve +50", with(inf));
}

TEST_CASE("aliasing sweep: wavefolder", "[aliasing][sweep][p3]") {
    // Default softness 0.5, and the sharpest allowed corner (softness 0.25, D-042).
    gate<ShaperStage<shape::Wavefolder>>("Wavefolder", with(shape::Wavefolder{}));
    shape::Wavefolder sharp;
    sharp.setSoftness(0.0); // clamped to kMinSoftness
    gate<ShaperStage<shape::Wavefolder>>("Wavefolder sharpest", with(sharp));
}

TEST_CASE("aliasing sweep: bitcrusher", "[aliasing][sweep][p3]") {
    // Gate holds from 8 bits up; below that the quantiser itself is too dense (BLOCKERS P3-DSP-004).
    shape::Bitcrusher b;
    b.setBits(8.0f);
    gate<ShaperStage<shape::Bitcrusher>>("Bitcrusher 8 bit", with(b));
    b.setBits(12.0f);
    gate<ShaperStage<shape::Bitcrusher>>("Bitcrusher 12 bit", with(b));
    // The registry exposes the depth as Character 0..1 = 8..16 bits (D-020): its top end and a
    // fractional depth.
    b.setCharacter(1.0);
    gate<ShaperStage<shape::Bitcrusher>>("Bitcrusher Character 1 (16 bit)", with(b));
    b.setCharacter(0.3);
    gate<ShaperStage<shape::Bitcrusher>>("Bitcrusher Character 0.3 (10.4 bit)", with(b));
}

TEST_CASE("aliasing sweep: waveshaper curves", "[aliasing][sweep][p3]") {
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    gate<ShaperStage<shape::Waveshaper>>("Waveshaper Atan", with(w));
    w.setCurve(shape::Waveshaper::Curve::Algebraic);
    gate<ShaperStage<shape::Waveshaper>>("Waveshaper Algebraic", with(w));
}

TEST_CASE("aliasing sweep: drawn curve (LUT-integrated ADAA)", "[aliasing][sweep][p3]") {
    // A smooth (C1 at 0: both segments leave 0 with slope 2.08) asymmetric drawn soft clip: the
    // full gate, including live 4x.
    static DrawnCurve smooth;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    gate<DrawnShaperStage>("Drawn curve smooth", [](DrawnShaperStage& st) { st.setSource(&smooth); });

    // A drawn curve with sharp slope breaks (about 2.6) mid-range behaves like a hard clip crossed
    // at full speed: live groups with drawn curves run in LiveHq (IIR 8x + ADAA1, DECISIONS D-044),
    // so the live gate for it is LiveHq at drive 1 and drive 4. The 4x number is reported only.
    static DrawnCurve kinked;
    const std::array<CurvePoint, 5> pts{{{-1.0f, -1.0f, 0.0f},
                                         {-0.4f, -0.45f, 0.0f},
                                         {0.0f, 0.0f, -0.3f},
                                         {0.3f, 0.5f, 0.0f},
                                         {1.0f, 0.8f, 0.6f}}};
    REQUIRE(kinked.setPoints(pts));
    auto setup = [](DrawnShaperStage& st) { st.setSource(&kinked); };
    const double refUnity = sweep<DrawnShaperStage>("Drawn curve kinked", kReference, 1.0f, -80.0, setup);
    const double refDriven = sweep<DrawnShaperStage>("Drawn curve kinked", kReference, 4.0f, -80.0, setup);
    const double hqUnity = sweep<DrawnShaperStage>("Drawn curve kinked", kLiveHq, 1.0f, -60.0, setup);
    const double hqDriven = sweep<DrawnShaperStage>("Drawn curve kinked", kLiveHq, 4.0f, -60.0, setup);
    const double live4x = sweep<DrawnShaperStage>("Drawn curve kinked", kLive, 1.0f, 0.0, setup);
    WARN("Drawn curve kinked worst dBFS: reference drive 1 " << refUnity << ", reference drive 4 " << refDriven
                                                            << ", live HQ drive 1 " << hqUnity << ", live HQ drive 4 "
                                                            << hqDriven << " (live 4x drive 1, not gated: " << live4x << ")");
    CHECK(kinked.acquire().maxSlopeBreak() > 1.0);  // the policy can tell this curve is kinked
    CHECK(smooth.acquire().maxSlopeBreak() < 0.05); // and this one is smooth
}
