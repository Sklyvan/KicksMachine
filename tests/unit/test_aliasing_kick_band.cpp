// Kick-band aliasing gate across the whole drive range (DECISIONS D-019). The parameter registry
// lets every shaper drive go from 0 to +48 dB; the literal gate (test_aliasing.cpp,
// test_aliasing_p3.cpp: 1 to 20 kHz at 0 dBFS, drives +0 and +12 dB) stays as it is. This gate
// covers the band where kick fundamentals and their low harmonics live, at every drive:
//   tones 20 Hz to 5 kHz in sixth-octave steps (20 Hz * 2^(i/6), i = 0..47, each moved down to an
//   odd bin, so the lowest is 14.6 Hz and the highest 4.56 kHz), 0 dBFS at 48 kHz, the D-017 coherent
//   method (odd bins of a 16384-point frame, rectangular window, aliased energy of every
//   non-harmonic bin from 1 Hz to 20 kHz);
//   drives +0, +12, +24, +36 and +48 dB on every shaper, through a NonlinearStage prepared with
//   the drive-aware policy (qualitySettings(quality, drive));
//   reference below -80 dBFS, live below -60 dBFS.
// Settling is 32768 samples (not 8192): asymmetric shapers start with a DC step that their 7 Hz
// blocker removes with a 23 ms time constant, and the residue of that decay must be far below
// -80 dBFS before the analysis frame starts.
#include "dsp/DcBlocker.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 32768;
constexpr std::size_t kBlock = 4096;
constexpr std::array<double, 5> kDrivesDb{0.0, 12.0, 24.0, 36.0, 48.0};
constexpr double kReferenceLimit = -80.0;
constexpr double kLiveLimit = -60.0;

/// Odd analysis bins for 20 Hz * 2^(i/6), i = 0..47 (20 Hz to 4.56 kHz), duplicates removed.
std::vector<std::size_t> kickBandBins() {
    std::vector<std::size_t> bins;
    const double binHz = kSr / static_cast<double>(kFrame);
    for (int i = 0; i <= 47; ++i) {
        auto b = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) / binHz);
        if (b % 2 == 0) --b;
        if (bins.empty() || bins.back() != b) bins.push_back(b);
    }
    return bins;
}

struct Worst {
    double dbfs = -400.0;
    double hz = 0.0;
};

template <typename Stage, typename Setup>
Worst kickSweep(const std::string& name, RenderQuality q, double driveDb, double limit, Setup& setup) {
    const double drive = std::pow(10.0, driveDb / 20.0);
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
    chain.template stage<0>().setDrive(static_cast<float>(drive));
    chain.prepare(kSr, static_cast<int>(kBlock), q, drive);
    const QualitySettings s = qualitySettings(q, drive);
    REQUIRE(chain.oversampler().factor() == s.factor);

    Worst w;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : kickBandBins()) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(name << (q == RenderQuality::Reference ? ", reference " : ", live ") << s.factor << "x, drive +" << driveDb
                  << " dB, tone " << hz << " Hz: " << a << " dBFS aliased");
        CHECK(a < limit);
        if (a > w.dbfs) w = {a, hz};
    }
    return w;
}

/// Reference and live sweeps at every drive; one WARN line with the worst case per drive.
template <typename Stage, typename Setup>
void kickGate(const std::string& name, Setup setup) {
    std::ostringstream summary;
    summary << name << " kick band worst dBFS (ref / live):";
    for (double db : kDrivesDb) {
        const Worst ref = kickSweep<Stage>(name, RenderQuality::Reference, db, kReferenceLimit, setup);
        const Worst live = kickSweep<Stage>(name, RenderQuality::Live, db, kLiveLimit, setup);
        summary << " +" << db << " dB " << std::round(ref.dbfs * 10.0) / 10.0 << " @ " << std::round(ref.hz) << " Hz / "
                << std::round(live.dbfs * 10.0) / 10.0 << " @ " << std::round(live.hz) << " Hz;";
    }
    WARN(summary.str());
}

template <typename Fn>
auto with(Fn fn) {
    return [fn](ShaperStage<Fn>& st) { st.setShaper(fn); };
}

} // namespace

// ---- Policy and drive mapping (fast tests) ----

TEST_CASE("drive-aware oversampling policy picks the factor from the drive", "[aliasing][policy]") {
    const double db3 = std::pow(10.0, 3.0 / 20.0);
    // Up to +12 dB nothing changes: the literal gate's settings.
    for (double d : {0.0, 1.0, db3, 4.0}) {
        CHECK(qualitySettings(RenderQuality::Reference, d).factor == 8);
        CHECK(qualitySettings(RenderQuality::LiveHq, d).factor == 8);
        CHECK(qualitySettings(RenderQuality::Eco, d).factor == 2);
    }
    CHECK(qualitySettings(RenderQuality::Live, 1.0).factor == 4);
    CHECK(qualitySettings(RenderQuality::Live, db3).factor == 4);
    CHECK(qualitySettings(RenderQuality::Live, std::nextafter(db3, 2.0)).factor == 8); // D-018
    CHECK(qualitySettings(RenderQuality::Live, 4.0).factor == 8);
    CHECK(qualitySettings(RenderQuality::Live, 16.0).factor == 8);
    // Above drive 16 (+24.1 dB) every renderer but Eco runs 16x (D-019).
    for (double d : {16.01, 63.1, 251.2, -251.2}) {
        CHECK(qualitySettings(RenderQuality::Live, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::LiveHq, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::Reference, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::Eco, d).factor == 2);
    }
    // Filter family and ADAA order never change with drive.
    for (double d : {1.0, 251.2}) {
        CHECK(qualitySettings(RenderQuality::Reference, d).filter == OversamplingFilter::ReferenceFir);
        CHECK(qualitySettings(RenderQuality::Reference, d).order == AdaaOrder::Second);
        CHECK(qualitySettings(RenderQuality::Live, d).filter == OversamplingFilter::LiveIir);
        CHECK(qualitySettings(RenderQuality::Live, d).order == AdaaOrder::First);
    }
    // prepare(..., quality, drive) applies it.
    NonlinearStage<ShaperStage<shape::Tanh>> st;
    st.prepare(48000.0, 64, RenderQuality::Reference, 251.2);
    CHECK(st.oversampler().factor() == 16);
    CHECK(st.stage<0>().order() == AdaaOrder::Second);
    st.prepare(48000.0, 64, RenderQuality::Live, 2.0);
    CHECK(st.oversampler().factor() == 8);
    CHECK(st.stage<0>().order() == AdaaOrder::First);
}

TEST_CASE("folding shapers map drive to a bounded fold count; other shapers do not", "[aliasing][policy]") {
    // Identity up to +12 dB, so the literal gate is untouched.
    for (double d : {0.0, 0.5, 1.0, 2.0, 3.98, 3.9810717055349722})
        CHECK(boundedFoldDrive(d) == d);
    // Monotone, continuous and C1 at the knee, bounded below +24 dB.
    double prev = boundedFoldDrive(3.9810717055349722);
    for (double db = 12.001; db <= 60.0; db += 0.01) {
        const double v = boundedFoldDrive(std::pow(10.0, db / 20.0));
        CHECK(v > prev);
        prev = v;
    }
    CHECK(20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 48.0 / 20.0))) < 24.0);
    CHECK(20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 24.0 / 20.0))) > 21.0);
    const double slope = (20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 12.01 / 20.0))) - 12.0) / 0.01;
    CHECK(std::abs(slope - 1.0) < 1e-3);
    // A negative (phase-inverting) drive maps by magnitude, as qualitySettings reads |maxDrive|: the
    // mapping is odd, so -251.2 folds like +251.2 with the sign kept (PR #7 review round 2).
    for (double d : {0.5, 3.98, 4.0, 63.1, 251.2, 1e6})
        CHECK(boundedFoldDrive(-d) == -boundedFoldDrive(d));
    CHECK(std::abs(boundedFoldDrive(-251.2)) < std::pow(10.0, 24.0 / 20.0));
    // The stage applies it to the folders only.
    ShaperStage<shape::Wavefolder> wf;
    ShaperStage<shape::SineFold> sf;
    ShaperStage<shape::Tanh> th;
    ShaperStage<shape::HardClip> hc;
    for (float d : {1.0f, 4.0f, 63.1f, 251.2f}) {
        wf.setDrive(d);
        sf.setDrive(d);
        th.setDrive(d);
        hc.setDrive(d);
        CHECK(wf.drive() == static_cast<float>(boundedFoldDrive(d)));
        CHECK(sf.drive() == static_cast<float>(boundedFoldDrive(d)));
        CHECK(th.drive() == d);
        CHECK(hc.drive() == d);
    }
}

// ---- The kick-band gate: one test case per shaper family ----

TEST_CASE("kick-band aliasing across the drive range: P1 shapers", "[aliasing][sweep][kick-band]") {
    kickGate<ShaperStage<shape::HardClip>>("HardClip", with(shape::HardClip{}));
    kickGate<ShaperStage<shape::Tanh>>("Tanh", with(shape::Tanh{}));
    kickGate<ShaperStage<shape::Cubic>>("Cubic", with(shape::Cubic{}));
    kickGate<ShaperStage<shape::SineFold>>("SineFold", with(shape::SineFold{}));
}

TEST_CASE("kick-band aliasing across the drive range: diode and half-sine", "[aliasing][sweep][kick-band]") {
    shape::Diode d;
    d.setAsymmetry(0.5);
    kickGate<ShaperStage<shape::Diode>>("Diode asymmetry 0.5", with(d));
    d.setAsymmetry(1.0);
    kickGate<ShaperStage<shape::Diode>>("Diode asymmetry 1", with(d));
    kickGate<ShaperStage<shape::HalfSine>>("HalfSine", with(shape::HalfSine{}));
}

TEST_CASE("kick-band aliasing across the drive range: inflator", "[aliasing][sweep][kick-band]") {
    shape::Inflator inf;
    kickGate<ShaperStage<shape::Inflator>>("Inflator", with(inf));
    inf.setCurve(0.5);
    kickGate<ShaperStage<shape::Inflator>>("Inflator curve +50", with(inf));
    inf.setCurve(-0.5);
    kickGate<ShaperStage<shape::Inflator>>("Inflator curve -50", with(inf));
}

TEST_CASE("kick-band aliasing across the drive range: wavefolder", "[aliasing][sweep][kick-band]") {
    kickGate<ShaperStage<shape::Wavefolder>>("Wavefolder", with(shape::Wavefolder{}));
    shape::Wavefolder sharp;
    sharp.setSoftness(0.0); // clamped to kMinSoftness
    kickGate<ShaperStage<shape::Wavefolder>>("Wavefolder sharpest", with(sharp));
}

TEST_CASE("kick-band aliasing across the drive range: bitcrusher", "[aliasing][sweep][kick-band]") {
    shape::Bitcrusher b;
    for (double c : {0.0, 0.5, 1.0}) {
        b.setCharacter(c);
        kickGate<ShaperStage<shape::Bitcrusher>>("Bitcrusher Character " + std::to_string(c), with(b));
    }
}

TEST_CASE("kick-band aliasing across the drive range: waveshaper curves", "[aliasing][sweep][kick-band]") {
    shape::Waveshaper w;
    for (auto c : {shape::Waveshaper::Curve::Atan, shape::Waveshaper::Curve::Algebraic}) {
        w.setCurve(c);
        kickGate<ShaperStage<shape::Waveshaper>>(c == shape::Waveshaper::Curve::Atan ? "Waveshaper Atan" : "Waveshaper Algebraic",
                                                 with(w));
    }
}

TEST_CASE("kick-band aliasing across the drive range: drawn curves", "[aliasing][sweep][kick-band]") {
    // The two curves of test_aliasing_p3.cpp: a smooth asymmetric soft clip and a kinked curve.
    static DrawnCurve smooth;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    kickGate<DrawnShaperStage>("Drawn curve smooth", [](DrawnShaperStage& st) { st.setSource(&smooth); });
    static DrawnCurve kinked;
    const std::array<CurvePoint, 5> kinkedPts{
        {{-1.0f, -1.0f, 0.0f}, {-0.4f, -0.45f, 0.0f}, {0.0f, 0.0f, -0.3f}, {0.3f, 0.5f, 0.0f}, {1.0f, 0.8f, 0.6f}}};
    REQUIRE(kinked.setPoints(kinkedPts));
    kickGate<DrawnShaperStage>("Drawn curve kinked", [](DrawnShaperStage& st) { st.setSource(&kinked); });
}

// ---- D-121: reference FIR 8x above drive 16 for the tanh family ----

namespace {

/// Reference sweep of a group prepared with the shape-aware settings qualitySettingsFor(Reference,
/// drive) (D-121); returns the worst case and checks the factor it ran at.
template <typename Stage, typename Setup>
Worst kickSweepShapeAware(const std::string& name, double drive, int expectFactor, Setup& setup) {
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
    chain.template stage<0>().setDrive(static_cast<float>(drive));
    const QualitySettings s = chain.qualitySettingsFor(RenderQuality::Reference, drive);
    REQUIRE(s.factor == expectFactor);
    chain.prepare(kSr, static_cast<int>(kBlock), s);
    REQUIRE(chain.oversampler().factor() == expectFactor);
    REQUIRE(chain.oversampler().filter() == OversamplingFilter::ReferenceFir);
    REQUIRE(chain.template stage<0>().order() == AdaaOrder::Second);

    Worst w;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : kickBandBins()) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(name << ", reference " << expectFactor << "x (shape-aware), drive " << drive << ", tone " << hz << " Hz: "
                  << a << " dBFS aliased");
        CHECK(a < kReferenceLimit);
        if (a > w.dbfs) w = {a, hz};
    }
    return w;
}

/// Drives above 16 (+24.08 dB) up to the registry's +48 dB.
constexpr std::array<double, 5> kAbove16{16.01, 22.4, 63.1, 125.9, 251.2};

template <typename Stage, typename Setup>
void tanhFamilyGate8x(const std::string& name, Setup setup) {
    std::ostringstream summary;
    summary << name << " kick band, reference FIR 8x above drive 16 (D-121), worst dBFS:";
    for (double d : kAbove16) {
        const Worst w = kickSweepShapeAware<Stage>(name, d, 8, setup);
        summary << " drive " << d << " " << std::round(w.dbfs * 10.0) / 10.0 << " @ " << std::round(w.hz) << " Hz;";
    }
    WARN(summary.str());
}

} // namespace

TEST_CASE("the shape-aware reference settings run the tanh family at FIR 8x above drive 16 (D-121)", "[aliasing][policy]") {
    // Only groups whose every shaper opts in (tanh, the diode at any asymmetry, the waveshaper's
    // tanh curve) drop to 8x; every other group and every live quality keep D-019.
    NonlinearStage<ShaperStage<shape::Tanh>> tanh;
    for (double d : {16.01, 63.1, 251.2, -251.2}) {
        const QualitySettings s = tanh.qualitySettingsFor(RenderQuality::Reference, d);
        CHECK(s.factor == 8);
        CHECK(s.filter == OversamplingFilter::ReferenceFir);
        CHECK(s.order == AdaaOrder::Second);
        CHECK(tanh.qualitySettingsFor(RenderQuality::Live, d).factor == 16);
        CHECK(tanh.qualitySettingsFor(RenderQuality::LiveHq, d).factor == 16);
    }
    CHECK(tanh.qualitySettingsFor(RenderQuality::Reference, 16.0).factor == 8);
    // The drive-only policy is unchanged (D-019, pinned above).
    CHECK(qualitySettings(RenderQuality::Reference, 63.1).factor == 16);

    NonlinearStage<ShaperStage<shape::Diode>> diode;
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        diode.stage<0>().setShaper(d);
        CHECK(diode.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 8);
    }
    NonlinearStage<ShaperStage<shape::Waveshaper>> ws;
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        ws.stage<0>().setShaper(w);
        INFO("curve " << static_cast<int>(c));
        CHECK(ws.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == (c == C::Tanh ? 8 : 16));
    }
    // Every other shaper, and any group that mixes in one, keeps 16x.
    CHECK(NonlinearStage<ShaperStage<shape::HardClip>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Atan>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Inflator>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>>{}
              .qualitySettingsFor(RenderQuality::Reference, 63.1)
              .factor == 16);
    CHECK(NonlinearStage<DrawnShaperStage>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    // D-121 holds only for one shaper outside its exactly linear range (PR #7 round 5, D-139):
    // two tanh-family shapers, both at maxDrive, run 16x; at FIR 8x [tanh d, tanh d] read -67.1 to
    // -55.1 dBFS in the kick band.
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker, ShaperStage<shape::Diode>>{}
              .qualitySettingsFor(RenderQuality::Reference, 63.1)
              .factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>>{}
              .qualitySettingsFor(RenderQuality::Reference, 16.01)
              .factor == 16);
    // Linear stages do not count.
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor ==
          8);
    CHECK(NonlinearStage<DcBlocker, ShaperStage<shape::Diode>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor ==
          8);
}

TEST_CASE("kick-band aliasing of the tanh family at reference FIR 8x above drive 16 (D-121)", "[aliasing][sweep][kick-band]") {
    // D-121 trades D-019's 16x for 8x on these curves only where this gate measures the margin:
    // below -80 dBFS on every kick-band tone at every drive from 16.01 to +48 dB.
    tanhFamilyGate8x<ShaperStage<shape::Tanh>>("Tanh", with(shape::Tanh{}));
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        tanhFamilyGate8x<ShaperStage<shape::Diode>>("Diode asymmetry " + std::to_string(asym), with(d));
    }
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Tanh);
    tanhFamilyGate8x<ShaperStage<shape::Waveshaper>>("Waveshaper Tanh", with(w));
}

// ---- D-124: per-stage settings, 16x from the level each stage sees ----

namespace {

constexpr std::array<double, 13> kPolicyDrives{0.0, 0.5, 1.0, 1.2, 1.5, 2.0, 4.0, 16.0, 16.01, 32.0, 63.1, 251.2, -251.2};

/// A single-stage group gives the same settings from qualitySettingsForStages(q) (its current
/// drive) as from qualitySettingsFor(q, drive), for every quality and drive.
template <typename Stage, typename Setup>
void checkSingleStageEquivalence(const std::string& name, Setup setup) {
    for (double d : kPolicyDrives) {
        NonlinearStage<Stage> g;
        setup(g.template stage<0>());
        g.template stage<0>().setDrive(static_cast<float>(d));
        for (RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            const QualitySettings a = g.qualitySettingsForStages(q);
            const QualitySettings b = g.qualitySettingsFor(q, static_cast<double>(static_cast<float>(d)));
            INFO(name << ", drive " << d << ", quality " << static_cast<int>(q));
            CHECK(a.factor == b.factor);
            CHECK(a.filter == b.filter);
            CHECK(a.order == b.order);
        }
        if constexpr (requires { g.template stage<0>().setSource(nullptr); }) g.template stage<0>().setSource(nullptr);
    }
}

} // namespace

TEST_CASE("per-stage settings match the drive settings for one shaper (D-124)", "[aliasing][policy]") {
    checkSingleStageEquivalence<ShaperStage<shape::HardClip>>("HardClip", with(shape::HardClip{}));
    checkSingleStageEquivalence<ShaperStage<shape::Tanh>>("Tanh", with(shape::Tanh{}));
    checkSingleStageEquivalence<ShaperStage<shape::Cubic>>("Cubic", with(shape::Cubic{}));
    checkSingleStageEquivalence<ShaperStage<shape::SineFold>>("SineFold", with(shape::SineFold{}));
    checkSingleStageEquivalence<ShaperStage<shape::Overdrive>>("Overdrive", with(shape::Overdrive{}));
    checkSingleStageEquivalence<ShaperStage<shape::Atan>>("Atan", with(shape::Atan{}));
    checkSingleStageEquivalence<ShaperStage<shape::HalfSine>>("HalfSine", with(shape::HalfSine{}));
    checkSingleStageEquivalence<ShaperStage<shape::Wavefolder>>("Wavefolder", with(shape::Wavefolder{}));
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode dio;
        dio.setAsymmetry(asym);
        checkSingleStageEquivalence<ShaperStage<shape::Diode>>("Diode " + std::to_string(asym), with(dio));
    }
    for (double curve : {-0.5, 0.0, 0.5}) {
        shape::Inflator inf;
        inf.setCurve(curve);
        checkSingleStageEquivalence<ShaperStage<shape::Inflator>>("Inflator " + std::to_string(curve), with(inf));
    }
    shape::Bitcrusher b;
    b.setCharacter(0.0);
    checkSingleStageEquivalence<ShaperStage<shape::Bitcrusher>>("Bitcrusher", with(b));
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        checkSingleStageEquivalence<ShaperStage<shape::Waveshaper>>("Waveshaper " + std::to_string(static_cast<int>(c)),
                                                                   with(w));
    }
    static DrawnCurve smooth;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    checkSingleStageEquivalence<DrawnShaperStage>("Drawn smooth", [](DrawnShaperStage& st) { st.setSource(&smooth); });
    static DrawnCurve dead;
    const std::array<CurvePoint, 4> deadPts{
        {{-1.0f, -0.1f, 0.0f}, {-0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 0.1f, 0.0f}}};
    REQUIRE(dead.setPoints(deadPts));
    checkSingleStageEquivalence<DrawnShaperStage>("Drawn dead zone", [](DrawnShaperStage& st) { st.setSource(&dead); });
}

TEST_CASE("per-stage settings decide 16x from the level each stage sees (D-124)", "[aliasing][policy]") {
    // The review groups: a tanh-family shaper at drive 16.01 into a unity hard clip. Behind a tanh
    // (peak 1) the clipper cannot clip: it is exactly linear there, so only the tanh counts, and
    // it keeps reference FIR 8x (D-121). A clipper that CAN clip counts, whatever its argument.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> tanhClip;
    tanhClip.stage<0>().setDrive(16.01f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).filter == OversamplingFilter::ReferenceFir);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).order == AdaaOrder::Second);
    // Live keeps D-019: the tanh's drive is above 16.
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Live).factor == 16);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::LiveHq).factor == 16);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Eco).factor == 2);
    // The every-shaper-at-maxDrive form still counts the clipper at 16.01 (unchanged).
    CHECK(tanhClip.qualitySettingsFor(RenderQuality::Reference, 16.01).factor == 16);
    // A clipper that can clip runs 16x: drive 16.01 on the clipper itself, or any output gain on
    // the tanh that lets the level reaching the clipper pass 1.
    tanhClip.stage<1>().setDrive(16.01f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    tanhClip.stage<1>().setDrive(1.0f);
    tanhClip.stage<0>().setOutputGain(1.01f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    tanhClip.stage<0>().setOutputGain(0.99f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    tanhClip.stage<0>().setOutputGain(std::numeric_limits<float>::quiet_NaN()); // fail safe
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Live).factor == 16);
    tanhClip.stage<0>().setOutputGain(1.0f);
    // Below 16 everywhere: a clipper that clips behind the tanh makes two shapers outside their
    // linear range, so the largest argument decides (D-165, PR #7 round 6; this pin was 8 under
    // D-019 alone): 12 is above the two-shaper limit, FIR 16x and rejected. Live is unchanged (8x).
    tanhClip.stage<0>().setDrive(4.0f);
    tanhClip.stage<1>().setDrive(12.0f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK_FALSE(tanhClip.checkLayout().supported());
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Live).factor == 8);
    // Largest argument 4: D-165 accepted it at FIR 8x; D-190 (limit under 4) rejects it, 16x.
    tanhClip.stage<1>().setDrive(4.0f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK_FALSE(tanhClip.checkLayout().supported());
    tanhClip.stage<0>().setDrive(2.0f); // largest argument 2: FIR 8x, supported
    tanhClip.stage<1>().setDrive(2.0f);
    CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    CHECK(tanhClip.checkLayout().supported());

    // Behind a diode the clipper can clip: the diode stage's DC blocker bounds its output peak by 2
    // (and does push it past 1), so the group keeps 16x. At FIR 8x it reads -73.9 dBFS in the kick
    // band at drive 16.01 (the gate below runs it at 16x).
    NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::HardClip>> diodeClip;
    shape::Diode half;
    half.setAsymmetry(0.5);
    diodeClip.stage<0>().setShaper(half);
    diodeClip.stage<0>().setDrive(16.01f);
    CHECK(diodeClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    diodeClip.stage<0>().setDrive(32.0f);
    CHECK(diodeClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    // Nothing above 16 no longer means FIR 8x for two shapers outside their linear range
    // (D-165; this pin was 8): largest argument 16, FIR 16x (and rejected by checkLayout()).
    diodeClip.stage<0>().setDrive(16.0f);
    CHECK(diodeClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    // Drive 4: D-165 read a largest argument of 4 (FIR 8x); D-190 weights it by the diode's slope,
    // above the limit: FIR 16x and rejected. Drive 1: under the limit, FIR 8x.
    diodeClip.stage<0>().setDrive(4.0f);
    CHECK(diodeClip.checkLayout().maxArgument > kMultiShaper16xAboveArgument);
    CHECK(diodeClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    diodeClip.stage<0>().setDrive(1.0f);
    CHECK(diodeClip.checkLayout().maxArgument <= kMultiShaper16xAboveArgument);
    CHECK(diodeClip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);

    // A first stage that does not keep 8x (atan) still runs 16x above drive 16.
    NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>> atanClip;
    shape::Waveshaper atanCurve;
    atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
    atanClip.stage<0>().setShaper(atanCurve);
    atanClip.stage<0>().setDrive(16.01f);
    CHECK(atanClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);

    // Linear stages scale the level by their peak gain: a DC blocker (2) between a tanh at output
    // gain 0.55 and a hard clip can put 1.1 on the clipper; at 0.49, 0.98.
    NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker, ShaperStage<shape::HardClip>> withDc;
    withDc.stage<0>().setDrive(16.01f);
    withDc.stage<0>().setOutputGain(0.49f);
    CHECK(withDc.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    withDc.stage<0>().setOutputGain(0.55f);
    CHECK(withDc.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    // Any other shaper behind a hard-driven stage counts (curved from the origin): tanh into atan.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Atan>> tanhAtan;
    tanhAtan.stage<0>().setDrive(16.01f);
    CHECK(tanhAtan.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    // Linear range per shape: HardClip and the waveshaper's hard-clip curve up to 1, others 0.
    CHECK(linearUpTo(shape::HardClip{}) == 1.0);
    CHECK(linearUpTo(shape::Tanh{}) == 0.0);
    shape::Waveshaper hardCurve;
    hardCurve.setCurve(shape::Waveshaper::Curve::HardClip);
    CHECK(linearUpTo(hardCurve) == 1.0);
    CHECK(linearUpTo(atanCurve) == 0.0);

    // Live 4x to 8x: liveQuality() plus D-018's drive rule on each stage's argument (level reaching
    // it x |drive|). A unity tanh into a hard clip at drive 1.2 (argument 1.2 tanh(1) = 0.91, no
    // clipping, below +3 dB) stays at 4x; at drive 2 (argument 1.52) the clipper clips: 8x.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> mild;
    mild.stage<1>().setDrive(1.2f);
    CHECK(mild.liveQuality() == RenderQuality::Live);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Live).factor == 4);
    mild.stage<1>().setDrive(2.0f);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Live).factor == 8);
}

TEST_CASE("a group opted in keeps reference FIR 8x above drive 16 (D-126)", "[aliasing][policy]") {
    // D-121 extended to one group layout only (orchestrator decision, PR #7 round 4): the engine
    // opts a group in when its layout is in the kick-band gate and the 8x ratchet below. Today:
    // [waveshaper atan, unity hard clip]. Off by default; live and the NaN fail-safe unchanged.
    NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>> g;
    shape::Waveshaper atanCurve;
    atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
    g.stage<0>().setShaper(atanCurve);
    g.stage<0>().setDrive(16.01f);
    CHECK_FALSE(g.referenceFir8xAtHighDrive());
    CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(g.qualitySettingsFor(RenderQuality::Reference, 16.01).factor == 16);
    g.setReferenceFir8xAtHighDrive(true);
    CHECK(g.referenceFir8xAtHighDrive());
    for (float d : {16.01f, 63.1f, 251.2f}) {
        g.stage<0>().setDrive(d);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).filter == OversamplingFilter::ReferenceFir);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).order == AdaaOrder::Second);
        // Every shaper at maxDrive: the clipper sits at d > 1 and clips, so the opt-in does not
        // apply (PR #7 round 5: the flag stands in only for a shaper's own D-121 opt-in).
        CHECK(g.qualitySettingsFor(RenderQuality::Reference, d).factor == 16);
        CHECK(g.qualitySettingsForStages(RenderQuality::Live).factor == 16);
        CHECK(g.qualitySettingsForStages(RenderQuality::LiveHq).factor == 16);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, d).factor == 16);
    }
    g.stage<0>().setOutputGain(std::numeric_limits<float>::quiet_NaN()); // fail safe wins
    CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    g.stage<0>().setOutputGain(1.0f);
    g.setReferenceFir8xAtHighDrive(false);
    CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    // The drive-only policy is unchanged.
    CHECK(qualitySettings(RenderQuality::Reference, 63.1).factor == 16);
}

TEST_CASE("the group opt-in never covers a clipper that leaves its linear range (PR #7 round 5)", "[aliasing][policy]") {
    // The D-126 flag stands in only for a shaper's own referenceFir8xAtHighDrive(). A clipper that
    // can clip still forces 16x: [ws atan d, hard clip 2.0] opted in reads -65.5 to -52.4 dBFS in
    // the kick band at FIR 8x (16x: -84.5 to -59.2).
    shape::Waveshaper atanCurve;
    atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
    NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>> g;
    g.stage<0>().setShaper(atanCurve);
    g.setReferenceFir8xAtHighDrive(true);
    for (float c : {2.0f, 16.01f}) {
        for (float d : {16.01f, 63.1f, 251.2f}) {
            g.stage<0>().setDrive(d);
            g.stage<1>().setDrive(c);
            INFO("atan drive " << d << ", clip drive " << c);
            CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
            CHECK(g.qualitySettingsFor(RenderQuality::Reference, d).factor == 16);
        }
    }
    // A unity clipper behind the atan cannot clip: the opt-in applies (D-126 unchanged).
    g.stage<0>().setDrive(16.01f);
    g.stage<1>().setDrive(1.0f);
    CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    // A lone clipper above drive 16 is not covered by the flag either.
    NonlinearStage<ShaperStage<shape::HardClip>> clip;
    clip.setReferenceFir8xAtHighDrive(true);
    clip.stage<0>().setDrive(16.01f);
    CHECK(clip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(clip.qualitySettingsFor(RenderQuality::Reference, 16.01).factor == 16);
    // The waveshaper's hard-clip curve has a linear range too.
    shape::Waveshaper hardCurve;
    hardCurve.setCurve(shape::Waveshaper::Curve::HardClip);
    NonlinearStage<ShaperStage<shape::Waveshaper>> wsClip;
    wsClip.stage<0>().setShaper(hardCurve);
    wsClip.setReferenceFir8xAtHighDrive(true);
    wsClip.stage<0>().setDrive(16.01f);
    CHECK(wsClip.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
}

TEST_CASE("the group opt-in is refused for a stage driven past its argumentOver() switch (PR #7 round 6)",
          "[aliasing][policy]") {
    // A drawn curve reports linearRange() 0, so before round 6 the D-126 flag covered it; past its
    // end corner at +-1 (argumentOver()) it is a clipper, so the flag no longer stands in for it.
    static DrawnCurve smooth;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    NonlinearStage<DrawnShaperStage> drawn;
    drawn.stage<0>().setSource(&smooth);
    drawn.setReferenceFir8xAtHighDrive(true);
    for (float d : {16.01f, 63.1f, 251.2f}) {
        INFO("drive " << d);
        drawn.stage<0>().setDrive(d);
        CHECK(drawn.stage<0>().linearRange() == 0.0);
        CHECK(drawn.stage<0>().argumentOver(1.0));
        CHECK(drawn.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
        CHECK(drawn.qualitySettingsFor(RenderQuality::Reference, d).factor == 16);
    }
    drawn.stage<0>().setSource(nullptr);
    // A shape without an argument switch (waveshaper atan) keeps the opt-in (D-126 unchanged).
    shape::Waveshaper atanCurve;
    atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
    NonlinearStage<ShaperStage<shape::Waveshaper>> atan;
    atan.stage<0>().setShaper(atanCurve);
    atan.setReferenceFir8xAtHighDrive(true);
    atan.stage<0>().setDrive(63.1f);
    CHECK_FALSE(atan.stage<0>().argumentOver(1.0));
    CHECK(atan.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    CHECK(atan.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 8);
}

TEST_CASE("reference FIR 8x above drive 16 needs exactly one shaper outside its linear range (PR #7 round 5)",
          "[aliasing][policy]") {
    // D-121 amended: the tanh family keeps FIR 8x above drive 16 only when it is the one shaper of
    // its group outside its exactly linear range. Measured at 8x vs 16x (kick band, dBFS, drive
    // 16.01 to 251.2): [diode 0.5 d, tanh unity] -95.3 to -59.7 vs -120.6 to -66.6; [diode 0.5 d,
    // diode 0.5 d] -63.2 to -52.9 vs -79.4 to -61.7; [tanh d, tanh d] -67.1 to -55.1 vs -78.0 to
    // -63.2.
    shape::Diode half;
    half.setAsymmetry(0.5);
    for (float d : {16.01f, 63.1f, 251.2f}) {
        INFO("drive " << d);
        NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Tanh>> diodeTanh;
        diodeTanh.stage<0>().setShaper(half);
        diodeTanh.stage<0>().setDrive(d);
        CHECK(diodeTanh.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
        CHECK(diodeTanh.qualitySettingsFor(RenderQuality::Reference, d).factor == 16);
        NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Diode>> diodeDiode;
        diodeDiode.stage<0>().setShaper(half);
        diodeDiode.stage<1>().setShaper(half);
        diodeDiode.stage<0>().setDrive(d);
        diodeDiode.stage<1>().setDrive(d);
        CHECK(diodeDiode.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>> tanhTanh;
        tanhTanh.stage<0>().setDrive(d);
        tanhTanh.stage<1>().setDrive(d);
        CHECK(tanhTanh.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
        // Even a second tanh-family shaper at a small drive counts: it is curved from the origin.
        tanhTanh.stage<1>().setDrive(0.1f);
        CHECK(tanhTanh.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
        // Exactly one outside: a tanh into a unity clipper that cannot clip keeps FIR 8x.
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> tanhClip;
        tanhClip.stage<0>().setDrive(d);
        CHECK(tanhClip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
        // Live qualities are unchanged (16x above drive 16).
        CHECK(tanhTanh.qualitySettingsForStages(RenderQuality::Live).factor == 16);
        CHECK(diodeTanh.qualitySettingsForStages(RenderQuality::LiveHq).factor == 16);
    }
    // Below drive 16 the largest argument decides (D-165, PR #7 round 6; this pin was 8): 16 is
    // above the limit, so FIR 16x. D-190 (round 8): at 4.5 too (D-165 pinned 8 there); at the
    // two-shaper limit and under, FIR 8x.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>> mild;
    mild.stage<0>().setDrive(16.0f);
    mild.stage<1>().setDrive(4.0f);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(mild.qualitySettingsFor(RenderQuality::Reference, 16.0).factor == 16);
    mild.stage<0>().setDrive(4.5f);
    mild.stage<1>().setDrive(4.5f);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(mild.qualitySettingsFor(RenderQuality::Reference, 4.5).factor == 16);
    mild.stage<1>().setDrive(4.51f);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(mild.qualitySettingsFor(RenderQuality::Reference, 4.51).factor == 16);
    const float edge = largestFloatAtMost(kMultiShaperRejectAboveArgument);
    mild.stage<0>().setDrive(edge);
    mild.stage<1>().setDrive(edge);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    CHECK(mild.qualitySettingsFor(RenderQuality::Reference, edge).factor == 8);
    // One float up on the first tanh (it sees the full-scale input; the second sees tanh's peak).
    mild.stage<0>().setDrive(std::nextafter(edge, 100.0f));
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    CHECK(mild.qualitySettingsFor(RenderQuality::Reference, std::nextafter(edge, 100.0f)).factor == 16);
}

TEST_CASE("per-stage settings take the input peak, as liveQuality() does", "[aliasing][policy]") {
    // PR #7 round 5 (non-blocking): the level walk starts from inputPeak (default 1).
    NonlinearStage<ShaperStage<shape::HardClip>> clip;
    clip.stage<0>().setDrive(10.0f);
    CHECK(clip.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    CHECK(clip.qualitySettingsForStages(RenderQuality::Reference, 1.0).factor == 8);
    CHECK(clip.qualitySettingsForStages(RenderQuality::Reference, 2.0).factor == 16); // argument 20
    CHECK(clip.qualitySettingsForStages(RenderQuality::Reference, -2.0).factor == 16);
    CHECK(clip.qualitySettingsForStages(RenderQuality::Live, 2.0).factor == 16);
    NonlinearStage<ShaperStage<shape::Tanh>> tanh;
    CHECK(tanh.qualitySettingsForStages(RenderQuality::Live).factor == 4);
    CHECK(tanh.liveQuality(2.0) == RenderQuality::LiveHq);
    CHECK(tanh.qualitySettingsForStages(RenderQuality::Live, 2.0).factor == 8);
    CHECK(tanh.qualitySettingsForStages(RenderQuality::Live, std::numeric_limits<double>::quiet_NaN()).factor == 16);
}

// ---- D-139: at most one shaper per oversampling group outside its linear range above drive 16 ----

TEST_CASE("the layout rule is a constexpr function of the stage walk (D-139, D-165, D-190)", "[aliasing][policy]") {
    // D-165 (PR #7 round 6) set measured limits per count of shapers outside their linear range. D-190
    // (round 8) keeps two, at FIR 8x up to one slope-weighted limit; the pins only moved to stricter.
    STATIC_REQUIRE(kMaxShapersOutsideLinearAbove16 == 1);
    STATIC_REQUIRE(kMultiShaper16xAboveArgument == kMultiShaperRejectAboveArgument); // no 16x tier
    STATIC_REQUIRE(kMultiShaperRejectAboveArgument == 3.25);
    // D-211 (round 9): was kMaxStaircasesOutsideLinear == 1 (D-190). Stricter: next to another
    // shaper outside its linear range no staircase, folder or drawn curve is accepted at all.
    STATIC_REQUIRE(kMaxUnpairableOutsideLinear == 0);
    STATIC_REQUIRE(multiShaperLimits(3).rejectAbove < 0.0);
    STATIC_REQUIRE(multiShaperLimits(4).rejectAbove < 0.0);
    STATIC_REQUIRE(multiShaperLimits(2).rejectAbove == kMultiShaperRejectAboveArgument);
    STATIC_REQUIRE(kMaxShapersOutsideLinear == 2);
    // At most one shaper outside its linear range: supported at any argument.
    STATIC_REQUIRE(groupLayoutSupported(0.0, 0, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(251.2, 0, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(251.2, 1, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(251.2, 1, false).reason == GroupLayoutReason::Supported);
    // Two: up to the limit (D-165: 10.2). Three or more: never (D-165: up to 4.65 and 3.15).
    STATIC_REQUIRE(groupLayoutSupported(kMultiShaperRejectAboveArgument, 2, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(10.21, 2, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(16.0, 2, false).supported()); // drive 16 is no longer a safe cap
    STATIC_REQUIRE(groupLayoutSupported(16.01, 2, false).reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    STATIC_REQUIRE_FALSE(groupLayoutSupported(4.65, 3, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(4.66, 3, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(3.15, 4, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(3.16, 4, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.0, 5, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(0.0, 5, false).reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    // The fields carry the walk's inputs.
    STATIC_REQUIRE(groupLayoutSupported(16.01, 4, false).shapersOutsideLinearRange == 4);
    STATIC_REQUIRE(groupLayoutSupported(16.01, 4, false).above16);
    STATIC_REQUIRE_FALSE(groupLayoutSupported(16.0, 4, false).above16);
    STATIC_REQUIRE(groupLayoutSupported(7.5, 2, false).maxArgument == 7.5);
    // Not finite: rejected.
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.0, 0, true).supported());
    STATIC_REQUIRE(groupLayoutSupported(0.0, 0, true).reason == GroupLayoutReason::NonFinite);
    STATIC_REQUIRE(groupLayoutSupported(std::numeric_limits<double>::infinity(), 1, false).reason ==
                   GroupLayoutReason::NonFinite);
    STATIC_REQUIRE(noexcept(groupLayoutSupported(1.0, 1, false)));
    STATIC_REQUIRE(noexcept(NonlinearStage<ShaperStage<shape::Tanh>>{}.checkLayout()));
    // The reference factor of such a group: FIR 8x up to the two-shaper limit, 16x above (fail safe).
    STATIC_REQUIRE(multiShaperReferenceFactor(2, kMultiShaperRejectAboveArgument) == 8);
    STATIC_REQUIRE(multiShaperReferenceFactor(2, 4.51) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(3, 3.4) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(3, 3.41) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(4, 2.45) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(4, 2.46) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(5, 0.0) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(2, std::numeric_limits<double>::quiet_NaN()) == 16);
}

TEST_CASE("D-190 pins: no 16x tier, three or more rejected, one staircase per group", "[aliasing][policy]") {
    // Pins of D-165 that moved to rejected (two at 10.2, three at 4.65, four at 3.15) or to 16x
    // (two at 4.5): the sanctioned tightening of PR #7 round 8.
    STATIC_REQUIRE_FALSE(groupLayoutSupported(10.2, 2, false).supported());
    STATIC_REQUIRE_FALSE(groupLayoutSupported(kMultiShaperRejectAboveArgument + 0.01, 2, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(kMultiShaperRejectAboveArgument + 0.01, 2, false).reason ==
                   GroupLayoutReason::SeveralNonlinearAboveLimit);
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.0, 3, false).supported());
    STATIC_REQUIRE(groupLayoutSupported(0.0, 3, false).reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.0, 4, false).supported());
    STATIC_REQUIRE(multiShaperReferenceFactor(2, 4.5) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(2, kMultiShaperRejectAboveArgument + 0.01) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(3, 0.0) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(4, 0.0) == 16);
    // Two staircases outside their linear range: rejected at any argument. D-211 (round 9): one
    // staircase (or folder, or drawn curve) next to another shaper outside its linear range is
    // rejected too. These two pins moved from accepted at FIR 8x to rejected at the fail-safe 16x
    // (the fourth argument now counts every shaper outside that is not a monotone saturator).
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.5, 2, false, 2).supported());
    STATIC_REQUIRE(groupLayoutSupported(0.5, 2, false, 2).reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    STATIC_REQUIRE_FALSE(groupLayoutSupported(0.5, 2, false, 1).supported());
    STATIC_REQUIRE(groupLayoutSupported(0.5, 2, false, 1).reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    STATIC_REQUIRE(groupLayoutSupported(0.5, 2, false, 0).supported()); // two monotone saturators
    STATIC_REQUIRE(groupLayoutSupported(251.2, 1, false, 1).supported()); // one bitcrusher alone
    STATIC_REQUIRE(multiShaperReferenceFactor(2, 0.5, 2) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(2, 0.5, 1) == 16);
    STATIC_REQUIRE(multiShaperReferenceFactor(2, 0.5, 0) == 8);
    STATIC_REQUIRE(shaperIsStaircase<shape::Bitcrusher>());
    STATIC_REQUIRE_FALSE(shaperIsStaircase<shape::HardClip>());
    STATIC_REQUIRE_FALSE(shaperIsStaircase<shape::Tanh>());
    STATIC_REQUIRE(groupLayoutSupported(std::numeric_limits<double>::quiet_NaN(), 1, false).reason ==
                   GroupLayoutReason::NonFinite);
    // The walk counts the staircases: [bitcrusher, bitcrusher] both driven past their first step.
    NonlinearStage<ShaperStage<shape::Bitcrusher>, ShaperStage<shape::Bitcrusher>> crush;
    crush.stage<0>().setDrive(1.5f);
    crush.stage<1>().setDrive(1.5f);
    CHECK_FALSE(crush.checkLayout().supported());
    CHECK(crush.checkLayout().reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    NonlinearStage<ShaperStage<shape::Bitcrusher>, ShaperStage<shape::HardClip>> crushClip;
    crushClip.stage<0>().setDrive(1.5f);
    crushClip.stage<1>().setDrive(1.5f);
    // D-211 (round 9): moved from accepted to rejected. A bitcrusher at 2 or 4 bit into a hard
    // clip was accepted by D-190 and reads over the gate (test_aliasing_multi_shaper_grid.cpp).
    CHECK_FALSE(crushClip.checkLayout().supported());
    CHECK(crushClip.checkLayout().reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    CHECK(crushClip.checkLayout().shapersOutsideLinearRange == 2);
    // With the hard clip inside its linear range the bitcrusher is alone outside: accepted.
    crushClip.stage<1>().setDrive(1.0f);
    CHECK(crushClip.checkLayout().supported());
    CHECK(crushClip.checkLayout().shapersOutsideLinearRange == 1);
}

TEST_CASE("D-211 pins: only monotone saturators share a group outside their linear range", "[aliasing][policy]") {
    // The positive list: every shape whose transfer curve never turns back and has no step.
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::HardClip>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Tanh>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Cubic>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Overdrive>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Atan>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Algebraic>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Waveshaper>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Diode>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::HalfSine>());
    STATIC_REQUIRE(shaperIsMonotoneSaturator<shape::Inflator>());
    // Folders and the staircase are not, and a type that does not say is not either (fail safe).
    STATIC_REQUIRE_FALSE(shaperIsMonotoneSaturator<shape::SineFold>());
    STATIC_REQUIRE_FALSE(shaperIsMonotoneSaturator<shape::Wavefolder>());
    STATIC_REQUIRE_FALSE(shaperIsMonotoneSaturator<shape::Bitcrusher>());
    struct Unmarked {};
    STATIC_REQUIRE_FALSE(shaperIsMonotoneSaturator<Unmarked>());
    STATIC_REQUIRE(stageIsMonotoneSaturator<ShaperStage<shape::Tanh>>());
    STATIC_REQUIRE_FALSE(stageIsMonotoneSaturator<ShaperStage<shape::Wavefolder>>());
    STATIC_REQUIRE_FALSE(stageIsMonotoneSaturator<DrawnShaperStage>());
    STATIC_REQUIRE(noexcept(stageIsMonotoneSaturator<DrawnShaperStage>()));

    // The trait is checked against the curves themselves: over the argument range a drive up to
    // 64 can reach, a monotone saturator's output never decreases as its input rises. The
    // inflator and the diode are sampled at their parameter extremes.
    const auto monotone = [](auto fn) {
        double prev = fn.f(-64.0);
        for (int i = 1; i <= 128000; ++i) {
            const double y = fn.f(-64.0 + static_cast<double>(i) * 0.001);
            if (y < prev - 1e-12) return false;
            prev = y;
        }
        return true;
    };
    CHECK(monotone(shape::HardClip{}));
    CHECK(monotone(shape::Tanh{}));
    CHECK(monotone(shape::Cubic{}));
    CHECK(monotone(shape::Overdrive{}));
    CHECK(monotone(shape::Atan{}));
    CHECK(monotone(shape::Algebraic{}));
    CHECK(monotone(shape::HalfSine{}));
    for (auto curve : {shape::Waveshaper::Curve::Tanh, shape::Waveshaper::Curve::Atan, shape::Waveshaper::Curve::Algebraic,
                       shape::Waveshaper::Curve::Cubic, shape::Waveshaper::Curve::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(curve);
        CHECK(monotone(w));
    }
    for (double a : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(a);
        INFO("diode asymmetry " << a);
        CHECK(monotone(d));
    }
    for (double c : {-0.5, -0.25, 0.0, 0.25, 0.5})
        for (double e : {0.0, 0.25, 0.5, 1.0}) {
            shape::Inflator f;
            f.setCurve(c);
            f.setEffect(e);
            INFO("inflator curve " << c << ", effect " << e);
            CHECK(monotone(f));
        }
    // And the shapes left out do turn back or step.
    CHECK_FALSE(monotone(shape::SineFold{}));
    CHECK_FALSE(monotone(shape::Wavefolder{}));
}

TEST_CASE("D-212 pins: two shapers outside their linear range both run second-order ADAA", "[aliasing][policy]") {
    // [atan at 3.25, hard clip at 3.25] reads -94.5 dBFS in the kick band with both stages at ADAA2
    // (the grid), -78.1 with the hard clip locked at First and -53.3 with it at None (round-9
    // scratch probe, FIR 8x). A stage whose order the presets leave alone below Second is not
    // pairable, whichever of the two it is.
    using G = NonlinearStage<ShaperStage<shape::Atan>, ShaperStage<shape::HardClip>>;
    const auto make = [] {
        auto g = std::make_unique<G>();
        g->stage<0>().setDrive(3.25f);
        g->stage<1>().setDrive(3.25f);
        return g;
    };
    const auto rejected = [](const G& g) {
        const GroupLayoutCheck lc = g.checkLayout();
        CHECK_FALSE(lc.supported());
        CHECK(lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        CHECK(lc.shapersOutsideLinearRange == 2);
        CHECK(lc.unpairableOutsideLinearRange == 1);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16); // fail safe
        CHECK(g.qualitySettingsFor(RenderQuality::Reference, 3.25).factor == 16); // the single-knob walk too
    };
    {
        const auto g = make();
        const GroupLayoutCheck lc = g->checkLayout();
        CHECK(lc.supported());
        CHECK(lc.shapersOutsideLinearRange == 2);
        CHECK(lc.unpairableOutsideLinearRange == 0);
        CHECK(g->qualitySettingsForStages(RenderQuality::Reference).factor == 8);
        CHECK(g->qualitySettingsFor(RenderQuality::Reference, 3.25).factor == 8);
    }
    for (AdaaOrder low : {AdaaOrder::First, AdaaOrder::None}) {
        INFO("order " << static_cast<int>(low));
        {
            auto g = make();
            g->stage<0>().setOrder(low);
            g->stage<0>().lockOrder();
            rejected(*g);
        }
        {
            auto g = make();
            g->stage<1>().setOrder(low);
            g->stage<1>().lockOrder();
            rejected(*g);
        }
    }
    {
        // None is kept by the presets without a lock (a shaper inside a feedback loop).
        auto g = make();
        g->stage<1>().setOrder(AdaaOrder::None);
        REQUIRE(g->stage<1>().presetsKeepOrder());
        rejected(*g);
    }
    {
        // Locked at Second: pairable. First without a lock: the reference presets raise it to
        // Second, so it is pairable too, and it does run Second once prepared.
        auto g = make();
        g->stage<0>().setOrder(AdaaOrder::Second);
        g->stage<0>().lockOrder();
        g->stage<1>().setOrder(AdaaOrder::First);
        CHECK(g->checkLayout().supported());
        const QualitySettings s = g->qualitySettingsForStages(RenderQuality::Reference);
        CHECK(s.factor == 8);
        g->prepare(48000.0, 64, s);
        CHECK(g->stage<0>().order() == AdaaOrder::Second);
        CHECK(g->stage<1>().order() == AdaaOrder::Second);
    }
    {
        // A stage inside its linear range does not count, whatever its order: [hard clip at 1
        // locked at None, tanh at 3.25] has one shaper outside.
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> g;
        g.stage<0>().setDrive(1.0f);
        g.stage<0>().setOrder(AdaaOrder::None);
        g.stage<1>().setDrive(3.25f);
        CHECK(g.checkLayout().supported());
        CHECK(g.checkLayout().shapersOutsideLinearRange == 1);
    }
    {
        // Alone, a shaper keeps the single-shaper policy at any order (D-212 changes groups only).
        NonlinearStage<ShaperStage<shape::HardClip>> g;
        g.stage<0>().setDrive(3.25f);
        g.stage<0>().setOrder(AdaaOrder::None);
        CHECK(g.checkLayout().supported());
    }
}

TEST_CASE("D-213 pins: at most one of two shapers outside their linear range has a corner", "[aliasing][policy]") {
    // A corner: a step in the slope. [hard clip at 3.25, hard clip at 1.035] reads -82.0 dBFS in the
    // kick band at FIR 8x and ADAA2 (round-9 scratch scan, the grid's method): inside the gate,
    // past the 3 dB margin, with both arguments within the limit. A hard clip that close to its
    // corner behind a tanh, an atan, a cubic or a half-sine reads -93 dBFS or lower (the grid).
    // The trait.
    CHECK(shaperHasCorner(shape::HardClip{}));
    for (auto curve : {shape::Waveshaper::Curve::Atan, shape::Waveshaper::Curve::Cubic, shape::Waveshaper::Curve::Tanh,
                       shape::Waveshaper::Curve::Algebraic, shape::Waveshaper::Curve::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(curve);
        INFO("waveshaper curve " << static_cast<int>(curve));
        CHECK(shaperHasCorner(w) == (curve == shape::Waveshaper::Curve::HardClip));
    }
    for (double effect : {0.0, 0.25, 0.5, 0.99, 1.0}) {
        for (double curve : {-0.5, 0.0, 0.5}) {
            shape::Inflator f;
            f.setCurve(curve);
            f.setEffect(effect);
            INFO("inflator curve " << curve << ", effect " << effect);
            // Below 100 % effect the clipped dry signal is mixed in: its corner at full scale stays.
            CHECK(shaperHasCorner(f) == (effect < 1.0));
            // The slope just under full scale against the flat top above it.
            const double slopeBelow = (f.f(1.0) - f.f(1.0 - 1.0e-6)) / 1.0e-6;
            const double slopeAbove = (f.f(1.0 + 1.0e-6) - f.f(1.0)) / 1.0e-6;
            CHECK(std::abs(slopeAbove) < 1.0e-9);
            if (effect < 1.0) CHECK(slopeBelow > 0.9 * (1.0 - effect));
            else CHECK(std::abs(slopeBelow) < 1.0e-4);
        }
    }
    CHECK_FALSE(shaperHasCorner(shape::Tanh{}));
    CHECK_FALSE(shaperHasCorner(shape::Cubic{}));
    CHECK_FALSE(shaperHasCorner(shape::Overdrive{}));
    CHECK_FALSE(shaperHasCorner(shape::Atan{}));
    CHECK_FALSE(shaperHasCorner(shape::Algebraic{}));
    CHECK_FALSE(shaperHasCorner(shape::Diode{}));
    CHECK_FALSE(shaperHasCorner(shape::HalfSine{}));
    // The cubic and the half-sine meet their flat top with slope 0: no corner.
    for (double x : {1.0 - 1.0e-6, 1.0 + 1.0e-6}) {
        CHECK(std::abs(shape::Cubic::f(x + 1.0e-7) - shape::Cubic::f(x)) / 1.0e-7 < 1.0e-4);
        CHECK(std::abs(shape::HalfSine{}.f(x + 1.0e-7) - shape::HalfSine{}.f(x)) / 1.0e-7 < 1.0e-4);
    }

    // The layout rule.
    const auto rejected = [](const auto& g) {
        const GroupLayoutCheck lc = g.checkLayout();
        CHECK_FALSE(lc.supported());
        CHECK(lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        CHECK(lc.shapersOutsideLinearRange == 2);
        CHECK(lc.unpairableOutsideLinearRange == 1);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 16); // fail safe
    };
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::HardClip>> g;
        g.stage<0>().setDrive(3.25f);
        for (float d1 : {1.035f, 1.05f, 1.5f, 3.25f, std::nextafter(1.0f, 2.0f)}) {
            INFO("[hard clip at 3.25, hard clip at " << d1 << "]");
            g.stage<1>().setDrive(d1);
            rejected(g);
        }
        // The single-knob walk: both at 1.5.
        CHECK(g.qualitySettingsFor(RenderQuality::Reference, 1.5).factor == 16);
        // The second clip inside its linear range (exactly the identity) does not count.
        g.stage<1>().setDrive(1.0f);
        const GroupLayoutCheck lc = g.checkLayout();
        CHECK(lc.supported());
        CHECK(lc.shapersOutsideLinearRange == 1);
        CHECK(lc.unpairableOutsideLinearRange == 0);
    }
    {
        // The waveshaper follows its curve: hard clip next to a hard clip is a corner pair, tanh is not.
        NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>> g;
        shape::Waveshaper w;
        w.setCurve(shape::Waveshaper::Curve::HardClip);
        g.stage<0>().setShaper(w);
        g.stage<0>().setDrive(2.0f);
        g.stage<1>().setDrive(1.5f);
        rejected(g);
        w.setCurve(shape::Waveshaper::Curve::Tanh);
        g.stage<0>().setShaper(w);
        const GroupLayoutCheck lc = g.checkLayout();
        CHECK(lc.supported());
        CHECK(lc.shapersOutsideLinearRange == 2);
        CHECK(lc.unpairableOutsideLinearRange == 0);
        CHECK(g.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    }
    {
        // The inflator follows its effect, in either position.
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Inflator>> g;
        NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::HardClip>> r;
        g.stage<0>().setDrive(3.25f);
        g.stage<1>().setDrive(1.05f);
        r.stage<0>().setDrive(1.05f);
        r.stage<1>().setDrive(3.25f);
        shape::Inflator f;
        f.setCurve(-0.5);
        f.setEffect(0.5);
        g.stage<1>().setShaper(f);
        r.stage<0>().setShaper(f);
        rejected(g);
        rejected(r);
        f.setEffect(1.0);
        g.stage<1>().setShaper(f);
        r.stage<0>().setShaper(f);
        for (const GroupLayoutCheck& lc : {g.checkLayout(), r.checkLayout()}) {
            CHECK(lc.supported());
            CHECK(lc.shapersOutsideLinearRange == 2);
            CHECK(lc.unpairableOutsideLinearRange == 0);
        }
    }
    {
        // One corner shape next to a smooth saturator stays accepted, in both orders (D-190).
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> a;
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> b;
        a.stage<0>().setDrive(3.25f);
        a.stage<1>().setDrive(3.25f);
        b.stage<0>().setDrive(3.25f);
        b.stage<1>().setDrive(3.25f);
        for (const GroupLayoutCheck& lc : {a.checkLayout(), b.checkLayout()}) {
            CHECK(lc.supported());
            CHECK(lc.shapersOutsideLinearRange == 2);
            CHECK(lc.unpairableOutsideLinearRange == 0);
        }
        // Alone, a hard clip keeps the single-shaper policy (D-213 changes groups only).
        NonlinearStage<ShaperStage<shape::HardClip>> one;
        one.stage<0>().setDrive(16.0f);
        CHECK(one.checkLayout().supported());
    }
}

TEST_CASE("the last accepted float under a limit is found exactly (D-190)", "[aliasing][policy]") {
    // A drive is a float; the cast of a double limit may round up past it (3.4f > 3.4), and then
    // the largest accepted drive is the next float toward zero.
    CHECK(static_cast<double>(3.4f) > 3.4); // the case that needs the step
    CHECK(largestFloatAtMost(3.4) == std::nextafter(3.4f, 0.0f));
    CHECK(largestFloatAtMost(2.5) == 2.5f); // exact: no step
    for (double limit : {kMultiShaperRejectAboveArgument, 2.45, 3.15, 3.4, 4.65, 10.2, 4.5, 0.1}) {
        INFO("limit " << limit);
        const float f = largestFloatAtMost(limit);
        CHECK(static_cast<double>(f) <= limit);
        CHECK(static_cast<double>(std::nextafter(f, 100.0f)) > limit);
    }
    // At the two-shaper limit, [tanh d, tanh d] (largest argument d) is accepted at the last float
    // and rejected one float up.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>> tt;
    const float edge = largestFloatAtMost(kMultiShaperRejectAboveArgument);
    tt.stage<0>().setDrive(edge);
    tt.stage<1>().setDrive(edge);
    CHECK(tt.checkLayout().supported());
    CHECK(tt.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    tt.stage<0>().setDrive(std::nextafter(edge, 100.0f));
    CHECK_FALSE(tt.checkLayout().supported());
    CHECK(tt.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
}

TEST_CASE("groups above drive 16 with two shapers outside their linear range are rejected (D-139)", "[aliasing][policy]") {
    shape::Diode half;
    half.setAsymmetry(0.5);
    for (float d : {16.01f, 22.4f, 63.1f, 251.2f}) {
        INFO("drive " << d);
        // Rejected: [diode 0.5, unity hard clip] (the clipper clips behind the diode's DC blocker).
        NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::HardClip>> diodeClip;
        diodeClip.stage<0>().setShaper(half);
        diodeClip.stage<0>().setDrive(d);
        const GroupLayoutCheck dc = diodeClip.checkLayout();
        CHECK_FALSE(dc.supported());
        CHECK(dc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        CHECK(dc.shapersOutsideLinearRange == 2);
        CHECK(dc.above16);
        // Rejected: the three pairs of the round-5 review.
        NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Tanh>> diodeTanh;
        diodeTanh.stage<0>().setShaper(half);
        diodeTanh.stage<0>().setDrive(d);
        CHECK(diodeTanh.checkLayout().reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Diode>> diodeDiode;
        diodeDiode.stage<0>().setShaper(half);
        diodeDiode.stage<1>().setShaper(half);
        diodeDiode.stage<0>().setDrive(d);
        diodeDiode.stage<1>().setDrive(d);
        CHECK(diodeDiode.checkLayout().reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>> tanhTanh;
        tanhTanh.stage<0>().setDrive(d);
        tanhTanh.stage<1>().setDrive(d);
        CHECK(tanhTanh.checkLayout().reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        // The drive only needs to be above 16 on one of them.
        tanhTanh.stage<1>().setDrive(1.0f);
        CHECK_FALSE(tanhTanh.checkLayout().supported());

        // Accepted: one shaper outside its linear range.
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> tanhClip;
        tanhClip.stage<0>().setDrive(d);
        const GroupLayoutCheck tc = tanhClip.checkLayout();
        CHECK(tc.supported());
        CHECK(tc.reason == GroupLayoutReason::Supported);
        CHECK(tc.shapersOutsideLinearRange == 1);
        CHECK(tc.above16);
        NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>> atanClip;
        shape::Waveshaper atanCurve;
        atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
        atanClip.stage<0>().setShaper(atanCurve);
        atanClip.stage<0>().setDrive(d);
        CHECK(atanClip.checkLayout().supported());
        atanClip.stage<1>().setDrive(2.0f); // the clipper can clip: two outside
        CHECK_FALSE(atanClip.checkLayout().supported());
        NonlinearStage<ShaperStage<shape::Diode>> diode;
        diode.stage<0>().setShaper(half);
        diode.stage<0>().setDrive(d);
        CHECK(diode.checkLayout().supported());
        NonlinearStage<ShaperStage<shape::HardClip>> clip;
        clip.stage<0>().setDrive(d);
        CHECK(clip.checkLayout().supported());
        CHECK(clip.checkLayout().shapersOutsideLinearRange == 1);
    }
    // Linear stages carry the level: a DC blocker (peak gain 2) between a tanh at output gain 0.49
    // and a clipper keeps the clipper linear (0.98); at 0.55 it can clip (1.1).
    NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker, ShaperStage<shape::HardClip>> withDc;
    withDc.stage<0>().setDrive(16.01f);
    withDc.stage<0>().setOutputGain(0.49f);
    CHECK(withDc.checkLayout().supported());
    withDc.stage<0>().setOutputGain(0.55f);
    CHECK_FALSE(withDc.checkLayout().supported());
    // D-165 (PR #7 round 6): nothing above drive 16 is no longer enough. [diode 0.5 at 16, diode
    // 0.5 at 4] has no argument above 16 but its largest argument (16) is above the limit: 16x and
    // rejected (it was 8x and supported under D-139 alone). The second diode sees the first diode
    // stage's output peak, bounded by its DC blocker, so its argument grows with that level.
    NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Diode>> mild;
    mild.stage<0>().setShaper(half);
    mild.stage<1>().setShaper(half);
    mild.stage<0>().setDrive(16.0f);
    mild.stage<1>().setDrive(4.0f);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    const GroupLayoutCheck m = mild.checkLayout();
    CHECK_FALSE(m.supported());
    CHECK(m.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    CHECK_FALSE(m.above16);
    CHECK(m.shapersOutsideLinearRange == 2);
    CHECK(m.maxArgument == 16.0);
    mild.stage<1>().setDrive(9.0f); // argument about 30: rejected
    CHECK_FALSE(mild.checkLayout().supported());
    // Two diodes at drive 1: largest argument at or under the limit, FIR 8x and supported.
    mild.stage<0>().setDrive(1.0f);
    mild.stage<1>().setDrive(1.0f);
    const GroupLayoutCheck low = mild.checkLayout();
    CHECK(low.supported());
    CHECK(low.shapersOutsideLinearRange == 2);
    CHECK(low.maxArgument <= kMultiShaper16xAboveArgument);
    CHECK(mild.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    // The input peak counts: a clipper at drive 10 fed a peak of 2 sees 20.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> lifted;
    lifted.stage<0>().setDrive(10.0f);
    CHECK_FALSE(lifted.checkLayout().above16);
    CHECK(lifted.checkLayout(2.0).above16);     // the tanh sees 20
    CHECK(lifted.checkLayout(2.0).supported()); // the clipper behind it stays linear
    // Cap, then re-check (D-165, D-190): capping [diode 0.5, unity hard clip] at drive 16 is NOT a
    // remedy (largest argument 16 above the limit; at FIR 8x it read -73.9 dBFS, PR #7 round 6
    // review). The engine caps at the largest float at or under the limit (largestFloatAtMost():
    // a plain cast may round up past it), the re-check passes, and the group runs FIR 8x (D-190:
    // no 16x tier). One float above the cap is rejected, so the example does not hang on rounding.
    NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::HardClip>> capped;
    capped.stage<0>().setShaper(half);
    capped.stage<0>().setDrive(16.0f);
    CHECK_FALSE(capped.checkLayout().supported());
    const float cap = largestFloatAtMost(kMultiShaperRejectAboveArgument);
    CHECK(static_cast<double>(cap) <= kMultiShaperRejectAboveArgument);
    capped.stage<0>().setDrive(cap);
    CHECK(capped.checkLayout().supported());
    CHECK(capped.checkLayout().maxArgument <= kMultiShaperRejectAboveArgument);
    CHECK(capped.qualitySettingsForStages(RenderQuality::Reference).factor == 8);
    capped.stage<0>().setDrive(std::nextafter(cap, 100.0f));
    CHECK_FALSE(capped.checkLayout().supported());
    CHECK(capped.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
    capped.stage<0>().setDrive(cap);
    // inputPeak is the peak at the oversampled rate: an overshoot of 1.0007 crosses the limit.
    CHECK_FALSE(capped.checkLayout(1.0007).supported());
    // Fail safe: a NaN or infinite gain is rejected.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> bad;
    bad.stage<0>().setOutputGain(std::numeric_limits<float>::quiet_NaN());
    CHECK(bad.checkLayout().reason == GroupLayoutReason::NonFinite);
    bad.stage<0>().setOutputGain(std::numeric_limits<float>::infinity());
    CHECK(bad.checkLayout().reason == GroupLayoutReason::NonFinite);
}

// ---- Multi-shaper groups at the per-stage reference factor, and the 8x ratchet (D-121, D-124) ----

namespace {

struct GroupCase {
    std::string name;
    int factor; // expected reference factor above drive 16
};

/// Sweeps `bins` through a group set up by `setup(group, drive)` and prepared with
/// qualitySettingsForStages(Reference); checks the factor, CHECKs every tone below `limit` (when
/// finite) and returns the worst tone.
template <typename Group, typename Setup>
Worst groupSweep(const GroupCase& c, double drive, Setup& setup, const std::vector<std::size_t>& bins, double limit) {
    Group g;
    setup(g, drive);
    const QualitySettings s = g.qualitySettingsForStages(RenderQuality::Reference);
    REQUIRE(s.factor == c.factor);
    g.prepare(kSr, static_cast<int>(kBlock), s);
    REQUIRE(g.oversampler().factor() == c.factor);
    REQUIRE(g.oversampler().filter() == OversamplingFilter::ReferenceFir);

    Worst w;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : bins) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        g.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) g.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(c.name << ", reference " << c.factor << "x (per stage), drive " << drive << ", tone " << hz << " Hz: " << a
                    << " dBFS aliased");
        if (limit < 0.0) CHECK(a < limit);
        if (a > w.dbfs) w = {a, hz};
    }
    return w;
}

template <typename Group, typename Setup>
void groupKickGate(const GroupCase& c, Setup setup) {
    std::ostringstream summary;
    summary << c.name << " kick band, reference " << c.factor << "x (per stage), worst dBFS:";
    for (double d : kAbove16) {
        const Worst w = groupSweep<Group>(c, d, setup, kickBandBins(), kReferenceLimit);
        summary << " drive " << d << " " << std::round(w.dbfs * 10.0) / 10.0 << " @ " << std::round(w.hz) << " Hz;";
    }
    WARN(summary.str());
}

/// Ratchet: the worst tone of `bins` above drive 16 must not get worse than today's measured worst
/// per drive (`bounds`, dBFS, kAbove16 order, measured on clang and rounded up to 0.1 dB). Printed
/// per drive with two decimals.
template <typename Group, typename Setup>
void ratchet(const GroupCase& c, const char* band, const std::vector<std::size_t>& bins,
             const std::array<double, 5>& bounds, Setup setup) {
    std::ostringstream summary;
    summary << c.name << " " << band << ", reference " << c.factor << "x, worst dBFS (bound):";
    for (std::size_t i = 0; i < kAbove16.size(); ++i) {
        const Worst w = groupSweep<Group>(c, kAbove16[i], setup, bins, 0.0);
        INFO(c.name << ", " << band << ", drive " << kAbove16[i] << ": worst " << w.dbfs << " dBFS at " << w.hz
                    << " Hz, bound " << bounds[i]);
        CHECK(w.dbfs <= bounds[i]);
        summary << " drive " << kAbove16[i] << " " << std::round(w.dbfs * 100.0) / 100.0 << " @ " << std::round(w.hz)
                << " Hz (" << bounds[i] << ");";
    }
    WARN(summary.str());
}

// Ratchet bounds (dBFS) per drive 16.01, 22.4, 63.1, 125.9, 251.2: measured on clang when D-121 was
// ratified (PR #7 round 4), rounded up to 0.1 dB.
constexpr std::array<double, 5> kRatchetDiodeClipKick{-95.7, -87.0, -76.6, -62.6, -59.4};
constexpr std::array<double, 5> kRatchetTanh{-79.2, -77.0, -74.8, -74.5, -74.4};
constexpr std::array<std::array<double, 5>, 3> kRatchetDiode{{{-79.2, -77.0, -74.8, -74.5, -74.4},   // asymmetry 0
                                                             {-80.4, -76.8, -72.6, -72.1, -72.0},   // 0.5
                                                             {-84.7, -81.6, -70.6, -66.6, -65.3}}}; // 1
constexpr std::array<double, 5> kRatchetWsTanh{-79.2, -77.0, -74.8, -74.5, -74.4};
constexpr std::array<double, 5> kRatchetTanhClip{-79.2, -77.0, -74.8, -74.5, -74.5};
constexpr std::array<double, 5> kRatchetAtanClip{-81.2, -79.3, -76.2, -75.3, -74.9};

using TanhClip = NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>>;
using DiodeClip = NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::HardClip>>;
using WsClip = NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>>;

auto tanhClipSetup = [](TanhClip& g, double d) { g.stage<0>().setDrive(static_cast<float>(d)); };
auto diodeClipSetup = [](DiodeClip& g, double d) {
    shape::Diode half;
    half.setAsymmetry(0.5);
    g.stage<0>().setShaper(half);
    g.stage<0>().setDrive(static_cast<float>(d));
};
auto atanClipSetup = [](WsClip& g, double d) {
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    g.stage<0>().setShaper(w);
    g.stage<0>().setDrive(static_cast<float>(d));
    g.setReferenceFir8xAtHighDrive(true); // D-126
};

// Two shapers outside their linear range above drive 16 (PR #7 round 5): 16x by the policy and
// rejected by D-139. Ratchet bounds (dBFS, kAbove16 order): measured on clang (PR #7 round 6, after
// the D-152 merge, four decimals) and rounded up to 0.1 dB only (round 6 removed the extra 0.2 dB
// of round 5). Measured: [diode 0.5, tanh unity] -120.5636 / -116.8662 / -79.1455 / -69.8982 /
// -66.6215; [diode 0.5, diode 0.5] -79.4157 / -73.2964 / -71.7306 / -65.8716 / -61.7055; [tanh,
// tanh] -77.9632 / -74.2708 / -73.9350 / -66.1742 / -63.2279 (round 5 and the reviewer agree to two
// decimals).
constexpr std::array<double, 5> kRatchetDiodeTanhKick{-120.5, -116.8, -79.1, -69.8, -66.6};
constexpr std::array<double, 5> kRatchetDiodeDiodeKick{-79.4, -73.2, -71.7, -65.8, -61.7};
constexpr std::array<double, 5> kRatchetTanhTanhKick{-77.9, -74.2, -73.9, -66.1, -63.2};

using DiodeTanh = NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Tanh>>;
using DiodeDiode = NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Diode>>;
using TanhTanh = NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>>;

auto diodeTanhSetup = [](DiodeTanh& g, double d) {
    shape::Diode half;
    half.setAsymmetry(0.5);
    g.stage<0>().setShaper(half);
    g.stage<0>().setDrive(static_cast<float>(d));
};
auto diodeDiodeSetup = [](DiodeDiode& g, double d) {
    shape::Diode half;
    half.setAsymmetry(0.5);
    g.stage<0>().setShaper(half);
    g.stage<1>().setShaper(half);
    g.stage<0>().setDrive(static_cast<float>(d));
    g.stage<1>().setDrive(static_cast<float>(d));
};
auto tanhTanhSetup = [](TanhTanh& g, double d) {
    g.stage<0>().setDrive(static_cast<float>(d));
    g.stage<1>().setDrive(static_cast<float>(d));
};

template <typename Fn>
auto singleSetup(Fn fn) {
    return [fn](NonlinearStage<ShaperStage<Fn>>& g, double d) {
        g.template stage<0>().setShaper(fn);
        g.template stage<0>().setDrive(static_cast<float>(d));
    };
}

} // namespace

TEST_CASE("kick-band aliasing of multi-shaper groups at the per-stage reference factor (D-124, D-126)",
          "[aliasing][sweep][kick-band]") {
    // The PR #7 round-4 groups that run FIR 8x above drive 16: the first stage at drives 16.01 to
    // +48 dB into a unity hard clip that cannot clip behind it. Gated below -80 dBFS like every
    // single shaper (D-019).
    groupKickGate<TanhClip>({"[tanh, hard clip]", 8}, tanhClipSetup);
    groupKickGate<WsClip>({"[waveshaper atan, hard clip] opted in", 8}, atanClipSetup);
    // PR #7 round 5: two tanh-family shapers in one group run 16x (D-121 amended). They miss -80
    // dBFS at 16x from drive 63.1 (16.01 for two diodes or two tanh), so D-139 rejects these
    // layouts above drive 16 (D-165: above a largest argument of 10.2) and these ratchets pin
    // today's worst per drive (BLOCKERS, NOTE multi-shaper chains); -80 dBFS stays the target.
    // Below the D-165 limit the sweep "several shapers outside their linear range at the policy
    // factor" gates them at -80 dBFS.
    const char* band = "kick band";
    ratchet<DiodeTanh>({"[diode asymmetry 0.5, tanh unity]", 16}, band, kickBandBins(), kRatchetDiodeTanhKick,
                       diodeTanhSetup);
    ratchet<DiodeDiode>({"[diode asymmetry 0.5, diode asymmetry 0.5]", 16}, band, kickBandBins(), kRatchetDiodeDiodeKick,
                        diodeDiodeSetup);
    ratchet<TanhTanh>({"[tanh, tanh]", 16}, band, kickBandBins(), kRatchetTanhTanhKick, tanhTanhSetup);
}

TEST_CASE("splitting a rejected layout into two oversampling pairs is worse than one pair (D-139, printed)",
          "[aliasing][sweep][kick-band]") {
    // PR #7 round 5 measured about -40 dBFS in the kick band for [diode asymmetry 0.5 d] and
    // [unity hard clip] in two oversampling pairs. Reproduced here: the diode runs in its own pair
    // (FIR 8x, its per-stage setting, D-121), its base-rate output goes through a second pair holding
    // the clipper at FIR 8x (its per-stage setting for a full-scale input) and at FIR 16x. Printed
    // per drive; each split must read worse than the one-pair group at 16x, which is why D-139
    // rejects a layout (or caps its drives only when checkLayout() then passes, D-165) and never
    // splits it.
    using Diode = NonlinearStage<ShaperStage<shape::Diode>>;
    using Clip = NonlinearStage<ShaperStage<shape::HardClip>>;
    std::ostringstream summary;
    summary << "[diode asymmetry 0.5 d] -> [unity hard clip] in two pairs, kick band worst dBFS (clip pair 8x / 16x; "
               "one pair 16x):";
    shape::Diode half;
    half.setAsymmetry(0.5);
    for (double d : kAbove16) {
        std::array<Worst, 2> split{};
        for (int k = 0; k < 2; ++k) {
            Diode a;
            a.stage<0>().setShaper(half);
            a.stage<0>().setDrive(static_cast<float>(d));
            const QualitySettings sa = a.qualitySettingsForStages(RenderQuality::Reference);
            REQUIRE(sa.factor == 8); // a lone diode keeps FIR 8x (D-121)
            a.prepare(kSr, static_cast<int>(kBlock), sa);
            Clip b;
            QualitySettings sb = b.qualitySettingsForStages(RenderQuality::Reference);
            REQUIRE(sb.factor == 8);
            sb.factor = k == 0 ? 8 : 16;
            b.prepare(kSr, static_cast<int>(kBlock), sb);
            std::vector<float> x(kSettle + kFrame);
            for (std::size_t bin : kickBandBins()) {
                for (std::size_t i = 0; i < x.size(); ++i)
                    x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                       static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
                a.reset();
                b.reset();
                for (std::size_t i = 0; i < x.size(); i += kBlock) {
                    const std::size_t n = std::min(kBlock, x.size() - i);
                    a.process(x.data() + i, n);
                    b.process(x.data() + i, n);
                }
                const double v = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
                if (v > split[static_cast<std::size_t>(k)].dbfs)
                    split[static_cast<std::size_t>(k)] = {v, static_cast<double>(bin) * kSr / static_cast<double>(kFrame)};
            }
        }
        const Worst one = groupSweep<DiodeClip>({"[diode asymmetry 0.5, hard clip]", 16}, d, diodeClipSetup, kickBandBins(), 0.0);
        INFO("drive " << d << ": split 8x " << split[0].dbfs << ", split 16x " << split[1].dbfs << ", one pair " << one.dbfs);
        CHECK(split[0].dbfs > one.dbfs);
        CHECK(split[1].dbfs > one.dbfs);
        summary << " drive " << d << " " << std::round(split[0].dbfs * 100.0) / 100.0 << " @ " << std::round(split[0].hz)
                << " Hz / " << std::round(split[1].dbfs * 100.0) / 100.0 << " @ " << std::round(split[1].hz) << " Hz; "
                << std::round(one.dbfs * 100.0) / 100.0 << ";";
    }
    WARN(summary.str());
}

TEST_CASE("kick-band aliasing of a diode into a hard clip does not get worse (BLOCKERS, ratchet)",
          "[aliasing][sweep][kick-band][ratchet]") {
    // Behind a diode at asymmetry 0.5 the unity clipper clips (the diode stage's DC blocker shifts
    // its output past 1), so the group runs 16x (D-124). It misses the -80 dBFS kick-band gate from
    // drive 63.1 up even at 16x: a pre-existing shortfall of multi-shaper chains that no gate saw
    // before PR #7 round 4 (docs/BLOCKERS.md, NOTE multi-shaper chains). Until it is fixed this
    // pins today's worst per drive so it cannot get worse; the -80 dBFS gate stands as the target.
    ratchet<DiodeClip>({"[diode asymmetry 0.5, hard clip]", 16}, "kick band", kickBandBins(), kRatchetDiodeClipKick,
                       diodeClipSetup);
}

TEST_CASE("1 to 20 kHz aliasing at reference FIR 8x above drive 16 does not get worse (D-121 ratchet)",
          "[aliasing][sweep][ratchet]") {
    // D-121 (ratified as an interim trade, PR #7 round 4) and D-126 give up 16x on these layouts
    // above drive 16. The literal 1 to 20 kHz gate is not defined above +12 dB (P3-DSP-026D, open);
    // this test pins the worst tone per drive at the values measured when D-121 was ratified
    // (clang, rounded up to 0.1 dB), so the 20 kHz band cannot get worse while the trade stands.
    // The route back to 16x is SIMD (AVX2 dispatch of the ADAA2 first pass); then the bounds
    // tighten or the test moves to 16x. Drives: 16.01, 22.4, 63.1, 125.9, 251.2.
    const std::vector<std::size_t> tones = km::test::sweepBins(kSr, kFrame);
    const char* band = "1 to 20 kHz";
    ratchet<NonlinearStage<ShaperStage<shape::Tanh>>>({"Tanh", 8}, band, tones, kRatchetTanh, singleSetup(shape::Tanh{}));
    for (std::size_t i = 0; i < 3; ++i) {
        shape::Diode dio;
        dio.setAsymmetry(0.5 * static_cast<double>(i));
        ratchet<NonlinearStage<ShaperStage<shape::Diode>>>({"Diode asymmetry " + std::to_string(0.5 * static_cast<double>(i)), 8},
                                                           band, tones, kRatchetDiode[i], singleSetup(dio));
    }
    shape::Waveshaper wsTanh;
    wsTanh.setCurve(shape::Waveshaper::Curve::Tanh);
    ratchet<NonlinearStage<ShaperStage<shape::Waveshaper>>>({"Waveshaper Tanh", 8}, band, tones, kRatchetWsTanh,
                                                            singleSetup(wsTanh));
    ratchet<TanhClip>({"[tanh, hard clip]", 8}, band, tones, kRatchetTanhClip, tanhClipSetup);
    ratchet<WsClip>({"[waveshaper atan, hard clip] opted in", 8}, band, tones, kRatchetAtanClip, atanClipSetup);
}

// ---- D-165, D-190: groups with several shapers outside their linear range, at the policy factor ----
//
// The sweep behind the D-165 limits (PR #7 round 6, orchestrator decision amending D-139). Each
// family runs drives 1 to 16 (step at most 1 from 4 to 16, finer near every limit) through a
// group prepared with qualitySettingsForStages(Reference), the factor the renderer would use.
// For every point checkLayout() accepts, every kick-band tone must read below -80 dBFS; points
// it rejects are listed as rejected and not measured. The limits are the highest largest-argument
// at which FIR 8x, then FIR 16x, kept at least 3 dB of margin across these families (clang, round
// 6), so each accepted point should read -83 dBFS or lower on clang; the gate is -80.
// Families: the four of the round-6 review ([tanh d, tanh d], [waveshaper atan d, hard clip 2.0],
// [diode 0.5 d, unity hard clip], [diode 0.5 d, unity tanh]), the other layouts checkLayout()
// accepts in the gate ([diode 0.5 d, diode 0.5 d]) and every shaper at the same drive, the
// single-knob form qualitySettingsFor() assumes ([tanh d, hard clip d], [waveshaper atan d, hard
// clip d], [diode 0.5 d, hard clip d]); three shapers ([tanh d] x3, [diode 0.5 d, tanh d, hard
// clip d], [waveshaper atan d, hard clip d, tanh d]) and four ([tanh d] x4).
// D-190 (PR #7 round 8): the limit reads the slope-weighted argument, there is no 16x tier and
// three or more are rejected, so a pair runs FIR 8x up to the limit and is rejected above, and the
// three- and four-shaper families have no accepted point with three or more outside. The full
// D-190 grid (every shape) is test_aliasing_multi_shaper_grid.cpp; these families stay as a
// second, fixed-drive reading.

namespace {

constexpr std::array<double, 43> kSeveralDrives{
    1.0,  2.0,  2.45, 2.5,  3.0,  3.15, 3.2,  3.4,  3.45, 4.0,  4.5,  4.55, 4.65, 4.7,
    5.0,  6.0,  7.0,  8.0,  9.0,  10.0, 10.2, 10.25, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0,
    1.5,  2.25, 2.75, 3.3,  3.6,  3.8,  4.25, 4.4,  5.5,  9.5,  9.75, 10.1,
    3.25, 3.26, 0.5}; // D-190: the two-shaper limit, just above it, and a low drive

/// Accepted points of one sweep with two or more shapers outside their linear range, by factor.
struct SweepCount {
    int multiAt8 = 0;
    int multiAt16 = 0;
    int rejectedThreeOrMore = 0; ///< rejected points with three or more outside (D-190)
};

/// Sweeps one family at the policy factor; returns the accepted multi-shaper points by factor.
template <typename Group, typename Setup>
SweepCount severalShaperSweep(const std::string& name, Setup setup) {
    std::array<double, kSeveralDrives.size()> drives = kSeveralDrives;
    std::sort(drives.begin(), drives.end());
    std::ostringstream summary;
    summary << name << ", kick band at the policy factor (D-165); drive: largest argument, shapers outside, factor, "
                       "worst dBFS:";
    SweepCount count;
    for (double d : drives) {
        Group g;
        setup(g, d);
        const GroupLayoutCheck lc = g.checkLayout();
        const QualitySettings s = g.qualitySettingsForStages(RenderQuality::Reference);
        INFO(name << ", drive " << d << ": largest argument " << lc.maxArgument << ", " << lc.shapersOutsideLinearRange
                  << " outside, factor " << s.factor);
        summary << " " << d << ": " << std::round(lc.maxArgument * 100.0) / 100.0 << ", " << lc.shapersOutsideLinearRange;
        if (!lc.supported()) {
            CHECK(lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
            if (lc.shapersOutsideLinearRange > kMaxShapersOutsideLinear) ++count.rejectedThreeOrMore;
            summary << ", rejected;";
            continue;
        }
        const int expect = lc.shapersOutsideLinearRange > kMaxShapersOutsideLinearAbove16
                               ? multiShaperReferenceFactor(lc.shapersOutsideLinearRange, lc.maxArgument)
                               : 8;
        CHECK(s.factor == expect);
        CHECK(s.factor == 8); // D-190: an accepted layout never runs 16x
        if (lc.shapersOutsideLinearRange > kMaxShapersOutsideLinearAbove16) {
            CHECK(lc.shapersOutsideLinearRange <= kMaxShapersOutsideLinear);
            CHECK(lc.maxArgument <= kMultiShaperRejectAboveArgument);
            ++(s.factor == 16 ? count.multiAt16 : count.multiAt8);
        }
        g.prepare(kSr, static_cast<int>(kBlock), s);
        REQUIRE(g.oversampler().factor() == s.factor);
        REQUIRE(g.oversampler().filter() == OversamplingFilter::ReferenceFir);
        Worst w;
        std::vector<float> x(kSettle + kFrame);
        for (std::size_t bin : kickBandBins()) {
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                   static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
            g.reset();
            for (std::size_t i = 0; i < x.size(); i += kBlock) g.process(x.data() + i, std::min(kBlock, x.size() - i));
            const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
            const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
            INFO("tone " << hz << " Hz: " << a << " dBFS aliased");
            CHECK(a < kReferenceLimit);
            if (a > w.dbfs) w = {a, hz};
        }
        summary << ", " << s.factor << "x, " << std::round(w.dbfs * 10.0) / 10.0 << ";";
    }
    WARN(summary.str());
    return count;
}

/// A two-shaper family: accepted at FIR 8x somewhere under the limit, never at 16x (D-190).
void checkPairSweep(const SweepCount& c) {
    CHECK(c.multiAt8 > 0);
    CHECK(c.multiAt16 == 0);
}
/// A family of three or more outside (D-190).
/// At low drive such a family has two or fewer outside (accepted at 8x, gated like a pair); every
/// point with three or more outside is rejected (the sweep CHECKs that each accepted point has at
/// most two outside), and the sweep reaches such points.
void checkRejectedSweep(const SweepCount& c) {
    CHECK(c.rejectedThreeOrMore > 0);
    CHECK(c.multiAt16 == 0);
}

shape::Diode halfDiode() {
    shape::Diode h;
    h.setAsymmetry(0.5);
    return h;
}
shape::Waveshaper atanCurve() {
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    return w;
}

} // namespace

TEST_CASE("several shapers outside their linear range at the policy factor: [tanh d, tanh d] (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<TanhTanh>("[tanh d, tanh d]", tanhTanhSetup));
}

TEST_CASE("several shapers outside their linear range at the policy factor: [waveshaper atan d, hard clip 2.0] (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<WsClip>("[waveshaper atan d, hard clip 2.0]", [](WsClip& g, double d) {
              g.stage<0>().setShaper(atanCurve());
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(2.0f);
          }));
}

TEST_CASE("several shapers outside their linear range at the policy factor: [diode 0.5 d, unity hard clip] (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<DiodeClip>("[diode 0.5 d, unity hard clip]", diodeClipSetup));
}

TEST_CASE("several shapers outside their linear range at the policy factor: [diode 0.5 d, unity tanh] (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<DiodeTanh>("[diode 0.5 d, unity tanh]", diodeTanhSetup));
}

TEST_CASE("several shapers outside their linear range at the policy factor: [diode 0.5 d, diode 0.5 d] (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<DiodeDiode>("[diode 0.5 d, diode 0.5 d]", diodeDiodeSetup));
}

TEST_CASE("several shapers outside their linear range at the policy factor: every shaper at d (D-165)",
          "[aliasing][sweep][kick-band]") {
    checkPairSweep(severalShaperSweep<TanhClip>("[tanh d, hard clip d]", [](TanhClip& g, double d) {
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
          }));
    checkPairSweep(severalShaperSweep<WsClip>("[waveshaper atan d, hard clip d]", [](WsClip& g, double d) {
              g.stage<0>().setShaper(atanCurve());
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
          }));
    checkPairSweep(severalShaperSweep<DiodeClip>("[diode 0.5 d, hard clip d]", [](DiodeClip& g, double d) {
              g.stage<0>().setShaper(halfDiode());
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
          }));
}

TEST_CASE("several shapers outside their linear range at the policy factor: three shapers (D-165, D-190)",
          "[aliasing][sweep][kick-band]") {
    using T3 = NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>>;
    using DTC = NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>>;
    using ACT = NonlinearStage<ShaperStage<shape::Waveshaper>, ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>>;
    checkRejectedSweep(severalShaperSweep<T3>("[tanh d] x3", [](T3& g, double d) {
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
              g.stage<2>().setDrive(static_cast<float>(d));
          }));
    checkRejectedSweep(severalShaperSweep<DTC>("[diode 0.5 d, tanh d, hard clip d]", [](DTC& g, double d) {
              g.stage<0>().setShaper(halfDiode());
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
              g.stage<2>().setDrive(static_cast<float>(d));
          }));
    checkRejectedSweep(severalShaperSweep<ACT>("[waveshaper atan d, hard clip d, tanh d]", [](ACT& g, double d) {
              g.stage<0>().setShaper(atanCurve());
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
              g.stage<2>().setDrive(static_cast<float>(d));
          }));
}

TEST_CASE("several shapers outside their linear range at the policy factor: four shapers (D-165, D-190)",
          "[aliasing][sweep][kick-band]") {
    using T4 = NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>,
                              ShaperStage<shape::Tanh>>;
    checkRejectedSweep(severalShaperSweep<T4>("[tanh d] x4", [](T4& g, double d) {
              g.stage<0>().setDrive(static_cast<float>(d));
              g.stage<1>().setDrive(static_cast<float>(d));
              g.stage<2>().setDrive(static_cast<float>(d));
              g.stage<3>().setDrive(static_cast<float>(d));
          }));
    // Three or more outside their linear range are rejected at any argument (D-190): five too.
    using T5 = NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>,
                              ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>>;
    T5 five;
    const GroupLayoutCheck lc = five.checkLayout();
    CHECK(lc.shapersOutsideLinearRange == 5);
    CHECK_FALSE(lc.supported());
    CHECK(five.qualitySettingsForStages(RenderQuality::Reference).factor == 16);
}
